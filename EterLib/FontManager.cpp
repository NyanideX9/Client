#include "StdAfx.h"
#include "FontManager.h"

#ifdef ENABLE_FREETYPE_SWITCH

#include <algorithm>
#include <cctype>
#include <sys/stat.h>

#ifdef _WIN32
#include <windows.h>
#endif

namespace
{
std::string ToLower(const std::string& s)
{
	std::string result = s;
	std::transform(result.begin(), result.end(), result.begin(),
		[](unsigned char c) { return static_cast<char>(std::tolower(c)); });
	return result;
}

bool FileExists(const std::string& path)
{
	struct stat st;
	return stat(path.c_str(), &st) == 0;
}

std::string BuildBoldFaceName(const char* faceName)
{
	if (!faceName || !faceName[0])
		return "";

	std::string boldFaceName(faceName);
	const std::string lowerName = ToLower(boldFaceName);
	if (lowerName.size() >= 5 && lowerName.compare(lowerName.size() - 5, 5, " bold") == 0)
		return boldFaceName;

	boldFaceName += " bold";
	return boldFaceName;
}
}

CFontManager::CFontManager()
	: m_ftLibrary(nullptr)
	, m_bInitialized(false)
{
}

CFontManager::~CFontManager()
{
	Destroy();
}

CFontManager& CFontManager::Instance()
{
	static CFontManager s_instance;
	return s_instance;
}

bool CFontManager::Initialize()
{
	if (m_bInitialized)
		return true;

	if (FT_Init_FreeType(&m_ftLibrary) != 0)
	{
		TraceError("CFontManager::Initialize - FT_Init_FreeType failed");
		return false;
	}

	m_bInitialized = true;

	m_fontPathMap["arial"] = "arial.ttf";
	m_fontPathMap["arial bold"] = "arialbd.ttf";
	m_fontPathMap["courier new"] = "cour.ttf";
	m_fontPathMap["gulim"] = "gulim.ttc";
	m_fontPathMap["gulimche"] = "gulim.ttc";
	m_fontPathMap["segoe ui"] = "segoeui.ttf";
	m_fontPathMap["tahoma"] = "tahoma.ttf";
	m_fontPathMap["tahoma bold"] = "tahomabd.ttf";
	m_fontPathMap["times new roman"] = "times.ttf";
	m_fontPathMap["verdana"] = "verdana.ttf";
	m_fontPathMap["verdana bold"] = "verdanab.ttf";
	m_fontPathMap["굴림"] = "gulim.ttc";
	m_fontPathMap["굴림체"] = "gulim.ttc";

	return true;
}

void CFontManager::Destroy()
{
	m_resolvedPathCache.clear();
	m_fontPathMap.clear();

	if (m_ftLibrary)
	{
		FT_Done_FreeType(m_ftLibrary);
		m_ftLibrary = nullptr;
	}

	m_bInitialized = false;
}

std::string CFontManager::ResolveFontPath(const char* faceName, bool bSilent)
{
	if (!faceName || !faceName[0])
		return "";

	const std::string lowerName = ToLower(faceName);

	std::string fileName = lowerName + ".ttf";
	const auto it = m_fontPathMap.find(lowerName);
	if (it != m_fontPathMap.end())
		fileName = it->second;

	std::string localPath = "fonts/" + fileName;
	if (FileExists(localPath))
		return localPath;

#ifdef _WIN32
	static std::string s_fontsDir;
	if (s_fontsDir.empty())
	{
		char winDir[MAX_PATH];
		if (GetWindowsDirectoryA(winDir, MAX_PATH))
			s_fontsDir = std::string(winDir) + "\\Fonts\\";
	}

	if (!s_fontsDir.empty())
	{
		const std::string systemPath = s_fontsDir + fileName;
		if (FileExists(systemPath))
			return systemPath;
	}

	if (fileName.size() > 4 && fileName.substr(fileName.size() - 4) == ".ttf")
	{
		const std::string ttcName = fileName.substr(0, fileName.size() - 4) + ".ttc";

		localPath = "fonts/" + ttcName;
		if (FileExists(localPath))
			return localPath;

		if (!s_fontsDir.empty())
		{
			const std::string systemPath = s_fontsDir + ttcName;
			if (FileExists(systemPath))
				return systemPath;
		}
	}
#endif

	if (!bSilent)
		TraceError("CFontManager::ResolveFontPath - Could not find font: %s", faceName);
	return "";
}

FT_Face CFontManager::CreateFaceInternal(const char* faceName, bool bSilent)
{
	if (!m_bInitialized && !Initialize())
		return nullptr;

	if (!faceName || !faceName[0])
		return nullptr;

	const std::string lowerName = ToLower(faceName);

	std::string path;
	const auto cacheIt = m_resolvedPathCache.find(lowerName);
	if (cacheIt != m_resolvedPathCache.end())
		path = cacheIt->second;
	else
	{
		path = ResolveFontPath(faceName, bSilent);
		if (path.empty())
			return nullptr;

		m_resolvedPathCache[lowerName] = path;
	}

	FT_Face face = nullptr;
	const FT_Error err = FT_New_Face(m_ftLibrary, path.c_str(), 0, &face);
	if (err != 0 || !face)
	{
		if (!bSilent)
			TraceError("CFontManager::CreateFace - FT_New_Face failed for '%s' (error %d)", path.c_str(), err);
		return nullptr;
	}

	return face;
}

FT_Face CFontManager::CreateFace(const char* faceName, bool bBold, bool* pbNeedsSyntheticBold)
{
	if (pbNeedsSyntheticBold)
		*pbNeedsSyntheticBold = false;

	if (bBold)
	{
		const std::string boldFaceName = BuildBoldFaceName(faceName);
		if (!boldFaceName.empty())
		{
			FT_Face boldFace = CreateFaceInternal(boldFaceName.c_str(), true);
			if (boldFace)
				return boldFace;

			if (pbNeedsSyntheticBold)
				*pbNeedsSyntheticBold = true;
		}
	}

	return CreateFaceInternal(faceName);
}

#endif
