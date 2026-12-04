#include "StdAfx.h"
#include "GrpText.h"
#include "../eterBase/Stl.h"

#include "FontManager.h"
#include "Util.h"

#include <cmath>

#ifdef ENABLE_FREETYPE_SWITCH
#include FT_SYNTHESIS_H
#endif

#if defined(__FONT_TEXTURE_FIX__)
namespace
{
	constexpr int kFontTextureFixPadding = 1;
}
#endif

CGraphicFontTexture::CGraphicFontTexture()
{
	Initialize();
}

CGraphicFontTexture::~CGraphicFontTexture()
{
	Destroy();
}

void CGraphicFontTexture::Initialize()
{
	CGraphicTexture::Initialize();

#ifdef ENABLE_FREETYPE_SWITCH
	m_ftFace = nullptr;
	m_pAtlasBuffer = nullptr;
	m_atlasWidth = 0;
	m_atlasHeight = 0;
	m_ascender = 0;
	m_lineHeight = 0;
	m_bUseFreeTypeBackend = false;
	m_bUseFreeTypeSyntheticBold = false;
#endif

	m_hFontOld = NULL;
	m_hFont = NULL;
	m_isDirty = false;
	m_bItalic = false;
#ifdef ENABLE_BOLD_FONTS
	m_bBold = false;
	m_bUnderLine = false;
	m_bStrikeOut = false;
#endif
	m_fontSize = 0;
	m_x = 0;
	m_y = 0;
	m_step = 0;
	memset(m_fontName, 0, sizeof(m_fontName));
}

bool CGraphicFontTexture::IsEmpty() const
{
#ifdef ENABLE_FREETYPE_SWITCH
	if (m_bUseFreeTypeBackend)
		return m_ftFace == nullptr;
#endif

	return m_fontMap.empty();
}

void CGraphicFontTexture::Destroy()
{
#ifdef ENABLE_FREETYPE_SWITCH
	delete[] m_pAtlasBuffer;
	m_pAtlasBuffer = nullptr;

	if (m_ftFace)
	{
		FT_Done_Face(m_ftFace);
		m_ftFace = nullptr;
	}
#endif

	HDC hDC = m_dib.GetDCHandle();
	if (hDC && m_hFontOld)
		SelectObject(hDC, m_hFontOld);

	m_dib.Destroy();

	m_lpd3dTexture = NULL;
	CGraphicTexture::Destroy();
	stl_wipe(m_pFontTextureVector);
	m_charInfoMap.clear();

	for (TFontMap::iterator it = m_fontMap.begin(); it != m_fontMap.end(); ++it)
		DeleteObject((HGDIOBJ)it->second);

	m_fontMap.clear();
	m_fontMetricsMap.clear();
	Initialize();
}

bool CGraphicFontTexture::CreateDeviceObjects()
{
	return true;
}

void CGraphicFontTexture::DestroyDeviceObjects()
{
}

bool CGraphicFontTexture::Create(const char* c_szFontName, int fontSize, bool bItalic
#ifdef ENABLE_BOLD_FONTS
	, bool bBold, bool bUnderLine, bool bStrikeOut
#endif
)
{
	Destroy();

	strncpy(m_fontName, c_szFontName ? c_szFontName : "", sizeof(m_fontName) - 1);
	m_fontName[sizeof(m_fontName) - 1] = '\0';
	m_fontSize = fontSize;
	m_bItalic = bItalic;
#ifdef ENABLE_BOLD_FONTS
	m_bBold		= bBold;
	m_bUnderLine = bUnderLine;
	m_bStrikeOut = bStrikeOut;
#endif

	DWORD width = 256;
	DWORD height = 256;
	if (GetMaxTextureWidth() > 512)
		width = 512;
	if (GetMaxTextureHeight() > 512)
		height = 512;

#ifdef ENABLE_FREETYPE_SWITCH
	if (IsRuntimeFreeTypeEnabled())
	{
		bool bUseSyntheticBold = false;
		m_atlasWidth = static_cast<int>(width);
		m_atlasHeight = static_cast<int>(height);
		m_pAtlasBuffer = new DWORD[width * height];
		memset(m_pAtlasBuffer, 0, width * height * sizeof(DWORD));

		m_ftFace = CFontManager::Instance().CreateFace(c_szFontName,
#ifdef ENABLE_BOLD_FONTS
			m_bBold,
#else
			false,
#endif
			&bUseSyntheticBold);
		if (!m_ftFace && c_szFontName && stricmp(c_szFontName, GetFontFaceFromCodePage(GetDefaultCodePage())) != 0)
			m_ftFace = CFontManager::Instance().CreateFace(GetFontFaceFromCodePage(GetDefaultCodePage()),
#ifdef ENABLE_BOLD_FONTS
				m_bBold,
#else
				false,
#endif
				&bUseSyntheticBold);

		if (m_ftFace)
		{
			int pixelSize = (fontSize < 0) ? -fontSize : fontSize;
			if (pixelSize <= 0)
				pixelSize = 12;

			if (FT_Set_Pixel_Sizes(m_ftFace, 0, pixelSize) == 0)
			{
				if (bItalic)
				{
					FT_Matrix matrix;
					matrix.xx = 0x10000L;
					matrix.xy = 0x5800L;
					matrix.yx = 0;
					matrix.yy = 0x10000L;
					FT_Set_Transform(m_ftFace, &matrix, NULL);
				}
				else
				{
					FT_Set_Transform(m_ftFace, NULL, NULL);
				}

				m_ascender = static_cast<int>(m_ftFace->size->metrics.ascender >> 6);
				m_lineHeight = static_cast<int>(m_ftFace->size->metrics.height >> 6);
				if (m_lineHeight <= 0)
					m_lineHeight = pixelSize;

				m_bUseFreeTypeBackend = true;
				m_bUseFreeTypeSyntheticBold = bUseSyntheticBold;

				if (!AppendTexture())
				{
					Destroy();
					return false;
				}

				return true;
			}

			TraceError("CGraphicFontTexture::Create - FT_Set_Pixel_Sizes failed for '%s'", c_szFontName ? c_szFontName : "(null)");
		}
		else
		{
			TraceError("CGraphicFontTexture::Create - Failed to create FreeType face for '%s', falling back to GDI",
				c_szFontName ? c_szFontName : "(null)");
		}

		delete[] m_pAtlasBuffer;
		m_pAtlasBuffer = nullptr;
		m_atlasWidth = 0;
		m_atlasHeight = 0;
	}
#endif

	if (!m_dib.Create(ms_hDC, width, height))
		return false;

	memset(m_dib.GetPointer(), 0, width * height * sizeof(DWORD));

	HDC hDC = m_dib.GetDCHandle();
	m_hFont = GetFont(GetDefaultCodePage());
	m_hFontOld = (HFONT)SelectObject(hDC, m_hFont);
	SetTextColor(hDC, RGB(255, 255, 255));
	SetBkColor(hDC, 0);
	SetBkMode(hDC, TRANSPARENT);

	if (!AppendTexture())
	{
		Destroy();
		return false;
	}

	return true;
}

HFONT CGraphicFontTexture::GetFont(WORD codePage)
{
	TFontMap::iterator it = m_fontMap.find(codePage);
	if (it != m_fontMap.end())
		return it->second;

	LOGFONT logFont;
	memset(&logFont, 0, sizeof(LOGFONT));

	logFont.lfHeight = m_fontSize;
	logFont.lfEscapement = 0;
	logFont.lfOrientation = 0;

#ifdef ENABLE_BOLD_FONTS
		logFont.lfWeight			= (m_bBold) ? FW_BOLD : FW_NORMAL;
#else
		logFont.lfWeight			= FW_NORMAL;
#endif
	logFont.lfItalic = (BYTE)m_bItalic;
#ifdef ENABLE_BOLD_FONTS
		logFont.lfUnderline			= (BYTE)m_bUnderLine;
		logFont.lfStrikeOut			= (BYTE)m_bStrikeOut;
#else
		logFont.lfUnderline			= FALSE;
		logFont.lfStrikeOut			= FALSE;
#endif
	logFont.lfCharSet = GetCharsetFromCodePage(codePage);
#if defined(__FONT_TEXTURE_FIX__)
	logFont.lfOutPrecision = OUT_TT_PRECIS;
#else
	logFont.lfOutPrecision = OUT_DEFAULT_PRECIS;
#endif
	logFont.lfClipPrecision = CLIP_DEFAULT_PRECIS;
	logFont.lfQuality = ANTIALIASED_QUALITY;
	logFont.lfPitchAndFamily = DEFAULT_PITCH;
	strcpy(logFont.lfFaceName, m_fontName);

	HFONT hFont = CreateFontIndirect(&logFont);
	TGdiFontMetrics gdiMetrics = { 0, 0 };

	HDC hDC = m_dib.GetDCHandle();
	if (hDC && hFont)
	{
		HGDIOBJ hOldSelectedFont = SelectObject(hDC, hFont);
		TEXTMETRIC textMetric;
		if (GetTextMetrics(hDC, &textMetric))
		{
			gdiMetrics.lineHeight = textMetric.tmHeight;
			gdiMetrics.ascender = textMetric.tmAscent;
		}

		if (hOldSelectedFont)
			SelectObject(hDC, hOldSelectedFont);
	}

	if (gdiMetrics.lineHeight <= 0)
	{
		gdiMetrics.lineHeight = abs(m_fontSize);
		if (gdiMetrics.lineHeight <= 0)
			gdiMetrics.lineHeight = 12;
	}

	if (gdiMetrics.ascender <= 0)
		gdiMetrics.ascender = gdiMetrics.lineHeight;

	m_fontMap.insert(TFontMap::value_type(codePage, hFont));
	m_fontMetricsMap.insert(TGdiFontMetricsMap::value_type(codePage, gdiMetrics));
	return hFont;
}

bool CGraphicFontTexture::AppendTexture()
{
	CGraphicImageTexture* pNewTexture = new CGraphicImageTexture;

#ifdef ENABLE_FREETYPE_SWITCH
	if (m_bUseFreeTypeBackend)
	{
		if (!pNewTexture->Create(m_atlasWidth, m_atlasHeight, D3DFMT_A8R8G8B8))
		{
			delete pNewTexture;
			return false;
		}
	}
	else
#endif
	{
		if (!pNewTexture->Create(m_dib.GetWidth(), m_dib.GetHeight(), D3DFMT_A4R4G4B4))
		{
			delete pNewTexture;
			return false;
		}
	}

	m_pFontTextureVector.push_back(pNewTexture);
	return true;
}

bool CGraphicFontTexture::UpdateTexture()
{
	if (!m_isDirty)
		return true;

	m_isDirty = false;

	CGraphicImageTexture* pFontTexture = m_pFontTextureVector.back();
	if (!pFontTexture)
		return false;

#ifdef ENABLE_FREETYPE_SWITCH
	if (m_bUseFreeTypeBackend)
	{
		DWORD* pdwDst;
		int pitch = 0;
		if (!pFontTexture->Lock(&pitch, reinterpret_cast<void**>(&pdwDst)))
			return false;

		pitch /= 4;
		DWORD* pdwSrc = m_pAtlasBuffer;
		for (int y = 0; y < m_atlasHeight; ++y, pdwDst += pitch, pdwSrc += m_atlasWidth)
			memcpy(pdwDst, pdwSrc, m_atlasWidth * sizeof(DWORD));

		pFontTexture->Unlock();
		return true;
	}
#endif

	WORD* pwDst;
	int pitch;
	if (!pFontTexture->Lock(&pitch, (void**)&pwDst))
		return false;

	pitch /= 2;

	int width = m_dib.GetWidth();
	int height = m_dib.GetHeight();
	DWORD* pdwSrc = (DWORD*)m_dib.GetPointer();

	for (int y = 0; y < height; ++y, pwDst += pitch, pdwSrc += width)
		for (int x = 0; x < width; ++x)
			pwDst[x] = (WORD)pdwSrc[x];

	pFontTexture->Unlock();
	return true;
}

CGraphicFontTexture::TCharacterInfomation* CGraphicFontTexture::GetCharacterInfomation(WORD codePage, wchar_t keyValue)
{
	TCharacterKey code(codePage, keyValue);
	TCharacterInfomationMap::iterator it = m_charInfoMap.find(code);

	if (it == m_charInfoMap.end())
		return UpdateCharacterInfomation(code);

	return &it->second;
}

CGraphicFontTexture::TCharacterInfomation* CGraphicFontTexture::UpdateCharacterInfomation(TCharacterKey code)
{
#ifdef ENABLE_FREETYPE_SWITCH
	if (m_bUseFreeTypeBackend)
	{
		if (!m_ftFace)
			return NULL;

		wchar_t keyValue = code.second;
		if (keyValue == 0x08)
			keyValue = L' ';

		FT_UInt glyphIndex = FT_Get_Char_Index(m_ftFace, keyValue);
		if (glyphIndex == 0 && keyValue != L' ')
		{
			glyphIndex = FT_Get_Char_Index(m_ftFace, L' ');
			if (glyphIndex == 0)
				return NULL;
		}

		if (FT_Load_Glyph(m_ftFace, glyphIndex, FT_LOAD_DEFAULT) != 0)
			return NULL;

		if (m_bUseFreeTypeSyntheticBold)
			FT_GlyphSlot_Embolden(m_ftFace->glyph);

		if (FT_Render_Glyph(m_ftFace->glyph, FT_RENDER_MODE_NORMAL) != 0)
			return NULL;

		FT_GlyphSlot slot = m_ftFace->glyph;
		FT_Bitmap& bitmap = slot->bitmap;

		int glyphWidth = bitmap.width;
		int glyphHeight = bitmap.rows;
		int bearingX = slot->bitmap_left;
		int bearingY = slot->bitmap_top;
		int yOffset = m_ascender - bearingY;
		if (yOffset < 0)
			yOffset = 0;

		int lineHeight = m_lineHeight > 0 ? m_lineHeight : glyphHeight;
		if (glyphHeight > 0 && yOffset + glyphHeight > lineHeight)
			lineHeight = yOffset + glyphHeight;
#if defined(__FONT_TEXTURE_FIX__)
		const int atlasPadding = kFontTextureFixPadding;
#else
		const int atlasPadding = 0;
#endif

		float advance = static_cast<float>(std::ceil(static_cast<double>(slot->advance.x) / 64.0));
		if (advance < 0.0f)
			advance = 0.0f;

		if (glyphWidth == 0 || glyphHeight == 0)
		{
			TCharacterInfomation& rNewCharInfo = m_charInfoMap[code];
			rNewCharInfo.index = static_cast<short>(m_pFontTextureVector.size() - 1);
			rNewCharInfo.width = 0;
			rNewCharInfo.height = 0;
			rNewCharInfo.xOffset = 0;
			rNewCharInfo.yOffset = 0;
			rNewCharInfo.lineHeight = static_cast<short>(lineHeight);
			rNewCharInfo.left = 0.0f;
			rNewCharInfo.top = 0.0f;
			rNewCharInfo.right = 0.0f;
			rNewCharInfo.bottom = 0.0f;
			rNewCharInfo.advance = advance;
			return &rNewCharInfo;
		}

		const int atlasCellWidth = glyphWidth + atlasPadding * 2;
		const int atlasCellHeight = glyphHeight + atlasPadding * 2;
		if (m_x + atlasCellWidth >= (m_atlasWidth - 1))
		{
			m_y += (m_step + 1);
			m_step = 0;
			m_x = 0;

			if (m_y + atlasCellHeight >= (m_atlasHeight - 1))
			{
				if (!UpdateTexture())
					return NULL;

				if (!AppendTexture())
					return NULL;

				memset(m_pAtlasBuffer, 0, m_atlasWidth * m_atlasHeight * sizeof(DWORD));
				m_y = 0;
			}
		}

		const int atlasX = m_x + atlasPadding;
		const int atlasY = m_y + atlasPadding;
		for (int row = 0; row < glyphHeight; ++row)
		{
			const int dstY = atlasY + row;
			if (dstY < 0 || dstY >= m_atlasHeight)
				continue;

			const unsigned char* srcRow = bitmap.buffer + row * bitmap.pitch;
			DWORD* dstRow = m_pAtlasBuffer + dstY * m_atlasWidth + atlasX;

			for (int col = 0; col < glyphWidth; ++col)
			{
				const unsigned char alpha = srcRow[col];
				if (alpha)
					dstRow[col] = (static_cast<DWORD>(alpha) << 24) | 0x00FFFFFF;
			}
		}

		float rhwidth = 1.0f / static_cast<float>(m_atlasWidth);
		float rhheight = 1.0f / static_cast<float>(m_atlasHeight);

		TCharacterInfomation& rNewCharInfo = m_charInfoMap[code];
		rNewCharInfo.index = static_cast<short>(m_pFontTextureVector.size() - 1);
		rNewCharInfo.width = static_cast<short>(glyphWidth);
		rNewCharInfo.height = static_cast<short>(glyphHeight);
		rNewCharInfo.xOffset = static_cast<short>(bearingX);
		rNewCharInfo.yOffset = static_cast<short>(yOffset);
		rNewCharInfo.lineHeight = static_cast<short>(lineHeight);
		rNewCharInfo.left = static_cast<float>(atlasX) * rhwidth;
		rNewCharInfo.top = static_cast<float>(atlasY) * rhheight;
		rNewCharInfo.right = static_cast<float>(atlasX + glyphWidth) * rhwidth;
		rNewCharInfo.bottom = static_cast<float>(atlasY + glyphHeight) * rhheight;
		rNewCharInfo.advance = advance;

		m_x += atlasCellWidth + 1;
		if (m_step < atlasCellHeight)
			m_step = atlasCellHeight;

		m_isDirty = true;
		return &rNewCharInfo;
	}
#endif

	HDC hDC = m_dib.GetDCHandle();
	SelectObject(hDC, GetFont(code.first));

	wchar_t keyValue = code.second;
	if (keyValue == 0x08)
		keyValue = L' ';

	ABCFLOAT stABC;
	SIZE size;
	if (!GetTextExtentPoint32W(hDC, &keyValue, 1, &size) || !GetCharABCWidthsFloatW(hDC, keyValue, keyValue, &stABC))
		return NULL;

	size.cx = (LONG)stABC.abcfB;
	if (stABC.abcfA > 0.0f)
		size.cx += (LONG)ceilf(stABC.abcfA);
	if (stABC.abcfC > 0.0f)
		size.cx += (LONG)ceilf(stABC.abcfC);
	size.cx++;

	LONG lAdvance = (LONG)ceilf(stABC.abcfA + stABC.abcfB + stABC.abcfC);

	TGdiFontMetricsMap::const_iterator metricsIt = m_fontMetricsMap.find(code.first);
	const int glyphCellHeight = (metricsIt != m_fontMetricsMap.end())
		? std::max<int>(size.cy, metricsIt->second.lineHeight)
		: size.cy;

	int width = m_dib.GetWidth();
	int height = m_dib.GetHeight();
#if defined(__FONT_TEXTURE_FIX__)
	const int atlasPadding = kFontTextureFixPadding;
#else
	const int atlasPadding = 0;
#endif

	const int atlasCellWidth = size.cx + atlasPadding * 2;
	const int atlasCellHeight = glyphCellHeight + atlasPadding * 2;
	if (m_x + atlasCellWidth >= (width - 1))
	{
		m_y += (m_step + 1);
		m_step = 0;
		m_x = 0;

		if (m_y + atlasCellHeight >= (height - 1))
		{
			if (!UpdateTexture())
				return NULL;

			if (!AppendTexture())
				return NULL;

			memset(m_dib.GetPointer(), 0, width * height * sizeof(DWORD));
			m_y = 0;
		}
	}

	const int atlasX = m_x + atlasPadding;
	const int atlasY = m_y + atlasPadding;
	TextOutW(hDC, atlasX, atlasY, &keyValue, 1);

	int nChrWidth = size.cx;
	int nChrHeight = glyphCellHeight;
	int nDIBWidth = m_dib.GetWidth();

	DWORD* pdwDIBData = (DWORD*)m_dib.GetPointer();
	DWORD* pdwDIBRow = pdwDIBData + nDIBWidth * atlasY + atlasX;

	for (int nChrY = 0; nChrY < nChrHeight; ++nChrY, pdwDIBRow += nDIBWidth)
		for (int nChrX = 0; nChrX < nChrWidth; ++nChrX)
			pdwDIBRow[nChrX] = (pdwDIBRow[nChrX] & 0xff) ? 0xffff : 0;

	float rhwidth = 1.0f / float(width);
	float rhheight = 1.0f / float(height);

	TCharacterInfomation& rNewCharInfo = m_charInfoMap[code];
	rNewCharInfo.index = (short)(m_pFontTextureVector.size() - 1);
	rNewCharInfo.width = (short)size.cx;
	rNewCharInfo.height = (short)glyphCellHeight;
	rNewCharInfo.xOffset = 0;
	rNewCharInfo.yOffset = 0;
	rNewCharInfo.lineHeight = (short)glyphCellHeight;
	rNewCharInfo.left = float(atlasX) * rhwidth;
	rNewCharInfo.top = float(atlasY) * rhheight;
	rNewCharInfo.right = float(atlasX + size.cx) * rhwidth;
	rNewCharInfo.bottom = float(atlasY + glyphCellHeight) * rhheight;
	rNewCharInfo.advance = (float)lAdvance;

	static constexpr int CHAR_SPACING = 2;
	m_x += atlasCellWidth + CHAR_SPACING;

	if (m_step < atlasCellHeight + CHAR_SPACING)
		m_step = atlasCellHeight + CHAR_SPACING;

	m_isDirty = true;
	return &rNewCharInfo;
}

bool CGraphicFontTexture::CheckTextureIndex(DWORD dwTexture)
{
	return dwTexture < m_pFontTextureVector.size();
}

void CGraphicFontTexture::SelectTexture(DWORD dwTexture)
{
	assert(CheckTextureIndex(dwTexture));
	m_lpd3dTexture = m_pFontTextureVector[dwTexture]->GetD3DTexture();
}
