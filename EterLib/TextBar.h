#pragma once

#include "DibBar.h"
#include "../UserInterface/Locale_inc.h"

#ifdef ENABLE_FREETYPE_SWITCH
#include <ft2build.h>
#include FT_FREETYPE_H
#endif

class CTextBar : public CDibBar
{
public:
	CTextBar(int fontSize, bool isBold);
	virtual ~CTextBar();

	void TextOut(int ix, int iy, const char* c_szText);
	void SetTextColor(int r, int g, int b);
	void GetTextExtent(const char* c_szText, SIZE* p_size);

protected:
	void __SetFont(int fontSize, bool isBold);
	void OnCreate();

protected:
#ifdef ENABLE_FREETYPE_SWITCH
	FT_Face m_ftFace;
	DWORD m_textColor;
	int m_ascender;
	int m_lineHeight;
	bool m_bFreeTypeActive;
	bool m_bUseFreeTypeSyntheticBold;
#endif

	HFONT m_hFont;
	HFONT m_hOldFont;
	int m_gdiAscender;
	int m_gdiLineHeight;

	int m_fontSize;
	bool m_isBold;
};
