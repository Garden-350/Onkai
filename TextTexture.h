#pragma once

//============================================================
// TextTexture（12/7）：文字を絵（テクスチャ）にする係
//   Windows の文字の描き方（GDI）で、日本語の文字を白黒の絵に描いて、D3D11 のテクスチャにする
//   フォントは Windows に入っているもの（Yu Gothic UI など）を使うので、フォントのファイルは要らない
//   文書（CreateDocument）の書き方：
//     # 見出し　　## 小見出し　　> 小さい灰色の文字（ライセンスの本文など）
//     ---：区切り線　　空行：少し空ける　　// で始まる行：表示しない（メモ用）
//============================================================

#include <d3d11.h>
#include <wrl/client.h>
#include <string>
#include <cstdint>

class TextTexture
{
public:
	struct Style
	{
		std::wstring font = L"Yu Gothic UI";	//無ければ Windows が近いフォントを使う
		int size = 24;							//文字の高さ（ピクセル）
		bool bold = false;
		uint32_t color = 0xFFFFFF;				//0xRRGGBB
	};

	//1 行の文字（折り返さない）
	bool CreateLine(const std::string& utf8, const Style& style);
	//文書（上の書き方）。width ピクセルで折り返す
	bool CreateDocument(const std::string& utf8, int width, const Style& body);
	//白い四角（線や棒を描く用）
	bool CreateSolid();

	ID3D11ShaderResourceView* SRV() const { return m_SRV.Get(); }
	int Width() const { return m_W; }
	int Height() const { return m_H; }

	static std::wstring ToWide(const std::string& utf8);

private:
	bool Upload(const uint32_t* bgra, int w, int h);
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_SRV;
	int m_W = 0, m_H = 0;
};
