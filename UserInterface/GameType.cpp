#include "StdAfx.h"
#include "GameType.h"
#include "Packet.h"
#include "../EterLib/GrpText.h"
#include "../EterLib/ResourceManager.h"
#ifdef ENABLE_DYNAMIC_FONTS
	#include "PythonTextTail.h"
	extern void GraphicTextInstancesReload(CGraphicText* pkDefaultFont);
	extern void GraphicTextInstancesReloadAll(CGraphicText* pkDefaultFont);
#endif

std::string g_strResourcePath = "d:/ymir work/";
std::string g_strImagePath = "d:/ymir work/ui/";

std::string g_strGuildSymbolPathName = "mark/10/";

// DEFAULT_FONT
static std::string gs_strDefaultFontName = "±¼¸²Ã¼:12.fnt";
static std::string gs_strDefaultItalicFontName = "±¼¸²Ã¼:12i.fnt";
static CResource* gs_pkDefaultFont = NULL;
static CResource* gs_pkDefaultItalicFont = NULL;

static bool gs_isReloadDefaultFont = false;

typedef std::map<std::string, CGraphicText*> TFontTextResourceCache;
static TFontTextResourceCache gs_mapFontTextResourceCache;

static std::string BuildFontTextResourceName(const char* c_szFontName)
{
	std::string stFontName = c_szFontName ? c_szFontName : "";

	if (stFontName.empty())
		return stFontName;

	if (stFontName.length() < 4 || 0 != _stricmp(stFontName.c_str() + stFontName.length() - 4, ".fnt"))
		stFontName += ".fnt";

	return stFontName;
}

static CGraphicText* LoadFontTextResourceByFileName(const std::string& c_rstFontFileName)
{
	if (c_rstFontFileName.empty())
		return NULL;

	CResource* pkRes = CResourceManager::Instance().GetTypeResourcePointer(c_rstFontFileName.c_str());
	if (!pkRes)
	{
		TraceError("LoadFontTextResourceByFileName - Cannot load font resource %s", c_rstFontFileName.c_str());
		return NULL;
	}

	if (!pkRes->IsType(CGraphicText::Type()))
	{
		TraceError("LoadFontTextResourceByFileName - Invalid font resource type %s", c_rstFontFileName.c_str());
		return NULL;
	}

	CGraphicText* pkFont = static_cast<CGraphicText*>(pkRes);
	gs_mapFontTextResourceCache[c_rstFontFileName] = pkFont;
	return pkFont;
}

static bool AcquireDefaultFontResource(const std::string& c_rstFontFileName, CResource** ppkRes)
{
	if (!ppkRes)
		return false;

	CGraphicText* pkFont = LoadFontTextResourceByFileName(c_rstFontFileName);
	if (!pkFont)
		return false;

	pkFont->AddReference();
	*ppkRes = pkFont;
	return true;
}

static bool ReloadDefaultFonts();

CGraphicText* LoadFontTextResource(const char* c_szFontName)
{
	return LoadFontTextResourceByFileName(BuildFontTextResourceName(c_szFontName));
}

void ReloadAllFontTextResources()
{
	TFontTextResourceCache::iterator it = gs_mapFontTextResourceCache.begin();
	for (; it != gs_mapFontTextResourceCache.end(); ++it)
	{
		CGraphicText* pkFont = it->second;
		if (!pkFont)
			continue;

		pkFont->Reload();
	}


#ifdef ENABLE_DYNAMIC_FONTS
	CPythonTextTail::Instance().Initialize();
	GraphicTextInstancesReloadAll(static_cast<CGraphicText*>(gs_pkDefaultFont));
#endif
}

void DefaultFont_Startup()
{
	gs_pkDefaultFont = NULL;
	gs_pkDefaultItalicFont = NULL;
	gs_isReloadDefaultFont = false;
}

void DefaultFont_Cleanup()
{
	if (gs_pkDefaultFont)
	{
		gs_pkDefaultFont->Release();
		gs_pkDefaultFont = NULL;
	}

	if (gs_pkDefaultItalicFont)
	{
		gs_pkDefaultItalicFont->Release();
		gs_pkDefaultItalicFont = NULL;
	}
}

void DefaultFont_SetName(const char * c_szFontName
#ifdef ENABLE_DYNAMIC_FONTS
	, bool reload
#endif
						)
{
	if (!c_szFontName || !c_szFontName[0])
	{
		TraceError("DefaultFont_SetName - Invalid font name");
		return;
	}

	gs_strDefaultFontName = BuildFontTextResourceName(c_szFontName);

	gs_strDefaultItalicFontName = c_szFontName;
	if (gs_strDefaultItalicFontName.length() >= 4 && 0 == _stricmp(gs_strDefaultItalicFontName.c_str() + gs_strDefaultItalicFontName.length() - 4, ".fnt"))
		gs_strDefaultItalicFontName.erase(gs_strDefaultItalicFontName.length() - 4);

	if (strchr(gs_strDefaultItalicFontName.c_str(), ':'))
		gs_strDefaultItalicFontName += "i";
	gs_strDefaultItalicFontName += ".fnt";

	gs_isReloadDefaultFont = true;
#ifdef ENABLE_DYNAMIC_FONTS
	if (reload)
	{
		if (!ReloadDefaultFonts())
			return;

		CPythonTextTail::Instance().Initialize();
		GraphicTextInstancesReload(static_cast<CGraphicText*>(gs_pkDefaultFont));
	}
#endif
}

bool ReloadDefaultFonts()
{
	CResource* pkNewFont = NULL;
	CResource* pkNewItalicFont = NULL;

	if (!AcquireDefaultFontResource(gs_strDefaultFontName, &pkNewFont))
		return false;

	if (!AcquireDefaultFontResource(gs_strDefaultItalicFontName, &pkNewItalicFont))
	{
		pkNewFont->Release();
		return false;
	}

	gs_isReloadDefaultFont = false;

	if (gs_pkDefaultFont)
		gs_pkDefaultFont->Release();
	gs_pkDefaultFont = pkNewFont;

	if (gs_pkDefaultItalicFont)
		gs_pkDefaultItalicFont->Release();
	gs_pkDefaultItalicFont = pkNewItalicFont;

	return true;
}

CResource* DefaultFont_GetResource()
{
	if ((!gs_pkDefaultFont || gs_isReloadDefaultFont) && !ReloadDefaultFonts())
		return NULL;

	return gs_pkDefaultFont;
}

CResource* DefaultItalicFont_GetResource()
{
	if ((!gs_pkDefaultItalicFont || gs_isReloadDefaultFont) && !ReloadDefaultFonts())
		return NULL;

	return gs_pkDefaultItalicFont;
}

// END_OF_DEFAULT_FONT

void SetGuildSymbolPath(const char * c_szPathName)
{
	g_strGuildSymbolPathName = "mark/";
	g_strGuildSymbolPathName += c_szPathName;
	g_strGuildSymbolPathName += "/";
}

const char * GetGuildSymbolFileName(DWORD dwGuildID)
{
	return _getf("%s%03d.jpg", g_strGuildSymbolPathName.c_str(), dwGuildID);
}

BYTE c_aSlotTypeToInvenType[SLOT_TYPE_MAX] =
{
	RESERVED_WINDOW,		// SLOT_TYPE_NONE
	INVENTORY,				// SLOT_TYPE_INVENTORY
	RESERVED_WINDOW,		// SLOT_TYPE_SKILL
	RESERVED_WINDOW,		// SLOT_TYPE_EMOTION
	RESERVED_WINDOW,		// SLOT_TYPE_SHOP
	RESERVED_WINDOW,		// SLOT_TYPE_EXCHANGE_OWNER
	RESERVED_WINDOW,		// SLOT_TYPE_EXCHANGE_TARGET
	RESERVED_WINDOW,		// SLOT_TYPE_QUICK_SLOT
	RESERVED_WINDOW,
	RESERVED_WINDOW,		// SLOT_TYPE_PRIVATE_SHOP
	RESERVED_WINDOW,
	DRAGON_SOUL_INVENTORY,	// SLOT_TYPE_DRAGON_SOUL_INVENTORY
#ifdef ENABLE_SWITCHBOT
	SWITCHBOT,
#endif
};

BYTE SlotTypeToInvenType(BYTE bSlotType)
{
	if (bSlotType >= SLOT_TYPE_MAX)
		return RESERVED_WINDOW;
	else
		return c_aSlotTypeToInvenType[bSlotType];
}




//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec
