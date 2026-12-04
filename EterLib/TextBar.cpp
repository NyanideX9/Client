#include "StdAfx.h"
#include "TextBar.h"
#include "FontManager.h"
#include "Util.h"

#ifdef ENABLE_FREETYPE_SWITCH
#include FT_SYNTHESIS_H
#endif

#include <vector>

void CTextBar::__SetFont(int fontSize, bool isBold)
{
	HDC hdc = m_dib.GetDCHandle();
	if (hdc && m_hOldFont)
	{
		SelectObject(hdc, m_hOldFont);
		m_hOldFont = NULL;
	}

	if (m_hFont)
	{
		DeleteObject(m_hFont);
		m_hFont = NULL;
	}

#ifdef ENABLE_FREETYPE_SWITCH
	if (m_ftFace)
	{
		FT_Done_Face(m_ftFace);
		m_ftFace = nullptr;
	}

	m_bUseFreeTypeSyntheticBold = false;

	if (m_bFreeTypeActive)
	{
		const char* c_szFaceName = GetFontFaceFromCodePage(GetDefaultCodePage());
		m_ftFace = CFontManager::Instance().CreateFace(c_szFaceName, isBold, &m_bUseFreeTypeSyntheticBold);
		if (!m_ftFace)
			m_ftFace = CFontManager::Instance().CreateFace("Tahoma", isBold, &m_bUseFreeTypeSyntheticBold);

		if (m_ftFace)
		{
			int pixelSize = fontSize < 0 ? -fontSize : fontSize;
			if (pixelSize <= 0)
				pixelSize = 12;

			if (FT_Set_Pixel_Sizes(m_ftFace, 0, pixelSize) == 0)
			{
				m_ascender = static_cast<int>(m_ftFace->size->metrics.ascender >> 6);
				m_lineHeight = static_cast<int>(m_ftFace->size->metrics.height >> 6);
				if (m_lineHeight <= 0)
					m_lineHeight = pixelSize;
				return;
			}

			FT_Done_Face(m_ftFace);
			m_ftFace = nullptr;
		}

		m_bFreeTypeActive = false;
	}
#endif

	LOGFONT logFont;
	memset(&logFont, 0, sizeof(LOGFONT));

	logFont.lfHeight = fontSize;
	logFont.lfEscapement = 0;
	logFont.lfOrientation = 0;
	logFont.lfWeight = isBold ? FW_BOLD : FW_NORMAL;
	logFont.lfItalic = FALSE;
	logFont.lfUnderline = FALSE;
	logFont.lfStrikeOut = FALSE;
	logFont.lfCharSet = GetCharsetFromCodePage(GetDefaultCodePage());
#ifdef __FONT_TEXTURE_FIX__
	logFont.lfOutPrecision = OUT_TT_PRECIS;
#else
	logFont.lfOutPrecision = OUT_DEFAULT_PRECIS;
#endif
	logFont.lfClipPrecision = CLIP_DEFAULT_PRECIS;
	logFont.lfQuality = ANTIALIASED_QUALITY;
	logFont.lfPitchAndFamily = DEFAULT_PITCH;
	strcpy(logFont.lfFaceName, GetFontFaceFromCodePage(GetDefaultCodePage()));

	m_hFont = CreateFontIndirect(&logFont);

	m_hOldFont = (HFONT)SelectObject(hdc, m_hFont);

	TEXTMETRIC textMetric;
	if (hdc && GetTextMetrics(hdc, &textMetric))
	{
		m_gdiAscender = textMetric.tmAscent;
		m_gdiLineHeight = textMetric.tmHeight;
	}
	else
	{
		m_gdiAscender = 0;
		m_gdiLineHeight = abs(fontSize);
		if (m_gdiLineHeight <= 0)
			m_gdiLineHeight = 12;
	}
}

void CTextBar::SetTextColor(int r, int g, int b)
{
#ifdef ENABLE_FREETYPE_SWITCH
	if (m_bFreeTypeActive)
	{
		m_textColor = static_cast<DWORD>(r) | (static_cast<DWORD>(g) << 8) | (static_cast<DWORD>(b) << 16);
		return;
	}
#endif

	HDC hDC = m_dib.GetDCHandle();
	::SetTextColor(hDC, RGB(r, g, b));
}

void CTextBar::GetTextExtent(const char* c_szText, SIZE* p_size)
{
	if (!p_size)
		return;

	if (!c_szText || !c_szText[0])
	{
		p_size->cx = 0;
		p_size->cy = 0;
		return;
	}

#ifdef ENABLE_FREETYPE_SWITCH
	if (m_bFreeTypeActive && m_ftFace)
	{
		const int srcLen = (int)strlen(c_szText);
		std::vector<wchar_t> wText(srcLen + 1, 0);
		const int wLen = MultiByteToWideChar(GetDefaultCodePage(), 0, c_szText, srcLen, &wText[0], srcLen + 1);
		int totalAdvance = 0;

		for (int i = 0; i < wLen; ++i)
		{
			FT_UInt glyphIndex = FT_Get_Char_Index(m_ftFace, wText[i]);
			if (glyphIndex == 0)
				glyphIndex = FT_Get_Char_Index(m_ftFace, L' ');

			if (FT_Load_Glyph(m_ftFace, glyphIndex, FT_LOAD_DEFAULT) == 0)
			{
				if (m_bUseFreeTypeSyntheticBold)
					FT_GlyphSlot_Embolden(m_ftFace->glyph);

				totalAdvance += (int)ceilf((float)m_ftFace->glyph->advance.x / 64.0f) + 1;
			}
		}

		p_size->cx = totalAdvance;
		p_size->cy = m_lineHeight;
		return;
	}
#endif

	HDC hDC = m_dib.GetDCHandle();
	GetTextExtentPoint32(hDC, c_szText, strlen(c_szText), p_size);
	if (m_gdiLineHeight > 0)
		p_size->cy = std::max<LONG>(p_size->cy, m_gdiLineHeight);
}

void CTextBar::TextOut(int ix, int iy, const char* c_szText)
{
	if (!c_szText || !c_szText[0])
		return;

#ifdef ENABLE_FREETYPE_SWITCH
	if (m_bFreeTypeActive && m_ftFace)
	{
		const int srcLen = (int)strlen(c_szText);
		std::vector<wchar_t> wText(srcLen + 1, 0);
		const int wLen = MultiByteToWideChar(GetDefaultCodePage(), 0, c_szText, srcLen, &wText[0], srcLen + 1);
		if (wLen <= 0)
			return;

		if (m_isBold)
		{
			SIZE size = { 0, 0 };
			GetTextExtent(c_szText, &size);
			ix = (500 - size.cx) / 2;
		}

		DWORD* pdwBuffer = (DWORD*)m_dib.GetPointer();
		const int bufWidth = m_dib.GetWidth();
		const int bufHeight = m_dib.GetHeight();
		const DWORD r = (m_textColor >> 0) & 0xFF;
		const DWORD g = (m_textColor >> 8) & 0xFF;
		const DWORD b = (m_textColor >> 16) & 0xFF;
		int penX = ix;

		for (int i = 0; i < wLen; ++i)
		{
			FT_UInt glyphIndex = FT_Get_Char_Index(m_ftFace, wText[i]);
			if (glyphIndex == 0)
				glyphIndex = FT_Get_Char_Index(m_ftFace, L' ');

			if (FT_Load_Glyph(m_ftFace, glyphIndex, FT_LOAD_DEFAULT) != 0)
				continue;

			if (m_bUseFreeTypeSyntheticBold)
				FT_GlyphSlot_Embolden(m_ftFace->glyph);

			if (FT_Render_Glyph(m_ftFace->glyph, FT_RENDER_MODE_NORMAL) != 0)
				continue;

			FT_GlyphSlot slot = m_ftFace->glyph;
			FT_Bitmap& bitmap = slot->bitmap;
			const int bmpX = penX + slot->bitmap_left;
			const int bmpY = iy + m_ascender - slot->bitmap_top;

			for (int row = 0; row < (int)bitmap.rows; ++row)
			{
				const int destY = bmpY + row;
				if (destY < 0 || destY >= bufHeight)
					continue;

				const unsigned char* srcRow = bitmap.buffer + row * bitmap.pitch;
				DWORD* dstRow = pdwBuffer + destY * bufWidth;

				for (int col = 0; col < (int)bitmap.width; ++col)
				{
					const int destX = bmpX + col;
					if (destX < 0 || destX >= bufWidth)
						continue;

					const unsigned char alpha = srcRow[col];
					if (!alpha)
						continue;

					dstRow[destX] = (static_cast<DWORD>(alpha) << 24) | (r << 16) | (g << 8) | b;
				}
			}

			penX += (int)ceilf((float)slot->advance.x / 64.0f) + 1;
		}

		Invalidate();
		return;
	}
#endif

	m_dib.TextOut(ix, iy, c_szText);
	Invalidate();
}

void CTextBar::OnCreate()
{
	m_dib.SetBkMode(TRANSPARENT);
	__SetFont(m_fontSize, m_isBold);
}

CTextBar::CTextBar(int fontSize, bool isBold)
{
#ifdef ENABLE_FREETYPE_SWITCH
	m_ftFace = nullptr;
	m_textColor = 0x00FFFFFF;
	m_ascender = 0;
	m_lineHeight = 0;
	m_bFreeTypeActive = IsRuntimeFreeTypeEnabled();
	m_bUseFreeTypeSyntheticBold = false;
#endif

	m_hFont = NULL;
	m_hOldFont = NULL;
	m_gdiAscender = 0;
	m_gdiLineHeight = 0;
	m_fontSize = fontSize;
	m_isBold = isBold;
}

CTextBar::~CTextBar()
{
#ifdef ENABLE_FREETYPE_SWITCH
	if (m_ftFace)
	{
		FT_Done_Face(m_ftFace);
		m_ftFace = nullptr;
	}
#endif

	HDC hdc = m_dib.GetDCHandle();
	if (hdc && m_hOldFont)
		SelectObject(hdc, m_hOldFont);

	if (m_hFont)
	{
		DeleteObject(m_hFont);
		m_hFont = NULL;
	}
}
