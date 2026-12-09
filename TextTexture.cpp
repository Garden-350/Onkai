#include "TextTexture.h"
#include "Renderer.h"
#include <windows.h>
#include <algorithm>
#include <vector>
#undef max
#undef min

namespace
{
	constexpr int kMaxTexSize = 16384;	//D3D11 のテクスチャの一番大きい高さ

	//描く文字の 1 かたまり（色を付ける範囲）
	struct ColorRect { RECT rc; uint32_t color; };

	HFONT MakeFont(const TextTexture::Style& s)
	{
		return CreateFontW(-s.size, 0, 0, 0, s.bold ? FW_BOLD : FW_NORMAL, FALSE, FALSE, FALSE,
			DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,	//ClearType ではなく白黒のなめらか
			DEFAULT_PITCH | FF_DONTCARE, s.font.c_str());
	}

	//GDI で描いた白い文字（BGR、A は 0）→ 濃さを A に、色を RGB に
	void Finish(std::vector<uint32_t>& px, int w, int h, const std::vector<ColorRect>& colors, uint32_t defaultColor)
	{
		auto put = [](uint32_t a, uint32_t rgb) { return (a << 24) | (rgb & 0xFFFFFF); };	//BGRA の並び：B が下位（0xRRGGBB をそのまま入れると R が上位で合う）
		for (int y = 0; y < h; y++)
			for (int x = 0; x < w; x++)
			{
				uint32_t& p = px[(size_t)y * w + x];
				uint32_t b = p & 0xFF, g = (p >> 8) & 0xFF, r = (p >> 16) & 0xFF;
				uint32_t a = std::max(r, std::max(g, b));
				p = put(a, defaultColor);
			}
		for (const ColorRect& c : colors)
		{
			for (int y = std::max(0L, c.rc.top); y < std::min((LONG)h, c.rc.bottom); y++)
				for (int x = std::max(0L, c.rc.left); x < std::min((LONG)w, c.rc.right); x++)
				{
					uint32_t& p = px[(size_t)y * w + x];
					p = (p & 0xFF000000) | (c.color & 0xFFFFFF);
				}
		}
	}

	//GDI の絵（上から下の並び・32bit）を用意する
	struct Canvas
	{
		HDC dc = nullptr;
		HBITMAP bmp = nullptr, old = nullptr;
		uint32_t* bits = nullptr;
		bool Create(int w, int h)
		{
			dc = CreateCompatibleDC(nullptr);
			BITMAPINFO bi = {};
			bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
			bi.bmiHeader.biWidth = w;
			bi.bmiHeader.biHeight = -h;	//上から下
			bi.bmiHeader.biPlanes = 1;
			bi.bmiHeader.biBitCount = 32;
			bi.bmiHeader.biCompression = BI_RGB;
			void* p = nullptr;
			bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &p, nullptr, 0);
			if (!bmp) return false;
			bits = (uint32_t*)p;
			old = (HBITMAP)SelectObject(dc, bmp);
			std::fill(bits, bits + (size_t)w * h, 0u);
			SetBkMode(dc, TRANSPARENT);
			SetTextColor(dc, RGB(255, 255, 255));
			return true;
		}
		~Canvas()
		{
			if (dc && old) SelectObject(dc, old);
			if (bmp) DeleteObject(bmp);
			if (dc) DeleteDC(dc);
		}
	};
	uint32_t Swap(uint32_t rgb) { return rgb; }
}

std::wstring TextTexture::ToWide(const std::string& utf8)
{
	if (utf8.empty()) return L"";
	UINT cp = CP_UTF8;
	int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8.data(), (int)utf8.size(), nullptr, 0);
	if (n == 0) { cp = CP_ACP; n = MultiByteToWideChar(CP_ACP, 0, utf8.data(), (int)utf8.size(), nullptr, 0); }
	std::wstring w(n, L'\0');
	MultiByteToWideChar(cp, 0, utf8.data(), (int)utf8.size(), &w[0], n);
	if (!w.empty() && w[0] == 0xFEFF) w.erase(0, 1);	//BOM
	return w;
}

bool TextTexture::Upload(const uint32_t* bgra, int w, int h)
{
	m_SRV.Reset();
	D3D11_TEXTURE2D_DESC td = {};
	td.Width = (UINT)w;
	td.Height = (UINT)h;
	td.MipLevels = 1;
	td.ArraySize = 1;
	td.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
	td.SampleDesc.Count = 1;
	td.Usage = D3D11_USAGE_IMMUTABLE;
	td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
	D3D11_SUBRESOURCE_DATA sd = {};
	sd.pSysMem = bgra;
	sd.SysMemPitch = (UINT)w * 4;
	Microsoft::WRL::ComPtr<ID3D11Texture2D> tex;
	if (FAILED(Renderer::GetDevice()->CreateTexture2D(&td, &sd, tex.GetAddressOf()))) return false;
	if (FAILED(Renderer::GetDevice()->CreateShaderResourceView(tex.Get(), nullptr, m_SRV.GetAddressOf()))) return false;
	m_W = w; m_H = h;
	return true;
}

bool TextTexture::CreateSolid()
{
	const uint32_t white[4] = { 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF };
	return Upload(white, 2, 2);
}

bool TextTexture::CreateLine(const std::string& utf8, const Style& style)
{
	const std::wstring text = ToWide(utf8);
	HFONT font = MakeFont(style);
	//大きさを測る
	SIZE sz = { 1, style.size };
	{
		HDC dc = CreateCompatibleDC(nullptr);
		HFONT o = (HFONT)SelectObject(dc, font);
		RECT rc = { 0, 0, 0, 0 };
		DrawTextW(dc, text.c_str(), (int)text.size(), &rc, DT_CALCRECT | DT_SINGLELINE | DT_NOPREFIX);
		sz.cx = std::max(1L, rc.right - rc.left) + 4;	//少しだけ余白（AA のはみ出し）
		sz.cy = std::max(1L, rc.bottom - rc.top) + 2;
		SelectObject(dc, o);
		DeleteDC(dc);
	}
	Canvas cv;
	if (!cv.Create(sz.cx, sz.cy)) { DeleteObject(font); return false; }
	HFONT o = (HFONT)SelectObject(cv.dc, font);
	RECT rc = { 2, 1, sz.cx, sz.cy };
	DrawTextW(cv.dc, text.c_str(), (int)text.size(), &rc, DT_SINGLELINE | DT_NOPREFIX);
	GdiFlush();
	SelectObject(cv.dc, o);
	DeleteObject(font);
	std::vector<uint32_t> px(cv.bits, cv.bits + (size_t)sz.cx * sz.cy);
	Finish(px, sz.cx, sz.cy, {}, Swap(style.color));
	return Upload(px.data(), sz.cx, sz.cy);
}

bool TextTexture::CreateDocument(const std::string& utf8, int width, const Style& body)
{
	//書き方ごとの文字の形
	Style h1 = body; h1.size = (int)(body.size * 1.55f); h1.bold = true; h1.color = 0x9FD0FF;
	Style h2 = body; h2.size = (int)(body.size * 1.15f); h2.bold = true; h2.color = 0xFFD98A;
	Style sm = body; sm.size = std::max(10, (int)(body.size * 0.80f)); sm.color = 0xB4BCCB;
	HFONT fBody = MakeFont(body), fH1 = MakeFont(h1), fH2 = MakeFont(h2), fSm = MakeFont(sm);

	//1 行ずつに分ける
	const std::wstring all = ToWide(utf8);
	std::vector<std::wstring> lines;
	{
		size_t s = 0;
		while (s <= all.size())
		{
			size_t e = all.find(L'\n', s);
			if (e == std::wstring::npos) e = all.size();
			std::wstring l = all.substr(s, e - s);
			if (!l.empty() && l.back() == L'\r') l.pop_back();
			lines.push_back(l);
			s = e + 1;
		}
	}

	//描く物の並び（1 回目：測る、2 回目：描く）
	enum Kind { Text, Gap, Rule };
	struct Item { Kind kind; std::wstring text; HFONT font; uint32_t color; int before; int height; };
	std::vector<Item> items;
	for (const std::wstring& l : lines)
	{
		if (l.rfind(L"//", 0) == 0) continue;	//メモ
		if (l.empty()) { items.push_back({ Gap, L"", nullptr, 0, 0, body.size / 2 }); continue; }
		if (l == L"---") { items.push_back({ Rule, L"", nullptr, 0x5A6478, body.size / 2, 2 + body.size / 2 }); continue; }
		if (l.rfind(L"## ", 0) == 0) { items.push_back({ Text, l.substr(3), fH2, h2.color, body.size / 2, 0 }); continue; }
		if (l.rfind(L"# ", 0) == 0) { items.push_back({ Text, l.substr(2), fH1, h1.color, body.size / 2, 0 }); continue; }
		if (l.rfind(L"> ", 0) == 0 || l == L">") { items.push_back({ Text, l.size() > 2 ? l.substr(2) : L" ", fSm, sm.color, 0, 0 }); continue; }
		items.push_back({ Text, l, fBody, body.color, 0, 0 });
	}
	//測る
	int total = 0;
	{
		HDC dc = CreateCompatibleDC(nullptr);
		for (Item& it : items)
		{
			if (it.kind == Text)
			{
				HFONT o = (HFONT)SelectObject(dc, it.font);
				RECT rc = { 0, 0, width, 0 };
				DrawTextW(dc, it.text.c_str(), (int)it.text.size(), &rc, DT_CALCRECT | DT_WORDBREAK | DT_EDITCONTROL | DT_NOPREFIX);
				it.height = std::max(1L, rc.bottom - rc.top);
				SelectObject(dc, o);
			}
			total += it.before + it.height;
		}
		DeleteDC(dc);
	}
	total = std::max(1, std::min(total + 8, kMaxTexSize));	//長すぎる時は下を切る（その時は文書を分ける）

	//描く
	Canvas cv;
	bool ok = cv.Create(width, total);
	std::vector<ColorRect> colors;
	if (ok)
	{
		int y = 0;
		for (const Item& it : items)
		{
			y += it.before;
			if (y >= total) break;
			RECT rc = { 0, y, width, std::min(total, y + it.height) };
			if (it.kind == Text)
			{
				HFONT o = (HFONT)SelectObject(cv.dc, it.font);
				DrawTextW(cv.dc, it.text.c_str(), (int)it.text.size(), &rc, DT_WORDBREAK | DT_EDITCONTROL | DT_NOPREFIX);
				SelectObject(cv.dc, o);
				colors.push_back({ rc, it.color });
			}
			else if (it.kind == Rule)
			{
				RECT line = { 0, y + it.height / 2 - 1, width, y + it.height / 2 + 1 };
				HBRUSH br = CreateSolidBrush(RGB(255, 255, 255));
				FillRect(cv.dc, &line, br);
				DeleteObject(br);
				colors.push_back({ line, it.color });
			}
			y += it.height;
		}
		GdiFlush();
	}
	DeleteObject(fBody); DeleteObject(fH1); DeleteObject(fH2); DeleteObject(fSm);
	if (!ok) return false;
	std::vector<uint32_t> px(cv.bits, cv.bits + (size_t)width * total);
	Finish(px, width, total, colors, body.color);
	return Upload(px.data(), width, total);
}
