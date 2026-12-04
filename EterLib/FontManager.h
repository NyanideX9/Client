#pragma once

#ifdef ENABLE_FREETYPE_SWITCH

#include <ft2build.h>
#include FT_FREETYPE_H

#include <string>
#include <unordered_map>

class CFontManager
{
public:
	static CFontManager& Instance();

	bool Initialize();
	void Destroy();

	FT_Face CreateFace(const char* faceName, bool bBold = false, bool* pbNeedsSyntheticBold = nullptr);

private:
	CFontManager();
	~CFontManager();
	CFontManager(const CFontManager&) = delete;
	CFontManager& operator=(const CFontManager&) = delete;

	FT_Face CreateFaceInternal(const char* faceName, bool bSilent = false);
	std::string ResolveFontPath(const char* faceName, bool bSilent = false);

private:
	FT_Library m_ftLibrary;
	bool m_bInitialized;
	std::unordered_map<std::string, std::string> m_fontPathMap;
	std::unordered_map<std::string, std::string> m_resolvedPathCache;
};

#endif
