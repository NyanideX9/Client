#pragma once

#include "../UserInterface/Locale_inc.h"
#include "EffectInstance.h"

class CEffectManager : public CScreen, public CSingleton<CEffectManager>
{
	public:
		enum EEffectType
		{
			EFFECT_TYPE_NONE				= 0,
			EFFECT_TYPE_PARTICLE			= 1,
			EFFECT_TYPE_ANIMATION_TEXTURE	= 2,
			EFFECT_TYPE_MESH				= 3,
			EFFECT_TYPE_SIMPLE_LIGHT		= 4,

			EFFECT_TYPE_MAX_NUM				= 4,
		};

		enum EEffectPriority
		{
			EFFECT_PRIORITY_NORMAL,
			EFFECT_PRIORITY_IMPORTANT,
			EFFECT_PRIORITY_CRITICAL,
		};

		typedef std::map<DWORD, CEffectData*> TEffectDataMap;
		typedef std::map<DWORD, CEffectInstance*> TEffectInstanceMap;

	public:
		CEffectManager();
		virtual ~CEffectManager();

		void Destroy();

		void UpdateSound();
		void Update();
		void Render();

		void GetInfo(std::string* pstInfo);

		bool IsAliveEffect(DWORD dwInstanceIndex);

		// Register
		BOOL RegisterEffect(const char * c_szFileName,bool isExistDelete=false,bool isNeedCache=false);
		BOOL RegisterEffect2(const char * c_szFileName, DWORD* pdwRetCRC, bool isNeedCache=false);

		void DeleteAllInstances();

		// Usage
		int CreateEffect(DWORD dwID, const D3DXVECTOR3 & c_rv3Position, const D3DXVECTOR3 & c_rv3Rotation, int iPriority = EFFECT_PRIORITY_NORMAL);
		int CreateEffect(const char * c_szFileName, const D3DXVECTOR3 & c_rv3Position, const D3DXVECTOR3 & c_rv3Rotation, int iPriority = EFFECT_PRIORITY_NORMAL);

		void CreateEffectInstance(DWORD dwInstanceIndex, DWORD dwID, int iPriority = EFFECT_PRIORITY_NORMAL);
		BOOL SelectEffectInstance(DWORD dwInstanceIndex);
		bool DestroyEffectInstance(DWORD dwInstanceIndex);
		void DeactiveEffectInstance(DWORD dwInstanceIndex);

		void SetEffectTextures(DWORD dwID,std::vector<string> textures);
		void SetEffectInstancePosition(const D3DXVECTOR3 & c_rv3Position);
		void SetEffectInstanceRotation(const D3DXVECTOR3 & c_rv3Rotation);
		void SetEffectInstanceGlobalMatrix(const D3DXMATRIX & c_rmatGlobal);

#ifdef ENABLE_EFFECT_TERRAIN_DEFORMATION
		typedef bool (*FTerrainHeightQuery)(float fx, float fy, float * pfHeight);
		typedef DWORD (*FTerrainRevisionQuery)();
		typedef float (*FTerrainCellScaleQuery)();

		static void SetTerrainHeightProvider(FTerrainHeightQuery pHeightQuery, FTerrainRevisionQuery pRevisionQuery, FTerrainCellScaleQuery pCellScaleQuery);
		static void ClearTerrainHeightProvider();
		static bool HasTerrainHeightProvider();
		static bool QueryTerrainHeight(float fx, float fy, float * pfHeight);
		static DWORD GetTerrainHeightProviderRevision();
		static float GetTerrainHeightProviderCellScale();
#endif

		void ShowEffect();
		void HideEffect();

#ifdef __ENABLE_STEALTH_FIX__
		void ApplyAlwaysHidden();
		void ReleaseAlwaysHidden();
#endif

		// Temporary function
		DWORD GetRandomEffect();
		int GetEmptyIndex();
		bool GetEffectData(DWORD dwID, CEffectData ** ppEffect);
		bool GetEffectData(DWORD dwID, const CEffectData ** c_ppEffect);

		void CreateUnsafeEffectInstance(DWORD dwEffectDataID, CEffectInstance ** ppEffectInstance);
		bool DestroyUnsafeEffectInstance(CEffectInstance * pEffectInstance);

		int GetRenderingEffectCount();

#ifdef ENABLE_EFFECT_LIMIT
		static void SetEffectLimit(int iLimit) { ms_iEffectLimit = iLimit > 0 ? iLimit : 0; }
		static int GetEffectLimit() { return ms_iEffectLimit; }
		static int GetActiveEffectCount() { return ms_iActiveEffectCount; }
		static void SetMainPlayerPosition(const D3DXVECTOR3& v3Pos) { ms_v3PlayerPosition = v3Pos; }
		static float GetDistanceFromPlayer(const D3DXVECTOR3& v3Pos);
		static bool CanCreateEffect(const D3DXVECTOR3& v3Pos, int iPriority = EFFECT_PRIORITY_NORMAL);
		static void IncreaseActiveEffectCount() { ++ms_iActiveEffectCount; }
		static void DecreaseActiveEffectCount() { if (ms_iActiveEffectCount > 0) --ms_iActiveEffectCount; }
#endif

	protected:
		void __Initialize();

		void __DestroyEffectInstanceMap();
		void __DestroyEffectDataMap();

#ifdef ENABLE_EFFECT_LIMIT
		static int __GetEffectLimitForPriority(int iPriority);
		static bool __CanCreateEffect(int iPriority);
#endif

	protected:
		bool m_isDisableSortRendering;
		TEffectDataMap					m_kEftDataMap;
		TEffectInstanceMap				m_kEftInstMap;

		CEffectInstance *				m_pSelectedEffectInstance;

#ifdef ENABLE_EFFECT_RENDER_OPTIMIZATION
		std::vector<CEffectInstance*>	m_kVct_pkEftInstVisible;
#endif

#ifdef ENABLE_EFFECT_TERRAIN_DEFORMATION
		static FTerrainHeightQuery		ms_pTerrainHeightQuery;
		static FTerrainRevisionQuery		ms_pTerrainRevisionQuery;
		static FTerrainCellScaleQuery	ms_pTerrainCellScaleQuery;
#endif

#ifdef ENABLE_EFFECT_LIMIT
		static int						ms_iEffectLimit;
		static int						ms_iActiveEffectCount;
		static D3DXVECTOR3				ms_v3PlayerPosition;
		static DWORD					ms_dwUpdateFrameCounter;
#endif
};
//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec
