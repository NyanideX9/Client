#pragma once

#include "Locale_inc.h"

class CPythonSystem : public CSingleton<CPythonSystem>
{
	public:
		enum EWindow
		{
			WINDOW_STATUS,
			WINDOW_INVENTORY,
			WINDOW_ABILITY,
			WINDOW_SOCIETY,
			WINDOW_JOURNAL,
			WINDOW_COMMAND,

			WINDOW_QUICK,
			WINDOW_GAUGE,
			WINDOW_MINIMAP,
			WINDOW_CHAT,

			WINDOW_MAX_NUM,
		};

		enum
		{
			FREQUENCY_MAX_NUM  = 30,
			RESOLUTION_MAX_NUM = 100
		};

#ifdef ENABLE_SKYBOX_CHANGE
		enum
		{
			SKYBOX_PRESET_DEFAULT = 0,
			SKYBOX_PRESET_MAX_NUM = 9
		};
#endif

#if defined(__BL_GPU__)
	public:
		const std::string&				GetGPU() const;
#endif

		typedef struct SResolution
		{
			DWORD	width;
			DWORD	height;
			DWORD	bpp;		// bits per pixel (high-color = 16bpp, true-color = 32bpp)

			DWORD	frequency[20];
			BYTE	frequency_count;
		} TResolution;

		typedef struct SWindowStatus
		{
			int		isVisible;
			int		isMinimized;

			int		ixPosition;
			int		iyPosition;
			int		iHeight;
		} TWindowStatus;

		typedef struct SConfig
		{
			DWORD			width;
			DWORD			height;
			DWORD			bpp;
			DWORD			frequency;

			bool			is_software_cursor;
			bool			is_object_culling;
			int				iDistance;
			int				iShadowLevel;
#if defined(__BL_GPU__)
			std::string		sGPU;
#endif

#if defined(ENABLE_FOV_OPTION)
			float			fFOV;
#endif

#ifdef ENABLE_STONE_SCALE
			float			fStoneScale;
#endif

#ifdef ENABLE_FIRST_PERSON_CAMERA
			bool			bFirstPersonCamera;
#endif

#ifdef ENABLE_ANTIALIASING_8X
			int				iAntialiasing;
#endif

#if defined(__BL_SHADOW_RENDER_QUALITY_OPTION__)
			int				iShadowQualityLevel;
			int				iShadowTargetLevel;
#endif

			FLOAT			music_volume;
			BYTE			voice_volume;

			int				gamma;

			int				isSaveID;
			char			SaveID[20];

			bool			bWindowed;
			bool			bBorderlessWindow;
			bool			bDecompressDDS;
			bool			bNoSoundCard;
			bool			bUseDefaultIME;
			BYTE			bSoftwareTiling;
			bool			bViewChat;
			bool			bAlwaysShowName;
			bool			bShowDamage;
			bool			bShowSalesText;

#if defined(__BL_FOG_FIX__)
			bool			bIsFogModeEnabled;
#endif


#if defined(ENABLE_OFFLINE_SHOP_SYSTEM) && defined(ENABLE_OFFLINE_SHOP_PROGRESSIVE_LOADING)
			bool			bOfflineShopProgressiveLoading;
#endif
#ifdef ENABLE_SKYBOX_CHANGE
			int				iSkyBoxPreset;
#endif
#ifdef ENABLE_TEXTURE_CHANGER
			int				iTextureChangerPreset;
			int				iTerrainTextureStyle;
#endif
#ifdef ENABLE_MOB_DEATH_DISSOLVE
			bool			bMobDeathDissolve;
#endif
#ifdef KULKI_EXPA_OFF_ON
			bool			bExpBallEffect;
#endif
#ifdef ENABLE_EQ_SEARCH
			bool			bInventorySearch;
#endif
#ifdef ENABLE_TWEENY_LIBRARY
			bool			bWindowAnimation;
#endif
#ifdef ENABLE_TEXT_SHADOW
			bool			bTextShadowMode;
#endif
#ifdef ENABLE_UI_BACKGROUND_BLUR
			bool			bBackgroundBlur;
#endif
#ifdef ENABLE_FREETYPE_SWITCH
			bool			bUseFreeType;
#endif
#if defined(WJ_SHOW_MOB_INFO) && defined(ENABLE_SHOW_MOBAIFLAG)
			bool			bShowMobAIFlag;
#endif
#if defined(WJ_SHOW_MOB_INFO) && defined(ENABLE_SHOW_MOBLEVEL)
			bool			bShowMobLevel;
#endif
#ifdef ENABLE_HIDDEN_SHOW_LEVEL
			bool			bShowCharacterLevel;
#endif
#if defined(__BL_ENVIRONMENT_EFFECT_OPTION__)
			bool			bNightMode;
			bool			bSnowMode;
			bool			bSnowTextureMode;
#endif
		} TConfig;

	public:
		CPythonSystem();
		virtual ~CPythonSystem();

		void Clear();
		void SetInterfaceHandler(PyObject * poHandler);
		void DestroyInterfaceHandler();

		// Config
		void							SetDefaultConfig();
		bool							LoadConfig();
		bool							SaveConfig();
		void							ApplyConfig();
		void							SetConfig(TConfig * set_config);
		TConfig *						GetConfig();
		void							ChangeSystem();

		// Interface
		bool							LoadInterfaceStatus();
		void							SaveInterfaceStatus();
		bool							isInterfaceConfig();
		const TWindowStatus &			GetWindowStatusReference(int iIndex);

		DWORD							GetWidth();
		DWORD							GetHeight();
		DWORD							GetBPP();
		DWORD							GetFrequency();
		bool							IsSoftwareCursor();
		bool							IsWindowed();
		bool							IsViewChat();
		bool							IsAlwaysShowName();
		bool							IsShowDamage();
		bool							IsShowSalesText();
#if defined(ENABLE_OFFLINE_SHOP_SYSTEM) && defined(ENABLE_OFFLINE_SHOP_PROGRESSIVE_LOADING)
		bool							GetOfflineShopProgressiveLoading() const;
#endif
		bool							IsUseDefaultIME();
		bool							IsNoSoundCard();
		bool							IsAutoTiling();
		bool							IsSoftwareTiling();
		void							SetSoftwareTiling(bool isEnable);
		void							SetViewChatFlag(int iFlag);
		void							SetAlwaysShowNameFlag(int iFlag);
		void							SetShowDamageFlag(int iFlag);
		void							SetShowSalesTextFlag(int iFlag);
#if defined(ENABLE_OFFLINE_SHOP_SYSTEM) && defined(ENABLE_OFFLINE_SHOP_PROGRESSIVE_LOADING)
		void							SetOfflineShopProgressiveLoading(bool bEnable);
#endif
#ifdef ENABLE_SKYBOX_CHANGE
		void							SetSkyBoxPreset(unsigned int preset);
		int								GetSkyBoxPreset() const;
#endif
#ifdef ENABLE_TWEENY_LIBRARY
		void							SetWindowAnimation(bool bFlag);
		bool							GetWindowAnimation() const;
#endif
#ifdef ENABLE_TEXT_SHADOW
		void							SetTextShadowMode(int iFlag);
		bool							GetTextShadowMode() const;
#endif
#ifdef ENABLE_FREETYPE_SWITCH
		void							SetUseFreeType(bool bFlag);
		bool							GetUseFreeType() const;
#endif
#if defined(WJ_SHOW_MOB_INFO) && defined(ENABLE_SHOW_MOBAIFLAG)
		bool							IsShowMobAIFlag();
		void							SetShowMobAIFlagFlag(int iFlag);
#endif
#if defined(WJ_SHOW_MOB_INFO) && defined(ENABLE_SHOW_MOBLEVEL)
		bool							IsShowMobLevel();
		void							SetShowMobLevelFlag(int iFlag);
#endif
#ifdef ENABLE_HIDDEN_SHOW_LEVEL
		bool							IsShowCharacterLevel();
		void							SetShowCharacterLevelFlag(int iFlag);
#endif

		bool GetBorderlessWindow() const;
		void SetBorderlessWindow(bool bEnable);

		// Window
		void							SaveWindowStatus(int iIndex, int iVisible, int iMinimized, int ix, int iy, int iHeight);

		// SaveID
		int								IsSaveID();
		const char *					GetSaveID();
		void							SetSaveID(int iValue, const char * c_szSaveID);

		/// Display
		void							GetDisplaySettings();

		int								GetResolutionCount();
		int								GetFrequencyCount(int index);
		bool							GetResolution(int index, OUT DWORD *width, OUT DWORD *height, OUT DWORD *bpp);
		bool							GetFrequency(int index, int freq_index, OUT DWORD *frequncy);
		int								GetResolutionIndex(DWORD width, DWORD height, DWORD bpp);
		int								GetFrequencyIndex(int res_index, DWORD frequency);
		bool							isViewCulling();

		// Sound
		float							GetMusicVolume();
		int								GetSoundVolume();
		void							SetMusicVolume(float fVolume);
		void							SetSoundVolumef(float fVolume);

			int								GetDistance();
			int								GetShadowLevel();
			void							SetShadowLevel(unsigned int level);

#if defined(__BL_FOG_FIX__)
		void							SetFogMode(bool bEnable);
		bool							GetFogMode() const;
#endif

#ifdef ENABLE_TEXTURE_CHANGER
			int							GetTextureChangerPreset() const;
			void							SetTextureChangerPreset(int iPreset);
			int							GetTerrainTextureStyle() const;
			void							SetTerrainTextureStyle(int iStyle);
#endif
#ifdef ENABLE_MOB_DEATH_DISSOLVE
			bool							GetMobDeathDissolve() const;
			void							SetMobDeathDissolve(bool bEnable);
#endif
#ifdef KULKI_EXPA_OFF_ON
			bool							GetExpBallEffect() const;
			void							SetExpBallEffect(bool bEnable);
#endif
#ifdef ENABLE_EQ_SEARCH
			bool							GetInventorySearch() const;
			void							SetInventorySearch(bool bEnable);
#endif
#if defined(ENABLE_FOV_OPTION)
			float							GetFOV();
			void							SetFOV(float fValue);
#endif
#ifdef ENABLE_STONE_SCALE
			float							GetStoneScale();
			void							SetStoneScale(float fValue);
#endif
#ifdef ENABLE_FIRST_PERSON_CAMERA
			bool							GetFirstPersonCamera() const;
			void							SetFirstPersonCamera(bool bEnable);
#endif
#ifdef ENABLE_UI_BACKGROUND_BLUR
			bool			GetBackgroundBlur() const;
			void			SetBackgroundBlur(bool bEnable);
#endif
#ifdef ENABLE_ANTIALIASING_8X
			int								GetAntialiasing();
			void							SetAntialiasing(int level);
#endif
#if defined(__BL_SHADOW_RENDER_QUALITY_OPTION__)
		int								GetShadowQualityLevel() const;
		void							SetShadowQualityLevel(int iLevel);

		int								GetShadowTargetLevel() const;
		void							SetShadowTargetLevel(int iLevel);
#endif

#if defined(__BL_ENVIRONMENT_EFFECT_OPTION__)
		void							SetNightModeOption(bool bEnable);
		bool							GetNightModeOption() const;
		
		void							SetSnowModeOption(bool bEnable);
		bool							GetSnowModeOption() const;

		void							SetSnowTextureModeOption(bool bEnable);
		bool							GetSnowTextureModeOption() const;
#endif

	private:
#if defined(__BL_SHADOW_RENDER_QUALITY_OPTION__)
		void							UpdateLegacyShadowLevelFromSplit();
		void							UpdateSplitShadowLevelsFromLegacy();
#endif

	protected:
		TResolution						m_ResolutionList[RESOLUTION_MAX_NUM];
		int								m_ResolutionCount;

		TConfig							m_Config;
		TConfig							m_OldConfig;

		bool							m_isInterfaceConfig;
		PyObject *						m_poInterfaceHandler;
		TWindowStatus					m_WindowStatus[WINDOW_MAX_NUM];
};
//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec
