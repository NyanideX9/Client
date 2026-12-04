#include "StdAfx.h"
#include "PythonSystem.h"
#include "PythonApplication.h"
#include "PythonBackground.h"
#include "GameType.h"
#include "../eterLib/Util.h"
#ifdef ENABLE_UI_BACKGROUND_BLUR
#include "../EterPythonLib/PythonBackgroundBlur.h"
#endif

#define DEFAULT_VALUE_ALWAYS_SHOW_NAME		true

#ifdef ENABLE_TWEENY_LIBRARY
bool g_bWindowAnimationEnabled = true;
#endif

void CPythonSystem::SetInterfaceHandler(PyObject * poHandler)
{
//	if (m_poInterfaceHandler)
//		Py_DECREF(m_poInterfaceHandler);

	m_poInterfaceHandler = poHandler;

//	if (m_poInterfaceHandler)
//		Py_INCREF(m_poInterfaceHandler);
}

void CPythonSystem::DestroyInterfaceHandler()
{
	m_poInterfaceHandler = NULL;
}

void CPythonSystem::SaveWindowStatus(int iIndex, int iVisible, int iMinimized, int ix, int iy, int iHeight)
{
	m_WindowStatus[iIndex].isVisible	= iVisible;
	m_WindowStatus[iIndex].isMinimized	= iMinimized;
	m_WindowStatus[iIndex].ixPosition	= ix;
	m_WindowStatus[iIndex].iyPosition	= iy;
	m_WindowStatus[iIndex].iHeight		= iHeight;
}

void CPythonSystem::GetDisplaySettings()
{
	memset(m_ResolutionList, 0, sizeof(TResolution) * RESOLUTION_MAX_NUM);
	m_ResolutionCount = 0;

#ifdef DIRECTX9
#ifdef DIRECTX9EX
    LPDIRECT3D9EX lpD3D = CPythonGraphic::Instance().GetD3D();
    D3DADAPTER_IDENTIFIER9 d3dAdapterIdentifier;
#else
    LPDIRECT3D9 lpD3D = CPythonGraphic::Instance().GetD3D();
    D3DADAPTER_IDENTIFIER9 d3dAdapterIdentifier;
#endif //DIRECTX9EX
#else
    LPDIRECT3D8 lpD3D = CPythonGraphic::Instance().GetD3D();
    D3DADAPTER_IDENTIFIER8 d3dAdapterIdentifier;
#endif //DIRECTX9

	D3DDISPLAYMODE d3ddmDesktop;

#ifdef DIRECTX9
	lpD3D->GetAdapterIdentifier (D3DADAPTER_DEFAULT, D3DENUM_WHQL_LEVEL, &d3dAdapterIdentifier);
	lpD3D->GetAdapterDisplayMode (D3DADAPTER_DEFAULT, &d3ddmDesktop);
#else
    lpD3D->GetAdapterIdentifier(0, D3DENUM_NO_WHQL_LEVEL, &d3dAdapterIdentifier);
	lpD3D->GetAdapterDisplayMode(0, &d3ddmDesktop);
#endif //DIRECTX9

#ifdef DIRECTX9
    DWORD dwNumAdapterModes = lpD3D->GetAdapterModeCount(D3DADAPTER_DEFAULT, d3ddmDesktop.Format);
#else
    DWORD dwNumAdapterModes = lpD3D->GetAdapterModeCount(0);
#endif //DIRECTX9EX
	for (UINT iMode = 0; iMode < dwNumAdapterModes; iMode++)
	{
	#ifdef DIRECTX9
		D3DDISPLAYMODE DisplayMode;
	    lpD3D->EnumAdapterModes(D3DADAPTER_DEFAULT, d3ddmDesktop.Format, iMode, &DisplayMode);
	#else
		D3DDISPLAYMODE DisplayMode;
	    lpD3D->EnumAdapterModes(0, iMode, &DisplayMode);
	#endif //DIRECTX9
		DWORD bpp = 0;

		if (DisplayMode.Width < 800 || DisplayMode.Height < 600)
			continue;

		if (DisplayMode.Format == D3DFMT_R5G6B5)
			bpp = 16;
		else if (DisplayMode.Format == D3DFMT_X8R8G8B8)
			bpp = 32;
		else
			continue;

		int check_res = false;

		for (int i = 0; !check_res && i < m_ResolutionCount; ++i)
		{
			if (m_ResolutionList[i].bpp != bpp ||
				m_ResolutionList[i].width != DisplayMode.Width ||
				m_ResolutionList[i].height != DisplayMode.Height)
				continue;

			int check_fre = false;

			for (int j = 0; j < m_ResolutionList[i].frequency_count; ++j)
			{
				if (m_ResolutionList[i].frequency[j] == DisplayMode.RefreshRate)
				{
					check_fre = true;
					break;
				}
			}

			if (!check_fre)
				if (m_ResolutionList[i].frequency_count < FREQUENCY_MAX_NUM)
					m_ResolutionList[i].frequency[m_ResolutionList[i].frequency_count++] = DisplayMode.RefreshRate;

			check_res = true;
		}

		if (!check_res)
		{
			if (m_ResolutionCount < RESOLUTION_MAX_NUM)
			{
				m_ResolutionList[m_ResolutionCount].width			= DisplayMode.Width;
				m_ResolutionList[m_ResolutionCount].height			= DisplayMode.Height;
				m_ResolutionList[m_ResolutionCount].bpp				= bpp;
				m_ResolutionList[m_ResolutionCount].frequency[0]	= DisplayMode.RefreshRate;
				m_ResolutionList[m_ResolutionCount].frequency_count	= 1;

				++m_ResolutionCount;
			}
		}
	}
}

int	CPythonSystem::GetResolutionCount()
{
	return m_ResolutionCount;
}

int CPythonSystem::GetFrequencyCount(int index)
{
	if (index >= m_ResolutionCount)
		return 0;

    return m_ResolutionList[index].frequency_count;
}

bool CPythonSystem::GetResolution(int index, OUT DWORD *width, OUT DWORD *height, OUT DWORD *bpp)
{
	if (index >= m_ResolutionCount)
		return false;

	*width = m_ResolutionList[index].width;
	*height = m_ResolutionList[index].height;
	*bpp = m_ResolutionList[index].bpp;
	return true;
}

bool CPythonSystem::GetFrequency(int index, int freq_index, OUT DWORD *frequncy)
{
	if (index >= m_ResolutionCount)
		return false;

	if (freq_index >= m_ResolutionList[index].frequency_count)
		return false;

	*frequncy = m_ResolutionList[index].frequency[freq_index];
	return true;
}

int	CPythonSystem::GetResolutionIndex(DWORD width, DWORD height, DWORD bit)
{
	DWORD re_width, re_height, re_bit;
	int i = 0;

	while (GetResolution(i, &re_width, &re_height, &re_bit))
	{
		if (re_width == width)
			if (re_height == height)
				if (re_bit == bit)
					return i;
		i++;
	}

	return 0;
}

int	CPythonSystem::GetFrequencyIndex(int res_index, DWORD frequency)
{
	DWORD re_frequency;
	int i = 0;

	while (GetFrequency(res_index, i, &re_frequency))
	{
		if (re_frequency == frequency)
			return i;

		i++;
	}

	return 0;
}

DWORD CPythonSystem::GetWidth()
{
	return m_Config.width;
}

DWORD CPythonSystem::GetHeight()
{
	return m_Config.height;
}
DWORD CPythonSystem::GetBPP()
{
	return m_Config.bpp;
}
DWORD CPythonSystem::GetFrequency()
{
	return m_Config.frequency;
}

bool CPythonSystem::IsNoSoundCard()
{
	return m_Config.bNoSoundCard;
}

bool CPythonSystem::IsSoftwareCursor()
{
	return m_Config.is_software_cursor;
}

float CPythonSystem::GetMusicVolume()
{
	return m_Config.music_volume;
}

int CPythonSystem::GetSoundVolume()
{
	return m_Config.voice_volume;
}

void CPythonSystem::SetMusicVolume(float fVolume)
{
	m_Config.music_volume = fVolume;
}

void CPythonSystem::SetSoundVolumef(float fVolume)
{
	m_Config.voice_volume = int(5 * fVolume);
}

int CPythonSystem::GetDistance()
{
	return m_Config.iDistance;
}

#if defined(__BL_SHADOW_RENDER_QUALITY_OPTION__)
void CPythonSystem::UpdateLegacyShadowLevelFromSplit()
{
	switch (m_Config.iShadowTargetLevel)
	{
	case CPythonBackground::SHADOW_TARGET_NONE:
		m_Config.iShadowLevel = CPythonBackground::SHADOW_NONE;
		break;
	case CPythonBackground::SHADOW_TARGET_GROUND:
		m_Config.iShadowLevel = CPythonBackground::SHADOW_GROUND;
		break;
	case CPythonBackground::SHADOW_TARGET_GROUND_AND_SOLO:
		m_Config.iShadowLevel = CPythonBackground::SHADOW_GROUND_AND_SOLO;
		break;
	default:
		switch (m_Config.iShadowQualityLevel)
		{
		case CPythonBackground::SHADOW_QUALITY_AVERAGE:
			m_Config.iShadowLevel = CPythonBackground::SHADOW_ALL_HIGH;
			break;
		case CPythonBackground::SHADOW_QUALITY_GOOD:
			m_Config.iShadowLevel = CPythonBackground::SHADOW_ALL_MAX;
			break;
		default:
			m_Config.iShadowLevel = CPythonBackground::SHADOW_ALL;
			break;
		}
		break;
	}
}

void CPythonSystem::UpdateSplitShadowLevelsFromLegacy()
{
	m_Config.iShadowLevel = MINMAX(CPythonBackground::SHADOW_NONE, m_Config.iShadowLevel, CPythonBackground::SHADOW_ALL_MAX);

	switch (m_Config.iShadowLevel)
	{
	case CPythonBackground::SHADOW_NONE:
		m_Config.iShadowTargetLevel = CPythonBackground::SHADOW_TARGET_NONE;
		m_Config.iShadowQualityLevel = CPythonBackground::SHADOW_QUALITY_BAD;
		break;
	case CPythonBackground::SHADOW_GROUND:
		m_Config.iShadowTargetLevel = CPythonBackground::SHADOW_TARGET_GROUND;
		m_Config.iShadowQualityLevel = CPythonBackground::SHADOW_QUALITY_BAD;
		break;
	case CPythonBackground::SHADOW_GROUND_AND_SOLO:
		m_Config.iShadowTargetLevel = CPythonBackground::SHADOW_TARGET_GROUND_AND_SOLO;
		m_Config.iShadowQualityLevel = CPythonBackground::SHADOW_QUALITY_BAD;
		break;
	case CPythonBackground::SHADOW_ALL_HIGH:
		m_Config.iShadowTargetLevel = CPythonBackground::SHADOW_TARGET_ALL;
		m_Config.iShadowQualityLevel = CPythonBackground::SHADOW_QUALITY_AVERAGE;
		break;
	case CPythonBackground::SHADOW_ALL_MAX:
		m_Config.iShadowTargetLevel = CPythonBackground::SHADOW_TARGET_ALL;
		m_Config.iShadowQualityLevel = CPythonBackground::SHADOW_QUALITY_GOOD;
		break;
	default:
		m_Config.iShadowTargetLevel = CPythonBackground::SHADOW_TARGET_ALL;
		m_Config.iShadowQualityLevel = CPythonBackground::SHADOW_QUALITY_BAD;
		break;
	}
}
#endif

int CPythonSystem::GetShadowLevel()
{
	return m_Config.iShadowLevel;
}

void CPythonSystem::SetShadowLevel(unsigned int level)
{
#if defined(__BL_SHADOW_RENDER_QUALITY_OPTION__)
	m_Config.iShadowLevel = MIN(level, CPythonBackground::SHADOW_ALL_MAX);
	UpdateSplitShadowLevelsFromLegacy();
	CPythonBackground::instance().RefreshShadowTargetLevel();
	CPythonBackground::instance().RefreshShadowQualityLevel();
#else
	m_Config.iShadowLevel = MIN(level, 5);
	CPythonBackground::instance().RefreshShadowLevel();
#endif
}

#ifdef ENABLE_ANTIALIASING_8X
int CPythonSystem::GetAntialiasing()
{
	if (m_Config.iAntialiasing == 0)
		return 3;
	return 0;
}

void CPythonSystem::SetAntialiasing(int level)
{
	m_Config.iAntialiasing = MAX(0, MIN(level, 3));
}
#endif

#if defined(__BL_SHADOW_RENDER_QUALITY_OPTION__)
int CPythonSystem::GetShadowQualityLevel() const
{
	return m_Config.iShadowQualityLevel;
}

void CPythonSystem::SetShadowQualityLevel(int iLevel)
{
	m_Config.iShadowQualityLevel = MINMAX(CPythonBackground::SHADOW_QUALITY_BAD, iLevel, CPythonBackground::SHADOW_QUALITY_GOOD);
	UpdateLegacyShadowLevelFromSplit();
	CPythonBackground::instance().RefreshShadowQualityLevel();
}

int CPythonSystem::GetShadowTargetLevel() const
{
	return m_Config.iShadowTargetLevel;
}

void CPythonSystem::SetShadowTargetLevel(int iLevel)
{
	m_Config.iShadowTargetLevel = MINMAX(CPythonBackground::SHADOW_TARGET_NONE, iLevel, CPythonBackground::SHADOW_TARGET_ALL);
	UpdateLegacyShadowLevelFromSplit();
	CPythonBackground::instance().RefreshShadowTargetLevel();
}
#endif

int CPythonSystem::IsSaveID()
{
	return m_Config.isSaveID;
}

const char * CPythonSystem::GetSaveID()
{
	return m_Config.SaveID;
}

bool CPythonSystem::isViewCulling()
{
	return m_Config.is_object_culling;
}

void CPythonSystem::SetSaveID(int iValue, const char * c_szSaveID)
{
	if (iValue != 1)
		return;

	m_Config.isSaveID = iValue;
	strncpy(m_Config.SaveID, c_szSaveID, sizeof(m_Config.SaveID) - 1);
}

CPythonSystem::TConfig * CPythonSystem::GetConfig()
{
	return &m_Config;
}

void CPythonSystem::SetConfig(TConfig * pNewConfig)
{
	m_Config = *pNewConfig;
}

void CPythonSystem::SetDefaultConfig()
{
	memset(&m_Config, 0, sizeof(m_Config));

	m_Config.width				= 1024;
	m_Config.height				= 768;
	m_Config.bpp				= 32;

#if defined( LOCALE_SERVICE_WE_JAPAN )
	m_Config.bWindowed			= true;
#else
	m_Config.bWindowed			= false;
#endif
	m_Config.bBorderlessWindow	= false;

	m_Config.is_software_cursor	= false;
	m_Config.is_object_culling	= true;
	m_Config.iDistance			= 3;

	m_Config.gamma				= 3;
	m_Config.music_volume		= 1.0f;
	m_Config.voice_volume		= 5;

	m_Config.bDecompressDDS		= 0;
	m_Config.bSoftwareTiling	= 0;
	m_Config.iShadowLevel		= 3;
#ifdef ENABLE_ANTIALIASING_8X
	m_Config.iAntialiasing		= 0;
#endif
#if defined(__BL_SHADOW_RENDER_QUALITY_OPTION__)
	UpdateSplitShadowLevelsFromLegacy();
#endif
#if defined(ENABLE_FOV_OPTION)
	m_Config.fFOV = c_fDefaultCameraPerspective;
#endif
#ifdef ENABLE_STONE_SCALE
	m_Config.fStoneScale = 0.0f;
#endif
#ifdef ENABLE_FIRST_PERSON_CAMERA
	m_Config.bFirstPersonCamera = false;
#endif
	m_Config.bViewChat			= true;
	m_Config.bAlwaysShowName	= DEFAULT_VALUE_ALWAYS_SHOW_NAME;
	m_Config.bShowDamage		= true;
	m_Config.bShowSalesText		= true;


#if defined(__BL_FOG_FIX__)
	m_Config.bIsFogModeEnabled	= true;
#endif


#if defined(ENABLE_OFFLINE_SHOP_SYSTEM) && defined(ENABLE_OFFLINE_SHOP_PROGRESSIVE_LOADING)
	m_Config.bOfflineShopProgressiveLoading = true;
#endif
#ifdef ENABLE_SKYBOX_CHANGE
	m_Config.iSkyBoxPreset		= SKYBOX_PRESET_DEFAULT;
#endif
#ifdef ENABLE_TEXTURE_CHANGER
	m_Config.iTextureChangerPreset = 1;
	m_Config.iTerrainTextureStyle = 0;
#endif
#ifdef ENABLE_MOB_DEATH_DISSOLVE
	m_Config.bMobDeathDissolve = true;
#endif
#ifdef KULKI_EXPA_OFF_ON
	m_Config.bExpBallEffect = true;
#endif
#ifdef ENABLE_EQ_SEARCH
	m_Config.bInventorySearch = true;
#endif
#ifdef ENABLE_TWEENY_LIBRARY
	m_Config.bWindowAnimation	= true;
	g_bWindowAnimationEnabled	= m_Config.bWindowAnimation;
#endif
#ifdef ENABLE_TEXT_SHADOW
	m_Config.bTextShadowMode	= true;
#endif
#ifdef ENABLE_UI_BACKGROUND_BLUR
	m_Config.bBackgroundBlur	= true;
#endif
#ifdef ENABLE_FREETYPE_SWITCH
	m_Config.bUseFreeType		= true;
#endif
#if defined(WJ_SHOW_MOB_INFO) && defined(ENABLE_SHOW_MOBAIFLAG)
	m_Config.bShowMobAIFlag		= true;
#endif
#if defined(WJ_SHOW_MOB_INFO) && defined(ENABLE_SHOW_MOBLEVEL)
	m_Config.bShowMobLevel		= true;
#endif
#ifdef ENABLE_HIDDEN_SHOW_LEVEL
	m_Config.bShowCharacterLevel	= true;
#endif
#if defined(__BL_ENVIRONMENT_EFFECT_OPTION__)
	m_Config.bNightMode			= true;
	m_Config.bSnowMode			= true;
	m_Config.bSnowTextureMode	= true;
#endif
}

bool CPythonSystem::IsWindowed()
{
	return m_Config.bWindowed;
}

bool CPythonSystem::GetBorderlessWindow() const
{
	return m_Config.bBorderlessWindow;
}

void CPythonSystem::SetBorderlessWindow(bool bEnable)
{
	m_Config.bBorderlessWindow = bEnable;
	m_Config.bWindowed = true;
}

bool CPythonSystem::IsViewChat()
{
	return m_Config.bViewChat;
}

void CPythonSystem::SetViewChatFlag(int iFlag)
{
	m_Config.bViewChat = iFlag == 1 ? true : false;
}

bool CPythonSystem::IsAlwaysShowName()
{
	return m_Config.bAlwaysShowName;
}

void CPythonSystem::SetAlwaysShowNameFlag(int iFlag)
{
	m_Config.bAlwaysShowName = iFlag == 1 ? true : false;
}

bool CPythonSystem::IsShowDamage()
{
	return m_Config.bShowDamage;
}

void CPythonSystem::SetShowDamageFlag(int iFlag)
{
	m_Config.bShowDamage = iFlag == 1 ? true : false;
}

bool CPythonSystem::IsShowSalesText()
{
	return m_Config.bShowSalesText;
}

void CPythonSystem::SetShowSalesTextFlag(int iFlag)
{
	m_Config.bShowSalesText = iFlag == 1 ? true : false;
}

#if defined(ENABLE_OFFLINE_SHOP_SYSTEM) && defined(ENABLE_OFFLINE_SHOP_PROGRESSIVE_LOADING)
bool CPythonSystem::GetOfflineShopProgressiveLoading() const
{
	return m_Config.bOfflineShopProgressiveLoading;
}

void CPythonSystem::SetOfflineShopProgressiveLoading(bool bEnable)
{
	m_Config.bOfflineShopProgressiveLoading = bEnable;
}
#endif

#ifdef ENABLE_SKYBOX_CHANGE
int CPythonSystem::GetSkyBoxPreset() const
{
	return m_Config.iSkyBoxPreset;
}

void CPythonSystem::SetSkyBoxPreset(unsigned int preset)
{
	m_Config.iSkyBoxPreset = MIN(preset, SKYBOX_PRESET_MAX_NUM - 1);
}
#endif

#ifdef ENABLE_TWEENY_LIBRARY
bool CPythonSystem::GetWindowAnimation() const
{
	return m_Config.bWindowAnimation;
}

void CPythonSystem::SetWindowAnimation(bool bFlag)
{
	m_Config.bWindowAnimation = bFlag;
	g_bWindowAnimationEnabled = bFlag;
}
#endif

#ifdef ENABLE_TEXTURE_CHANGER
int CPythonSystem::GetTextureChangerPreset() const
{
	return m_Config.iTextureChangerPreset;
}

void CPythonSystem::SetTextureChangerPreset(int iPreset)
{
	if (iPreset < 1)
		iPreset = 1;
	else if (iPreset > 4)
		iPreset = 4;

	m_Config.iTextureChangerPreset = iPreset;
}

int CPythonSystem::GetTerrainTextureStyle() const
{
	return m_Config.iTerrainTextureStyle;
}

void CPythonSystem::SetTerrainTextureStyle(int iStyle)
{
	m_Config.iTerrainTextureStyle = iStyle == 1 ? 1 : 0;
}
#endif

#ifdef ENABLE_MOB_DEATH_DISSOLVE
bool CPythonSystem::GetMobDeathDissolve() const
{
	return m_Config.bMobDeathDissolve;
}

void CPythonSystem::SetMobDeathDissolve(bool bEnable)
{
	m_Config.bMobDeathDissolve = bEnable;
}
#endif

#ifdef KULKI_EXPA_OFF_ON
bool CPythonSystem::GetExpBallEffect() const
{
	return m_Config.bExpBallEffect;
}

void CPythonSystem::SetExpBallEffect(bool bEnable)
{
	m_Config.bExpBallEffect = bEnable;
}
#endif

#ifdef ENABLE_EQ_SEARCH
bool CPythonSystem::GetInventorySearch() const
{
	return m_Config.bInventorySearch;
}

void CPythonSystem::SetInventorySearch(bool bEnable)
{
	m_Config.bInventorySearch = bEnable;
}
#endif

#ifdef ENABLE_TEXT_SHADOW
bool CPythonSystem::GetTextShadowMode() const
{
	return m_Config.bTextShadowMode;
}

void CPythonSystem::SetTextShadowMode(int iFlag)
{
	m_Config.bTextShadowMode = iFlag == 1 ? true : false;
}
#endif

#if defined(WJ_SHOW_MOB_INFO) && defined(ENABLE_SHOW_MOBAIFLAG)
bool CPythonSystem::IsShowMobAIFlag()
{
	return m_Config.bShowMobAIFlag;
}

void CPythonSystem::SetShowMobAIFlagFlag(int iFlag)
{
	m_Config.bShowMobAIFlag = iFlag == 1 ? true : false;
}
#endif
#if defined(WJ_SHOW_MOB_INFO) && defined(ENABLE_SHOW_MOBLEVEL)
bool CPythonSystem::IsShowMobLevel()
{
	return m_Config.bShowMobLevel;
}

void CPythonSystem::SetShowMobLevelFlag(int iFlag)
{
	m_Config.bShowMobLevel = iFlag == 1 ? true : false;
}
#endif

#ifdef ENABLE_HIDDEN_SHOW_LEVEL
bool CPythonSystem::IsShowCharacterLevel()
{
	return m_Config.bShowCharacterLevel;
}

void CPythonSystem::SetShowCharacterLevelFlag(int iFlag)
{
	m_Config.bShowCharacterLevel = iFlag == 1 ? true : false;
}
#endif


#if defined(__BL_FOG_FIX__)
void CPythonSystem::SetFogMode(bool bEnable)
{
	m_Config.bIsFogModeEnabled = bEnable;
}

bool CPythonSystem::GetFogMode() const
{
	return m_Config.bIsFogModeEnabled;
}
#endif

bool CPythonSystem::IsAutoTiling()
{
	if (m_Config.bSoftwareTiling == 0)
		return true;

	return false;
}

void CPythonSystem::SetSoftwareTiling(bool isEnable)
{
	if (isEnable)
		m_Config.bSoftwareTiling=1;
	else
		m_Config.bSoftwareTiling=2;
}

bool CPythonSystem::IsSoftwareTiling()
{
	if (m_Config.bSoftwareTiling==1)
		return true;

	return false;
}

#if defined(ENABLE_FOV_OPTION)
float CPythonSystem::GetFOV()
{
	return m_Config.fFOV;
}

void CPythonSystem::SetFOV(float fFlag)
{
	m_Config.fFOV = fMINMAX(c_fMinCameraPerspective, fFlag, c_fMaxCameraPerspective);
}
#endif

#ifdef ENABLE_STONE_SCALE
float CPythonSystem::GetStoneScale()
{
	return m_Config.fStoneScale;
}

void CPythonSystem::SetStoneScale(float fValue)
{
	m_Config.fStoneScale = fMINMAX(0.0f, fValue, 1.0f);
}
#endif

#ifdef ENABLE_FIRST_PERSON_CAMERA
bool CPythonSystem::GetFirstPersonCamera() const
{
	return m_Config.bFirstPersonCamera;
}

void CPythonSystem::SetFirstPersonCamera(bool bEnable)
{
	m_Config.bFirstPersonCamera = bEnable;
}
#endif

bool CPythonSystem::IsUseDefaultIME()
{
	return m_Config.bUseDefaultIME;
}

bool CPythonSystem::LoadConfig()
{
	FILE * fp = NULL;

	if (NULL == (fp = fopen("metin2.cfg", "rt")))
		return false;

	char buf[256];
	char command[256];
	char value[256];
#if defined(__BL_SHADOW_RENDER_QUALITY_OPTION__)
	bool hasLegacyShadowLevel = false;
	bool hasShadowQualityLevel = false;
	bool hasShadowTargetLevel = false;
#endif

	while (fgets(buf, 256, fp))
	{
		if (sscanf(buf, " %s %s\n", command, value) == EOF)
			break;

		if (!stricmp(command, "WIDTH"))
			m_Config.width = atoi(value);
		else if (!stricmp(command, "HEIGHT"))
			m_Config.height = atoi(value);
		else if (!stricmp(command, "BPP"))
			m_Config.bpp = atoi(value);
		else if (!stricmp(command, "FREQUENCY"))
			m_Config.frequency = atoi(value);
		else if (!stricmp(command, "SOFTWARE_CURSOR"))
			m_Config.is_software_cursor = atoi(value) ? true : false;
		else if (!stricmp(command, "OBJECT_CULLING"))
			m_Config.is_object_culling = atoi(value) ? true : false;
		else if (!stricmp(command, "VISIBILITY"))
			m_Config.iDistance = atoi(value);
		else if (!stricmp(command, "MUSIC_VOLUME")) {
			if(strchr(value, '.') == 0) { // Old compatiability
				m_Config.music_volume = pow(10.0f, (-1.0f + (((float) atoi(value)) / 5.0f)));
				if(atoi(value) == 0)
					m_Config.music_volume = 0.0f;
			} else
				m_Config.music_volume = atof(value);
		} else if (!stricmp(command, "VOICE_VOLUME"))
			m_Config.voice_volume = (char) atoi(value);
		else if (!stricmp(command, "GAMMA"))
			m_Config.gamma = atoi(value);
		else if (!stricmp(command, "IS_SAVE_ID"))
			m_Config.isSaveID = atoi(value);
		else if (!stricmp(command, "SAVE_ID"))
			strncpy(m_Config.SaveID, value, 20);
		else if (!stricmp(command, "WINDOWED"))
		{
			m_Config.bWindowed = atoi(value) == 1 ? true : false;
		}
		else if (!stricmp(command, "BORDERLESS_WINDOW"))
			m_Config.bBorderlessWindow = atoi(value) == 1 ? true : false;
		else if (!stricmp(command, "USE_DEFAULT_IME"))
			m_Config.bUseDefaultIME = atoi(value) == 1 ? true : false;
		else if (!stricmp(command, "SOFTWARE_TILING"))
			m_Config.bSoftwareTiling = atoi(value);
#if defined(ENABLE_FOV_OPTION)
		else if (!stricmp(command, "FOV"))
		{
			SetFOV(atof(value));
		}
#endif
#ifdef ENABLE_STONE_SCALE
		else if (!stricmp(command, "STONE_SCALE"))
		{
			SetStoneScale(atof(value));
		}
#endif
#ifdef ENABLE_FIRST_PERSON_CAMERA
		else if (!stricmp(command, "FIRST_PERSON_CAMERA"))
		{
			SetFirstPersonCamera(atoi(value) == 1);
		}
#endif
		else if (!stricmp(command, "SHADOW_LEVEL"))
		{
			m_Config.iShadowLevel = atoi(value);
#if defined(__BL_SHADOW_RENDER_QUALITY_OPTION__)
			hasLegacyShadowLevel = true;
#endif
		}
#if defined(__BL_SHADOW_RENDER_QUALITY_OPTION__)
		else if (!stricmp(command, "SHADOW_QUALITY_LEVEL"))
		{
			m_Config.iShadowQualityLevel = atoi(value);
			hasShadowQualityLevel = true;
		}
		else if (!stricmp(command, "SHADOW_TARGET_LEVEL"))
		{
			m_Config.iShadowTargetLevel = atoi(value);
			hasShadowTargetLevel = true;
		}
#endif
		else if (!stricmp(command, "DECOMPRESSED_TEXTURE"))
			m_Config.bDecompressDDS = atoi(value) == 1 ? true : false;
#ifdef ENABLE_ANTIALIASING_8X
		else if (!stricmp(command, "NO_ANTIALIASING"))
			m_Config.iAntialiasing = atoi(value);
#endif
		else if (!stricmp(command, "NO_SOUND_CARD"))
			m_Config.bNoSoundCard = atoi(value) == 1 ? true : false;
#if defined(__BL_GPU__)
		else if (!stricmp(command, "GPU_DESCRIPTION"))
		{
			const std::string sBuf = buf;
			m_Config.sGPU = sBuf.substr(strlen(command) + 1);
			if (!m_Config.sGPU.empty() && m_Config.sGPU.back() == '\n')
				m_Config.sGPU.pop_back();
		}
#endif

		else if (!stricmp(command, "VIEW_CHAT"))
			m_Config.bViewChat = atoi(value) == 1 ? true : false;
		else if (!stricmp(command, "ALWAYS_VIEW_NAME"))
			m_Config.bAlwaysShowName = atoi(value) == 1 ? true : false;
		else if (!stricmp(command, "SHOW_DAMAGE"))
			m_Config.bShowDamage = atoi(value) == 1 ? true : false;
		else if (!stricmp(command, "SHOW_SALESTEXT"))
			m_Config.bShowSalesText = atoi(value) == 1 ? true : false;

#if defined(__BL_FOG_FIX__)
		else if (!stricmp(command, "FOG_MODE_ON"))
			m_Config.bIsFogModeEnabled = atoi(value) == 1 ? true : false;
#endif

#if defined(ENABLE_OFFLINE_SHOP_SYSTEM) && defined(ENABLE_OFFLINE_SHOP_PROGRESSIVE_LOADING)
		else if (!stricmp(command, "OFFLINE_SHOP_PROGRESSIVE_LOADING"))
			m_Config.bOfflineShopProgressiveLoading = atoi(value) == 1 ? true : false;
#endif
#ifdef ENABLE_SKYBOX_CHANGE
		else if (!stricmp(command, "SKYBOX_PRESET"))
			SetSkyBoxPreset(MAX(0, atoi(value)));
#endif
#ifdef ENABLE_TEXTURE_CHANGER
		else if (!stricmp(command, "TEXTURE_CHANGER_PRESET"))
			SetTextureChangerPreset(atoi(value));
		else if (!stricmp(command, "TERRAIN_TEXTURE_STYLE"))
			SetTerrainTextureStyle(atoi(value));
#endif
#ifdef ENABLE_MOB_DEATH_DISSOLVE
		else if (!stricmp(command, "MOB_DEATH_DISSOLVE"))
			SetMobDeathDissolve(atoi(value) == 1);
#endif
#ifdef KULKI_EXPA_OFF_ON
		else if (!stricmp(command, "KULKI_EXPA_OFF_ON"))
			SetExpBallEffect(atoi(value) == 1);
#endif
#ifdef ENABLE_EQ_SEARCH
		else if (!stricmp(command, "INVENTORY_SEARCH"))
			SetInventorySearch(atoi(value) == 1);
#endif
#ifdef ENABLE_TWEENY_LIBRARY
		else if (!stricmp(command, "WINDOW_ANIMATION"))
			m_Config.bWindowAnimation = atoi(value) == 1 ? true : false;
#endif
#ifdef ENABLE_TEXT_SHADOW
		else if (!stricmp(command, "TEXT_SHADOW_MODE"))
			m_Config.bTextShadowMode = atoi(value) == 1 ? true : false;
#endif
#ifdef ENABLE_UI_BACKGROUND_BLUR
		else if (!stricmp(command, "BACKGROUND_BLUR"))
			m_Config.bBackgroundBlur = atoi(value) == 1 ? true : false;
#endif
#ifdef ENABLE_FREETYPE_SWITCH
		else if (!stricmp(command, "FREETYPE_SWITCH"))
			m_Config.bUseFreeType = atoi(value) == 1 ? true : false;
		else if (!stricmp(command, "FREETYPE2"))
			m_Config.bUseFreeType = atoi(value) == 1 ? true : false;
#endif
#if defined(WJ_SHOW_MOB_INFO) && defined(ENABLE_SHOW_MOBAIFLAG)
		else if (!stricmp(command, "SHOW_MOBAIFLAG"))
			m_Config.bShowMobAIFlag = atoi(value) == 1 ? true : false;
#endif
#if defined(WJ_SHOW_MOB_INFO) && defined(ENABLE_SHOW_MOBLEVEL)
		else if (!stricmp(command, "SHOW_MOBLEVEL"))
			m_Config.bShowMobLevel = atoi(value) == 1 ? true : false;
#endif
#ifdef ENABLE_HIDDEN_SHOW_LEVEL
		else if (!stricmp(command, "SHOW_CHARACTER_LEVEL"))
			m_Config.bShowCharacterLevel = atoi(value) == 1 ? true : false;
#endif
#if defined(__BL_ENVIRONMENT_EFFECT_OPTION__)
		else if (!stricmp(command, "NIGHT_MODE_ON"))
			m_Config.bNightMode = atoi(value) == 1 ? true : false;
		else if (!stricmp(command, "SNOW_MODE_ON"))
			m_Config.bSnowMode = atoi(value) == 1 ? true : false;
		else if (!stricmp(command, "SNOW_TEXTURE_MODE"))
			m_Config.bSnowTextureMode = atoi(value) == 1 ? true : false;
#endif
	}

#if defined(__BL_SHADOW_RENDER_QUALITY_OPTION__)
	if (hasShadowQualityLevel || hasShadowTargetLevel)
		UpdateLegacyShadowLevelFromSplit();
	else if (hasLegacyShadowLevel)
		UpdateSplitShadowLevelsFromLegacy();
	else
		UpdateSplitShadowLevelsFromLegacy();
#endif

	if (m_Config.bWindowed)
	{
		unsigned screen_width = GetSystemMetrics(SM_CXFULLSCREEN);
		unsigned screen_height = GetSystemMetrics(SM_CYFULLSCREEN);

		if (m_Config.width >= screen_width)
		{
			m_Config.width = screen_width;
		}
		if (m_Config.height >= screen_height)
		{
			m_Config.height = screen_height;
		}
	}

	m_OldConfig = m_Config;

#ifdef ENABLE_TWEENY_LIBRARY
	g_bWindowAnimationEnabled = m_Config.bWindowAnimation;
#endif

	fclose(fp);

//	Tracef("LoadConfig: Resolution: %dx%d %dBPP %dHZ Software Cursor: %d, Music/Voice Volume: %d/%d Gamma: %d\n",
//		m_Config.width,
//		m_Config.height,
//		m_Config.bpp,
//		m_Config.frequency,
//		m_Config.is_software_cursor,
//		m_Config.music_volume,
//		m_Config.voice_volume,
//		m_Config.gamma);

	return true;
}

bool CPythonSystem::SaveConfig()
{
	FILE *fp;

	if (NULL == (fp = fopen("metin2.cfg", "wt")))
		return false;

	fprintf(fp, "WIDTH						%d\n"
				"HEIGHT						%d\n"
				"BPP						%d\n"
				"FREQUENCY					%d\n"
				"SOFTWARE_CURSOR			%d\n"
				"OBJECT_CULLING				%d\n"
				"VISIBILITY					%d\n"
				"MUSIC_VOLUME				%.3f\n"
				"VOICE_VOLUME				%d\n"
				"GAMMA						%d\n"
				"IS_SAVE_ID					%d\n"
				"SAVE_ID					%s\n"
				"DECOMPRESSED_TEXTURE		%d\n",
				m_Config.width,
				m_Config.height,
				m_Config.bpp,
				m_Config.frequency,
				m_Config.is_software_cursor,
				m_Config.is_object_culling,
				m_Config.iDistance,
				m_Config.music_volume,
				m_Config.voice_volume,
				m_Config.gamma,
				m_Config.isSaveID,
				m_Config.SaveID,
				m_Config.bDecompressDDS);

	if (m_Config.bWindowed == 1)
		fprintf(fp, "WINDOWED				%d\n", m_Config.bWindowed);

#if defined(__BL_FOG_FIX__)
	fprintf(fp, "FOG_MODE_ON\t\t\t%d\n", m_Config.bIsFogModeEnabled);
#endif

	fprintf(fp, "BORDERLESS_WINDOW		%d\n", m_Config.bBorderlessWindow ? 1 : 0);
	if (m_Config.bViewChat == 0)
		fprintf(fp, "VIEW_CHAT				%d\n", m_Config.bViewChat);
	if (m_Config.bAlwaysShowName != DEFAULT_VALUE_ALWAYS_SHOW_NAME)
		fprintf(fp, "ALWAYS_VIEW_NAME		%d\n", m_Config.bAlwaysShowName);
	if (m_Config.bShowDamage == 0)
		fprintf(fp, "SHOW_DAMAGE		%d\n", m_Config.bShowDamage);
	if (m_Config.bShowSalesText == 0)
		fprintf(fp, "SHOW_SALESTEXT		%d\n", m_Config.bShowSalesText);
#if defined(ENABLE_OFFLINE_SHOP_SYSTEM) && defined(ENABLE_OFFLINE_SHOP_PROGRESSIVE_LOADING)
	fprintf(fp, "OFFLINE_SHOP_PROGRESSIVE_LOADING		%d\n", m_Config.bOfflineShopProgressiveLoading ? 1 : 0);
#endif
#ifdef ENABLE_SKYBOX_CHANGE
	fprintf(fp, "SKYBOX_PRESET		%d\n", m_Config.iSkyBoxPreset);
#endif
#ifdef ENABLE_TEXTURE_CHANGER
	fprintf(fp, "TEXTURE_CHANGER_PRESET\t\t%d\n", m_Config.iTextureChangerPreset);
	fprintf(fp, "TERRAIN_TEXTURE_STYLE\t\t%d\n", m_Config.iTerrainTextureStyle);
#endif
#ifdef ENABLE_MOB_DEATH_DISSOLVE
	fprintf(fp, "MOB_DEATH_DISSOLVE\t\t%d\n", m_Config.bMobDeathDissolve ? 1 : 0);
#endif
#ifdef KULKI_EXPA_OFF_ON
	fprintf(fp, "KULKI_EXPA_OFF_ON\t\t%d\n", m_Config.bExpBallEffect ? 1 : 0);
#endif
#ifdef ENABLE_EQ_SEARCH
	fprintf(fp, "INVENTORY_SEARCH\t\t%d\n", m_Config.bInventorySearch ? 1 : 0);
#endif
#ifdef ENABLE_TWEENY_LIBRARY
	fprintf(fp, "WINDOW_ANIMATION		%d\n", m_Config.bWindowAnimation ? 1 : 0);
#endif
#ifdef ENABLE_TEXT_SHADOW
	fprintf(fp, "TEXT_SHADOW_MODE		%d\n", m_Config.bTextShadowMode ? 1 : 0);
#endif
#ifdef ENABLE_UI_BACKGROUND_BLUR
	fprintf(fp, "BACKGROUND_BLUR		%d\n", m_Config.bBackgroundBlur ? 1 : 0);
#endif
#ifdef ENABLE_FREETYPE_SWITCH
	fprintf(fp, "FREETYPE_SWITCH		%d\n", m_Config.bUseFreeType ? 1 : 0);
#endif
#if defined(WJ_SHOW_MOB_INFO) && defined(ENABLE_SHOW_MOBAIFLAG)
	if (m_Config.bShowMobAIFlag == 0)
		fprintf(fp, "SHOW_MOBAIFLAG		%d\n", m_Config.bShowMobAIFlag);
#endif
#if defined(WJ_SHOW_MOB_INFO) && defined(ENABLE_SHOW_MOBLEVEL)
	if (m_Config.bShowMobLevel == 0)
		fprintf(fp, "SHOW_MOBLEVEL		%d\n", m_Config.bShowMobLevel);
#endif
#ifdef ENABLE_HIDDEN_SHOW_LEVEL
	if (m_Config.bShowCharacterLevel == 0)
		fprintf(fp, "SHOW_CHARACTER_LEVEL		%d\n", m_Config.bShowCharacterLevel);
#endif

	fprintf(fp, "USE_DEFAULT_IME		%d\n", m_Config.bUseDefaultIME);
	fprintf(fp, "SOFTWARE_TILING		%d\n", m_Config.bSoftwareTiling);
#if defined(__BL_GPU__)
	fprintf(fp, "GPU_DESCRIPTION %s\n", m_Config.sGPU.c_str());
#endif

	fprintf(fp, "SHADOW_LEVEL			%d\n", m_Config.iShadowLevel);
#ifdef ENABLE_ANTIALIASING_8X
	fprintf(fp, "NO_ANTIALIASING		%d\n", m_Config.iAntialiasing);
#endif
#if defined(__BL_SHADOW_RENDER_QUALITY_OPTION__)
	fprintf(fp, "SHADOW_QUALITY_LEVEL		%d\n", m_Config.iShadowQualityLevel);
	fprintf(fp, "SHADOW_TARGET_LEVEL		%d\n", m_Config.iShadowTargetLevel);
#endif
#if defined(ENABLE_FOV_OPTION)
	fprintf(fp, "FOV						%.2f\n", m_Config.fFOV);
#endif
#ifdef ENABLE_STONE_SCALE
	fprintf(fp, "STONE_SCALE				%.2f\n", m_Config.fStoneScale);
#endif
#ifdef ENABLE_FIRST_PERSON_CAMERA
	fprintf(fp, "FIRST_PERSON_CAMERA		%d\n", m_Config.bFirstPersonCamera ? 1 : 0);
#endif

#if defined(__BL_ENVIRONMENT_EFFECT_OPTION__)
	fprintf(fp, "NIGHT_MODE_ON\t\t\t%d\n", m_Config.bNightMode);
	fprintf(fp, "SNOW_MODE_ON\t\t\t%d\n", m_Config.bSnowMode);
	fprintf(fp, "SNOW_TEXTURE_MODE\t\t%d\n", m_Config.bSnowTextureMode);
#endif

	fprintf(fp, "\n");

	fclose(fp);
	return true;
}

bool CPythonSystem::LoadInterfaceStatus()
{
	FILE * File;
	File = fopen("interface.cfg", "rb");

	if (!File)
		return false;

	fread(m_WindowStatus, 1, sizeof(TWindowStatus) * WINDOW_MAX_NUM, File);
	fclose(File);
	return true;
}

void CPythonSystem::SaveInterfaceStatus()
{
	if (!m_poInterfaceHandler)
		return;

	PyCallClassMemberFunc(m_poInterfaceHandler, "OnSaveInterfaceStatus", Py_BuildValue("()"));

	FILE * File;

	File = fopen("interface.cfg", "wb");

	if (!File)
	{
		TraceError("Cannot open interface.cfg");
		return;
	}

	fwrite(m_WindowStatus, 1, sizeof(TWindowStatus) * WINDOW_MAX_NUM, File);
	fclose(File);
}

bool CPythonSystem::isInterfaceConfig()
{
	return m_isInterfaceConfig;
}

const CPythonSystem::TWindowStatus & CPythonSystem::GetWindowStatusReference(int iIndex)
{
	return m_WindowStatus[iIndex];
}

void CPythonSystem::ApplyConfig()
{
	if (m_OldConfig.gamma != m_Config.gamma)
	{
		float val = 1.0f;

		switch (m_Config.gamma)
		{
			case 0: val = 0.4f;	break;
			case 1: val = 0.7f; break;
			case 2: val = 1.0f; break;
			case 3: val = 1.2f; break;
			case 4: val = 1.4f; break;
		}

		CPythonGraphic::Instance().SetGamma(val);
	}

	if (m_OldConfig.is_software_cursor != m_Config.is_software_cursor)
	{
		if (m_Config.is_software_cursor)
			CPythonApplication::Instance().SetCursorMode(CPythonApplication::CURSOR_MODE_SOFTWARE);
		else
			CPythonApplication::Instance().SetCursorMode(CPythonApplication::CURSOR_MODE_HARDWARE);
	}

	m_OldConfig = m_Config;

	ChangeSystem();
}

void CPythonSystem::ChangeSystem()
{
	// Shadow
	/*
	if (m_Config.is_shadow)
		CScreen::SetShadowFlag(true);
	else
		CScreen::SetShadowFlag(false);
	*/
	CSoundManager& rkSndMgr = CSoundManager::Instance();
	/*
	float fMusicVolume;
	if (0 == m_Config.music_volume)
		fMusicVolume = 0.0f;
	else
		fMusicVolume= (float)pow(10.0f, (-1.0f + (float)m_Config.music_volume / 5.0f));
		*/
	rkSndMgr.SetMusicVolume(m_Config.music_volume);

	/*
	float fVoiceVolume;
	if (0 == m_Config.voice_volume)
		fVoiceVolume = 0.0f;
	else
		fVoiceVolume = (float)pow(10.0f, (-1.0f + (float)m_Config.voice_volume / 5.0f));
	*/
	rkSndMgr.SetSoundVolumeGrade(m_Config.voice_volume);

#if defined(__BL_FOG_FIX__)
	CPythonBackground::Instance().SetFogMode(m_Config.bIsFogModeEnabled);
#endif

#ifdef ENABLE_UI_BACKGROUND_BLUR
	CPythonBackgroundBlur::Instance().SetEnabled(m_Config.bBackgroundBlur);
#endif
#if defined(__BL_ENVIRONMENT_EFFECT_OPTION__)
	CPythonBackground& rkBG = CPythonBackground::Instance();

	rkBG.SetNightModeOption(m_Config.bNightMode);
	rkBG.SetSnowModeOption(m_Config.bSnowMode);
	rkBG.SetSnowTextureModeOption(m_Config.bSnowTextureMode);
#endif
}

void CPythonSystem::Clear()
{
	SetInterfaceHandler(NULL);
}

#ifdef ENABLE_FREETYPE_SWITCH
void CPythonSystem::SetUseFreeType(bool bFlag)
{
	if (m_Config.bUseFreeType == bFlag)
		return;

	m_Config.bUseFreeType = bFlag;
	SetRuntimeFreeTypeEnabled(bFlag);
	ReloadAllFontTextResources();
	SaveConfig();
}

bool CPythonSystem::GetUseFreeType() const
{
	return m_Config.bUseFreeType;
}
#endif

#ifdef ENABLE_UI_BACKGROUND_BLUR
bool CPythonSystem::GetBackgroundBlur() const
{
	return m_Config.bBackgroundBlur;
}

void CPythonSystem::SetBackgroundBlur(bool bEnable)
{
	m_Config.bBackgroundBlur = bEnable;
	CPythonBackgroundBlur::Instance().SetEnabled(bEnable);
}
#endif

CPythonSystem::CPythonSystem()
{
	memset(&m_Config, 0, sizeof(TConfig));

	m_poInterfaceHandler = NULL;

	SetDefaultConfig();

	LoadConfig();

#ifdef ENABLE_FREETYPE_SWITCH
	SetRuntimeFreeTypeEnabled(m_Config.bUseFreeType);
#endif

	ChangeSystem();

	if (LoadInterfaceStatus())
		m_isInterfaceConfig = true;
	else
		m_isInterfaceConfig = false;
}

CPythonSystem::~CPythonSystem()
{
	assert(m_poInterfaceHandler==NULL && "CPythonSystem MUST CLEAR!");
}
#if defined(__BL_ENVIRONMENT_EFFECT_OPTION__)
void CPythonSystem::SetNightModeOption(bool bEnable)
{
	m_Config.bNightMode = bEnable;
}

bool CPythonSystem::GetNightModeOption() const
{
	return m_Config.bNightMode;
}

void CPythonSystem::SetSnowModeOption(bool bEnable)
{
	m_Config.bSnowMode = bEnable;
}

bool CPythonSystem::GetSnowModeOption() const
{
	return m_Config.bSnowMode;
}

void CPythonSystem::SetSnowTextureModeOption(bool bEnable)
{
	m_Config.bSnowTextureMode = bEnable;
}

bool CPythonSystem::GetSnowTextureModeOption() const
{
	return m_Config.bSnowTextureMode;
}
#endif

#if defined(__BL_GPU__)
const std::string& CPythonSystem::GetGPU() const
{
	return m_Config.sGPU;
}
#endif
