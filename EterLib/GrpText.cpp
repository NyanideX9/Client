#include "StdAfx.h"
#include "../eterBase/Utils.h"
#include "GrpText.h"
#include "../UserInterface/Locale_inc.h"

CGraphicText::CGraphicText(const char* c_szFileName) : CResource(c_szFileName)
{
}

CGraphicText::~CGraphicText()
{
}

bool CGraphicText::CreateDeviceObjects()
{
	return m_fontTexture.CreateDeviceObjects();
}

void CGraphicText::DestroyDeviceObjects()
{
	m_fontTexture.DestroyDeviceObjects();
}

CGraphicFontTexture* CGraphicText::GetFontTexturePointer()
{
	return &m_fontTexture;
}

CGraphicText::TType CGraphicText::Type()
{
	static TType s_type = StringToType("CGraphicText");
	return s_type;
}

bool CGraphicText::OnLoad(int /*iSize*/, const void* /*c_pvBuf*/)
{
#ifdef ENABLE_DYNAMIC_FONTS
	char strName[32];
#else
	static char strName[32];
#endif
	int size;
	bool bItalic = false;

#ifdef ENABLE_BOLD_FONTS
	bool bBold = false;
	bool bUnderLine = false;
	bool bStrikeOut = false;
#endif


	memset(strName, 0, sizeof(strName));

	// format
	const char * p = strrchr(GetFileName(), ':');

	if (p)
	{
		const int iNameLen = MIN(int(sizeof(strName) - 1), int(p - GetFileName()));
		if (iNameLen > 0)
			memcpy(strName, GetFileName(), iNameLen);
		strName[iNameLen] = '\0';
		++p;

#ifdef ENABLE_DYNAMIC_FONTS
		char num[8];
#else
		static char num[8];
#endif
		memset(num, 0, sizeof(num));

		int i = 0;
		while (*p && isdigit(*p) && i < int(sizeof(num) - 1))
		{
			num[i++] = *(p++);
		}

		num[i] = '\0';
#ifdef ENABLE_BOLD_FONTS
		bItalic = strchr(p, 'i') != NULL;
		bBold = strchr(p, 'b') != NULL;
		bUnderLine = strchr(p, 'u') != NULL;
		bStrikeOut = strchr(p, 's') != NULL;
#else
		if(*p == 'i')
			bItalic = true;
#endif
		size = num[0] ? atoi(num) : 12;
	}
	else
	{
		p = strrchr(GetFileName(), '.');

		if (!p)
		{
			assert(!"CGraphicText::OnLoadFromFile there is no extension (ie: .fnt)");
			strName[0] = '\0';
		}
		else
		{
			const int iNameLen = MIN(int(sizeof(strName) - 1), int(p - GetFileName()));
			if (iNameLen > 0)
				memcpy(strName, GetFileName(), iNameLen);
			strName[iNameLen] = '\0';
		}

		size = 12;
	}

	if (!strName[0])
	{
		TraceError("CGraphicText::OnLoad - Invalid font resource name %s", GetFileName());
		return false;
	}

	if (!m_fontTexture.Create(strName, size, bItalic
#ifdef ENABLE_BOLD_FONTS
							  , bBold, bUnderLine, bStrikeOut
#endif
	))
		return false;

	return true;
}

void CGraphicText::OnClear()
{
	m_fontTexture.Destroy();
}

bool CGraphicText::OnIsEmpty() const
{
	return m_fontTexture.IsEmpty();
}

bool CGraphicText::OnIsType(TType type)
{
	if (CGraphicText::Type() == type)
		return true;

	return CResource::OnIsType(type);
}
//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec
