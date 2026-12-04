#pragma once

#include "GrpTexture.h"
#include "GrpImageTexture.h"
#include "GrpDIB.h"
#include "../UserInterface/Locale_inc.h"

#ifdef ENABLE_FREETYPE_SWITCH
#include <ft2build.h>
#include FT_FREETYPE_H
#endif

#include <map>
#include <vector>

class CGraphicFontTexture : public CGraphicTexture
{
public:
	typedef std::pair<WORD, wchar_t> TCharacterKey;

	typedef struct SCharacterInfomation
	{
		short index;
		short width;
		short height;
		short xOffset;
		short yOffset;
		short lineHeight;
		float left;
		float top;
		float right;
		float bottom;
		float advance;
	} TCharacterInfomation;

	typedef std::vector<TCharacterInfomation*> TPCharacterInfomationVector;

public:
	CGraphicFontTexture();
	virtual ~CGraphicFontTexture();

	void Destroy();
	bool Create(const char* c_szFontName, int fontSize, bool bItalic
#ifdef ENABLE_BOLD_FONTS
				, bool bBold, bool bUnderLine, bool bStrikeOut
#endif
	);


	bool CreateDeviceObjects();
	void DestroyDeviceObjects();

	bool CheckTextureIndex(DWORD dwTexture);
	void SelectTexture(DWORD dwTexture);

	bool UpdateTexture();

	TCharacterInfomation* GetCharacterInfomation(WORD codePage, wchar_t keyValue);
	TCharacterInfomation* UpdateCharacterInfomation(TCharacterKey code);

	bool IsEmpty() const;
#ifdef ENABLE_FREETYPE_SWITCH
	bool IsUsingFreeType() const { return m_bUseFreeTypeBackend; }
#else
	bool IsUsingFreeType() const { return false; }
#endif

protected:
	void Initialize();
	bool AppendTexture();
	HFONT GetFont(WORD codePage);

protected:
	typedef struct SGDIFontMetrics
	{
		int lineHeight;
		int ascender;
	} TGdiFontMetrics;

	typedef std::vector<CGraphicImageTexture*> TGraphicImageTexturePointerVector;
	typedef std::map<TCharacterKey, TCharacterInfomation> TCharacterInfomationMap;
	typedef std::map<WORD, HFONT> TFontMap;
	typedef std::map<WORD, TGdiFontMetrics> TGdiFontMetricsMap;

protected:
#ifdef ENABLE_FREETYPE_SWITCH
	FT_Face m_ftFace;
	DWORD* m_pAtlasBuffer;
	int m_atlasWidth;
	int m_atlasHeight;
	int m_ascender;
	int m_lineHeight;
	bool m_bUseFreeTypeBackend;
	bool m_bUseFreeTypeSyntheticBold;
#endif

	CGraphicDib m_dib;

	HFONT m_hFontOld;
	HFONT m_hFont;

	TGraphicImageTexturePointerVector m_pFontTextureVector;
	TCharacterInfomationMap m_charInfoMap;
	TFontMap m_fontMap;
	TGdiFontMetricsMap m_fontMetricsMap;

	int m_x;
	int m_y;
	int m_step;
	bool m_isDirty;

	TCHAR m_fontName[LF_FACESIZE];
	LONG m_fontSize;
	bool m_bItalic;
#ifdef ENABLE_BOLD_FONTS
	bool	m_bBold;
	bool	m_bUnderLine;
	bool	m_bStrikeOut;
#endif
};
