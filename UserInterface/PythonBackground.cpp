// PythonBackground.cpp: implementation of the CPythonBackground class.
//
//////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "../eterlib/CullingManager.h"
#include "../eterlib/Camera.h"
#include "../eterPack/EterPackManager.h"
#include "../gamelib/MapOutDoor.h"
#include "../gamelib/PropertyLoader.h"
#include "../EffectLib/EffectManager.h"

#include "PythonBackground.h"
#include "PythonCharacterManager.h"
#include "PythonNetworkStream.h"
#include "PythonMiniMap.h"
#include "PythonSystem.h"
#ifdef TELEMETRIA_TELEPORT
#include "../EterBase/TeleportTiming.h"
#endif
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
#include "../EterBase/MapLoadingProfiler.h"
#endif

std::string g_strEffectName = "d:/ymir work/effect/etc/direction/direction_land.mse";
#ifdef ENABLE_SEARCH_SHOP
std::string g_strEffectShopSearchName = "d:/ymir work/effect/etc/direction/direction_land2.mse";
#endif

#ifdef ENABLE_EFFECT_TERRAIN_DEFORMATION
namespace
{
	bool __EffectTerrainHeightQuery(float fx, float fy, float * pfHeight)
	{
		CPythonBackground * pBackground = CPythonBackground::InstancePtr();
		if (!pBackground || !pBackground->IsMapReady())
			return false;

		return pBackground->GetTerrainHeight(fx, fy, pfHeight);
	}

	DWORD __EffectTerrainRevisionQuery()
	{
		CPythonBackground * pBackground = CPythonBackground::InstancePtr();
		if (!pBackground)
			return 0;

		return pBackground->GetTerrainHeightRevision();
	}

	float __EffectTerrainCellScaleQuery()
	{
		CPythonBackground * pBackground = CPythonBackground::InstancePtr();
		if (!pBackground)
			return 200.0f;

		return pBackground->GetTerrainCellScale();
	}
}
#endif

#if defined(__BL_SHADOW_RENDER_QUALITY_OPTION__)
namespace
{
	int ShadowQualityFromLegacyLevel(int level)
	{
		switch (level)
		{
		case CPythonBackground::SHADOW_ALL_HIGH:
			return CPythonBackground::SHADOW_QUALITY_AVERAGE;
		case CPythonBackground::SHADOW_ALL_MAX:
			return CPythonBackground::SHADOW_QUALITY_GOOD;
		default:
			return CPythonBackground::SHADOW_QUALITY_BAD;
		}
	}

	int ShadowTargetFromLegacyLevel(int level)
	{
		switch (level)
		{
		case CPythonBackground::SHADOW_NONE:
			return CPythonBackground::SHADOW_TARGET_NONE;
		case CPythonBackground::SHADOW_GROUND:
			return CPythonBackground::SHADOW_TARGET_GROUND;
		case CPythonBackground::SHADOW_GROUND_AND_SOLO:
			return CPythonBackground::SHADOW_TARGET_GROUND_AND_SOLO;
		default:
			return CPythonBackground::SHADOW_TARGET_ALL;
		}
	}

	int LegacyShadowLevelFromSplit(int targetLevel, int qualityLevel)
	{
		switch (targetLevel)
		{
		case CPythonBackground::SHADOW_TARGET_NONE:
			return CPythonBackground::SHADOW_NONE;
		case CPythonBackground::SHADOW_TARGET_GROUND:
			return CPythonBackground::SHADOW_GROUND;
		case CPythonBackground::SHADOW_TARGET_GROUND_AND_SOLO:
			return CPythonBackground::SHADOW_GROUND_AND_SOLO;
		default:
			switch (qualityLevel)
			{
			case CPythonBackground::SHADOW_QUALITY_AVERAGE:
				return CPythonBackground::SHADOW_ALL_HIGH;
			case CPythonBackground::SHADOW_QUALITY_GOOD:
				return CPythonBackground::SHADOW_ALL_MAX;
			default:
				return CPythonBackground::SHADOW_ALL;
			}
		}
	}
}
#endif

DWORD CPythonBackground::GetRenderShadowTime()
{
	return m_dwRenderShadowTime;
}

bool CPythonBackground::SetVisiblePart(int eMapOutDoorPart, bool isVisible)
{
	if (!m_pkMap)
		return false;

	CMapOutdoor& rkMap=GetMapOutdoorRef();
	rkMap.SetVisiblePart(eMapOutDoorPart, isVisible);
	return true;
}

void CPythonBackground::EnableTerrainOnlyForHeight()
{
	if (!m_pkMap)
		return;

	CMapOutdoor& rkMap=GetMapOutdoorRef();
	rkMap.EnableTerrainOnlyForHeight(TRUE);
}

bool CPythonBackground::SetSplatLimit(int iSplatNum)
{
	if (!m_pkMap)
		return false;

	CMapOutdoor& rkMap = GetMapOutdoorRef();
	rkMap.SetSplatLimit(iSplatNum);
	return true;
}

void CPythonBackground::CreateCharacterShadowTexture()
{
	if (!m_pkMap)
		return;

	CMapOutdoor& rkMap = GetMapOutdoorRef();
	rkMap.CreateCharacterShadowTexture();
}

void CPythonBackground::ReleaseCharacterShadowTexture()
{
	if (!m_pkMap)
		return;

	CMapOutdoor& rkMap = GetMapOutdoorRef();
	rkMap.ReleaseCharacterShadowTexture();
}

#if defined(__BL_SHADOW_RENDER_QUALITY_OPTION__)
void CPythonBackground::RefreshShadowQualityLevel()
{
	SetShadowQualityLevel(CPythonSystem::Instance().GetShadowQualityLevel());
}

void CPythonBackground::SetShadowQualityLevel(int iLevel)
{
	iLevel = MINMAX(SHADOW_QUALITY_BAD, iLevel, SHADOW_QUALITY_GOOD);
	if (m_eShadowQualityLevel == iLevel)
		return;

	m_eShadowQualityLevel = iLevel;
	m_eShadowLevel = LegacyShadowLevelFromSplit(m_eShadowTargetLevel, m_eShadowQualityLevel);

	if (!m_pkMap)
		return;

	CMapOutdoor& rkMap = GetMapOutdoorRef();
	switch (m_eShadowQualityLevel)
	{
	case SHADOW_QUALITY_BAD:
		rkMap.SetShadowTextureSize(512);
		break;
	case SHADOW_QUALITY_AVERAGE:
		rkMap.SetShadowTextureSize(1024);
		break;
	case SHADOW_QUALITY_GOOD:
		rkMap.SetShadowTextureSize(2048);
		break;
	}
}

void CPythonBackground::RefreshShadowTargetLevel()
{
	SetShadowTargetLevel(CPythonSystem::Instance().GetShadowTargetLevel());
}

void CPythonBackground::SetShadowTargetLevel(int iLevel)
{
	iLevel = MINMAX(SHADOW_TARGET_NONE, iLevel, SHADOW_TARGET_ALL);
	if (!m_pkMap)
	{
		m_eShadowTargetLevel = iLevel;
		m_eShadowLevel = LegacyShadowLevelFromSplit(m_eShadowTargetLevel, m_eShadowQualityLevel);
		return;
	}

	m_eShadowTargetLevel = iLevel;
	m_eShadowLevel = LegacyShadowLevelFromSplit(m_eShadowTargetLevel, m_eShadowQualityLevel);

	CMapOutdoor& rkMap = GetMapOutdoorRef();
	switch (m_eShadowTargetLevel)
	{
	case SHADOW_TARGET_NONE:
		rkMap.SetDrawShadow(false);
		rkMap.SetDrawCharacterShadow(false);
		break;
	case SHADOW_TARGET_GROUND:
	case SHADOW_TARGET_GROUND_AND_SOLO:
	case SHADOW_TARGET_ALL:
		rkMap.SetDrawShadow(true);
		rkMap.SetDrawCharacterShadow(true);
		break;
	}
}
#endif

void CPythonBackground::RefreshShadowLevel()
{
	SetShadowLevel(CPythonSystem::Instance().GetShadowLevel());
}

bool CPythonBackground::SetShadowLevel(int eLevel)
{
#if defined(__BL_SHADOW_RENDER_QUALITY_OPTION__)
	eLevel = MINMAX(SHADOW_NONE, eLevel, SHADOW_ALL_MAX);
	m_eShadowLevel = eLevel;
	SetShadowQualityLevel(ShadowQualityFromLegacyLevel(eLevel));
	SetShadowTargetLevel(ShadowTargetFromLegacyLevel(eLevel));
	return m_pkMap != NULL;
#else
	if (!m_pkMap)
		return false;

	if (m_eShadowLevel == eLevel)
		return true;

	CMapOutdoor& rkMap = GetMapOutdoorRef();

	m_eShadowLevel = eLevel;

#ifdef DYNAMIC_SHADOW
	switch (m_eShadowLevel)
	{
		case SHADOW_NONE:
			rkMap.SetDrawShadow(false);
			rkMap.SetShadowTextureSize(512 * SHADOW_TEXTURE_MULTIPLIER);
			break;

		case SHADOW_GROUND:
			rkMap.SetDrawShadow(true);
			rkMap.SetDrawCharacterShadow(false);
			rkMap.SetShadowTextureSize(512 * SHADOW_TEXTURE_MULTIPLIER);
			break;

		case SHADOW_GROUND_AND_SOLO:
			rkMap.SetDrawShadow(true);
			rkMap.SetDrawCharacterShadow(true);
			rkMap.SetShadowTextureSize(512 * SHADOW_TEXTURE_MULTIPLIER);
			break;

		case SHADOW_ALL:
			rkMap.SetDrawShadow(true);	
			rkMap.SetDrawCharacterShadow(true);
			rkMap.SetShadowTextureSize(512 * SHADOW_TEXTURE_MULTIPLIER);
			break;

		case SHADOW_ALL_HIGH:
			rkMap.SetDrawShadow(true);	
			rkMap.SetDrawCharacterShadow(true);
			rkMap.SetShadowTextureSize(1024 * SHADOW_TEXTURE_MULTIPLIER);
			break;

		case SHADOW_ALL_MAX:
			rkMap.SetDrawShadow(true);	
			rkMap.SetDrawCharacterShadow(true);
			rkMap.SetShadowTextureSize(2048 * SHADOW_TEXTURE_MULTIPLIER);
			break;
	}
#else
	switch (m_eShadowLevel)
	{
		case SHADOW_NONE:
			rkMap.SetDrawShadow(false);
			rkMap.SetShadowTextureSize(512);
			break;

		case SHADOW_GROUND:
			rkMap.SetDrawShadow(true);
			rkMap.SetDrawCharacterShadow(false);
			rkMap.SetShadowTextureSize(512);
			break;

		case SHADOW_GROUND_AND_SOLO:
			rkMap.SetDrawShadow(true);
			rkMap.SetDrawCharacterShadow(true);
			rkMap.SetShadowTextureSize(512);
			break;

		case SHADOW_ALL:
			rkMap.SetDrawShadow(true);
			rkMap.SetDrawCharacterShadow(true);
			rkMap.SetShadowTextureSize(512);
			break;

		case SHADOW_ALL_HIGH:
			rkMap.SetDrawShadow(true);
			rkMap.SetDrawCharacterShadow(true);
			rkMap.SetShadowTextureSize(1024);
			break;

		case SHADOW_ALL_MAX:
			rkMap.SetDrawShadow(true);
			rkMap.SetDrawCharacterShadow(true);
			rkMap.SetShadowTextureSize(2048);
			break;
	}
#endif
	return true;
#endif
}

void CPythonBackground::SelectViewDistanceNum(int eNum)
{
	if (!m_pkMap)
		return;

	CMapOutdoor& rkMap=GetMapOutdoorRef();

	if (!mc_pcurEnvironmentData)
	{
		TraceError("CPythonBackground::SelectViewDistanceNum(int eNum=%d) mc_pcurEnvironmentData is NULL", eNum);
		return;
	}

	m_eViewDistanceNum = eNum;

	TEnvironmentData * env = ((TEnvironmentData *) mc_pcurEnvironmentData);

	if (env->bReserve)
	{
		env->m_fFogNearDistance = m_ViewDistanceSet[m_eViewDistanceNum].m_fFogStart;
		env->m_fFogFarDistance = m_ViewDistanceSet[m_eViewDistanceNum].m_fFogEnd;
		env->v3SkyBoxScale = m_ViewDistanceSet[m_eViewDistanceNum].m_v3SkyBoxScale;
		rkMap.SetEnvironmentSkyBox();
	}
}

void CPythonBackground::SetViewDistanceSet(int eNum, float fFarClip)
{
	if (!m_pkMap)
		return;

	m_ViewDistanceSet[eNum].m_fFogStart		= fFarClip * 0.5f;//0.3333333f;
	m_ViewDistanceSet[eNum].m_fFogEnd		= fFarClip * 0.7f;//0.6666667f;

	float fSkyBoxScale						= fFarClip * 0.6f;//0.5773502f;
	m_ViewDistanceSet[eNum].m_v3SkyBoxScale	= D3DXVECTOR3(fSkyBoxScale, fSkyBoxScale, fSkyBoxScale);
	m_ViewDistanceSet[eNum].m_fFarClip		= fFarClip;

	if (eNum == m_eViewDistanceNum)
		SelectViewDistanceNum(eNum);
}

float CPythonBackground::GetFarClip()
{
	if (!m_pkMap)
		return 50000.0f;

	if (m_ViewDistanceSet[m_eViewDistanceNum].m_fFarClip==0.0f)
	{
		TraceError("CPythonBackground::GetFarClip m_eViewDistanceNum=%d", m_eViewDistanceNum);
		m_ViewDistanceSet[m_eViewDistanceNum].m_fFarClip=25600.0f;
	}

	return m_ViewDistanceSet[m_eViewDistanceNum].m_fFarClip;
}

#ifdef ENABLE_AREA_OPTIMIZATION
void GetDistanceSetInfo(int * peNum, float * pfStart, float * pfEnd, float * pfFarClip)
{
	CPythonBackground::Instance().GetDistanceSetInfo(peNum, pfStart, pfEnd, pfFarClip);
}
#endif


void CPythonBackground::GetDistanceSetInfo(int * peNum, float * pfStart, float * pfEnd, float * pfFarClip)
{
	if (!m_pkMap)
	{
		*peNum = 4;
		*pfStart= 10000.0f;
		*pfEnd= 15000.0f;
		*pfFarClip = 50000.0f;
		return;
	}
	*peNum = m_eViewDistanceNum;
	*pfStart = m_ViewDistanceSet[m_eViewDistanceNum].m_fFogStart;
	*pfEnd= m_ViewDistanceSet[m_eViewDistanceNum].m_fFogEnd;
	*pfFarClip = m_ViewDistanceSet[m_eViewDistanceNum].m_fFarClip;
}

//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////

CPythonBackground::CPythonBackground()
{
	m_dwRenderShadowTime=0;
	m_eViewDistanceNum=0;
	m_eViewDistanceNum=0;
	m_eViewDistanceNum=0;
#if defined(__BL_SHADOW_RENDER_QUALITY_OPTION__)
	m_eShadowQualityLevel = SHADOW_QUALITY_BAD;
	m_eShadowTargetLevel = SHADOW_TARGET_NONE;
#endif
	m_eShadowLevel=SHADOW_NONE;
	m_dwBaseX=0;
	m_dwBaseY=0;
	m_strMapName="";
	m_iDayMode = DAY_MODE_LIGHT;
	m_iXMasTreeGrade = 0;
	m_bVisibleGuildArea = FALSE;

#if defined(__BL_ENVIRONMENT_EFFECT_OPTION__)
	m_bXMasShowEvent = false;
	m_bNightMode = true;
	m_bSnowMode = true;
	m_bSnowTextureMode = true;
#endif

	SetViewDistanceSet(4, 25600.0f);
	SetViewDistanceSet(3, 25600.0f);
	SetViewDistanceSet(2, 25600.0f);
	SetViewDistanceSet(1, 25600.0f);
	SetViewDistanceSet(0, 25600.0f);
	Initialize();
}

CPythonBackground::~CPythonBackground()
{
	Tracen("CPythonBackground Clear");
}

#define ENABLE_ATLASINFO_FROM_ROOT
void CPythonBackground::Initialize()
{
#ifdef ENABLE_ATLASINFO_FROM_ROOT
	std::string stAtlasInfoFileName("AtlasInfo.txt");
#else
	std::string stAtlasInfoFileName (LocaleService_GetLocalePath());
	stAtlasInfoFileName += "/AtlasInfo.txt";
#endif
	SetAtlasInfoFileName(stAtlasInfoFileName.c_str());
	CMapManager::Initialize();
#ifdef ENABLE_EFFECT_TERRAIN_DEFORMATION
	CEffectManager::SetTerrainHeightProvider(__EffectTerrainHeightQuery, __EffectTerrainRevisionQuery, __EffectTerrainCellScaleQuery);
#endif
}

void CPythonBackground::__CreateProperty()
{
	if (CEterPackManager::SEARCH_FILE_FIRST == CEterPackManager::Instance().GetSearchMode() &&
		_access("property", 0) == 0)
	{
		m_PropertyManager.Initialize(NULL);

		CPropertyLoader PropertyLoader;
		PropertyLoader.SetPropertyManager(&m_PropertyManager);
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
		MapLoadingProfiler::CScope kPropertyFileScanScope(MapLoadingProfiler::METRIC_BACKGROUND_PROPERTY_FILE_SCAN);
#endif
		PropertyLoader.Create("*.*", "Property");
	}
	else
	{
		m_PropertyManager.Initialize("pack/property");
	}
}

//////////////////////////////////////////////////////////////////////
// Normal Functions
//////////////////////////////////////////////////////////////////////

bool CPythonBackground::GetPickingPoint(D3DXVECTOR3 * v3IntersectPt)
{
	CMapOutdoor& rkMap=GetMapOutdoorRef();
	return rkMap.GetPickingPoint(v3IntersectPt);
}

bool CPythonBackground::GetPickingPointWithRay(const CRay & rRay, D3DXVECTOR3 * v3IntersectPt)
{
	CMapOutdoor& rkMap=GetMapOutdoorRef();
	return rkMap.GetPickingPointWithRay(rRay, v3IntersectPt);
}

bool CPythonBackground::GetPickingPointWithRayOnlyTerrain(const CRay & rRay, D3DXVECTOR3 * v3IntersectPt)
{
	CMapOutdoor& rkMap=GetMapOutdoorRef();
	return rkMap.GetPickingPointWithRayOnlyTerrain(rRay, v3IntersectPt);
}

BOOL CPythonBackground::GetLightDirection(D3DXVECTOR3 & rv3LightDirection)
{
	if (!mc_pcurEnvironmentData)
		return FALSE;

	rv3LightDirection.x = mc_pcurEnvironmentData->DirLights[ENV_DIRLIGHT_BACKGROUND].Direction.x;
	rv3LightDirection.y = mc_pcurEnvironmentData->DirLights[ENV_DIRLIGHT_BACKGROUND].Direction.y;
	rv3LightDirection.z = mc_pcurEnvironmentData->DirLights[ENV_DIRLIGHT_BACKGROUND].Direction.z;
	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////
void CPythonBackground::Destroy()
{
#ifdef ENABLE_EFFECT_TERRAIN_DEFORMATION
	CEffectManager::ClearTerrainHeightProvider();
#endif
	CMapManager::Destroy();
	m_SnowEnvironment.Destroy();
	m_bVisibleGuildArea = FALSE;
}

void CPythonBackground::Create()
{
	static int s_isCreateProperty = false;

	if (!s_isCreateProperty)
	{
		s_isCreateProperty = true;
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
		{
			MapLoadingProfiler::CScope kPropertyInitializeScope(MapLoadingProfiler::METRIC_BACKGROUND_PROPERTY_INITIALIZE);
			__CreateProperty();
		}
		if (MapLoadingProfiler::IsActive())
		{
			MapLoadingProfiler::CScope kPropertyFingerprintScope(MapLoadingProfiler::METRIC_PROPERTY_STATE_FINGERPRINT);
			unsigned __int64 ullFingerprint = 0;
			DWORD dwPropertyCount = 0;
			DWORD dwReservedCount = 0;
			m_PropertyManager.GetDiagnosticFingerprint(ullFingerprint, dwPropertyCount, dwReservedCount);
			MapLoadingProfiler::SetPropertyFinalCounts(dwPropertyCount, dwReservedCount);
			MapLoadingProfiler::SetPropertyStateFingerprint(ullFingerprint);
		}
#else
		__CreateProperty();
#endif
	}

#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
	{
		MapLoadingProfiler::CScope kMapManagerCreateScope(MapLoadingProfiler::METRIC_BACKGROUND_MAP_MANAGER_CREATE);
		CMapManager::Create();
	}
	{
		MapLoadingProfiler::CScope kSnowCreateScope(MapLoadingProfiler::METRIC_BACKGROUND_SNOW_CREATE);
		m_SnowEnvironment.Create();
	}
#else
	CMapManager::Create();
	m_SnowEnvironment.Create();
#endif
#ifdef ENABLE_EFFECT_TERRAIN_DEFORMATION
	CEffectManager::SetTerrainHeightProvider(__EffectTerrainHeightQuery, __EffectTerrainRevisionQuery, __EffectTerrainCellScaleQuery);
#endif
}

struct FGetPortalID
{
	float m_fRequestX, m_fRequestY;
	std::set<int> m_kSet_iPortalID;
	FGetPortalID(float fRequestX, float fRequestY)
	{
		m_fRequestX=fRequestX;
		m_fRequestY=fRequestY;
	}
	void operator () (CGraphicObjectInstance * pObject)
	{
		for (int i = 0; i < PORTAL_ID_MAX_NUM; ++i)
		{
			int iID = pObject->GetPortal(i);
			if (0 == iID)
				break;

			m_kSet_iPortalID.insert(iID);
		}
	}
};

void CPythonBackground::Update(float fCenterX, float fCenterY, float fCenterZ)
{
	if (!IsMapReady())
		return;
#ifdef __PERFORMANCE_CHECKER__
	DWORD t1=ELTimer_GetMSec();
#endif
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
	{
		MapLoadingProfiler::CScope kUpdateMapScope(MapLoadingProfiler::METRIC_UPDATE_MAP);
		UpdateMap(fCenterX, fCenterY, fCenterZ);
	}
#else
	UpdateMap(fCenterX, fCenterY, fCenterZ);
#endif
#ifdef ENABLE_AREA_OPTIMIZATION
	CMapOutdoor& rkMap = GetMapOutdoorRef();
	if (rkMap.ConsumeAreaChangedFlag())
	{
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
		MapLoadingProfiler::CScope kAreaHeightRefreshScope(MapLoadingProfiler::METRIC_UPDATE_CHARACTER_HEIGHTS);
#endif
		CPythonCharacterManager::Instance().RefreshAllCharacterHeights();
	}
#endif
#ifdef __PERFORMANCE_CHECKER__
	DWORD t2=ELTimer_GetMSec();
#endif
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
	{
		MapLoadingProfiler::CScope kAmbienceScope(MapLoadingProfiler::METRIC_UPDATE_AMBIENCE);
		UpdateAroundAmbience(fCenterX, fCenterY, fCenterZ);
	}
#else
	UpdateAroundAmbience(fCenterX, fCenterY, fCenterZ);
#endif
#ifdef __PERFORMANCE_CHECKER__
	DWORD t3=ELTimer_GetMSec();
#endif
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
	{
		MapLoadingProfiler::CScope kSnowUpdateScope(MapLoadingProfiler::METRIC_UPDATE_SNOW);
		m_SnowEnvironment.Update(D3DXVECTOR3(fCenterX, -fCenterY, fCenterZ));
	}
#else
	m_SnowEnvironment.Update(D3DXVECTOR3(fCenterX, -fCenterY, fCenterZ));
#endif

#ifdef __PERFORMANCE_CHECKER__
	{
		static FILE* fp=fopen("perf_bg_update.txt", "w");
		if (t3-t1>5)
		{
			fprintf(fp, "BG.Total %d (Time %f)\n", t3-t1, ELTimer_GetMSec()/1000.0f);
			fprintf(fp, "BG.UpdateMap %d\n", t2-t1);
			fprintf(fp, "BG.UpdateAmb %d\n", t3-t2);
			fflush(fp);
		}
	}
#endif

#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
	{
		MapLoadingProfiler::CScope kPortalUpdateScope(MapLoadingProfiler::METRIC_UPDATE_PORTALS);
#endif
	// Portal Process

#ifndef ENABLE_AREA_OPTIMIZATION
	CMapOutdoor& rkMap=GetMapOutdoorRef();
#endif

	if (rkMap.IsEnablePortal())
	{
		CCullingManager & rkCullingMgr = CCullingManager::Instance();
		FGetPortalID kGetPortalID(fCenterX, -fCenterY);

		Vector3d aVector3d;
		aVector3d.Set(fCenterX, -fCenterY, fCenterZ);

		Vector3d toTop;
		toTop.Set(0, 0, 25000.0f);

		rkCullingMgr.ForInRay(aVector3d, toTop, &kGetPortalID);

		std::set<int>::iterator itor = kGetPortalID.m_kSet_iPortalID.begin();
		if (!__IsSame(kGetPortalID.m_kSet_iPortalID, m_kSet_iShowingPortalID))
		{
			ClearPortal();
			std::set<int>::iterator itor=kGetPortalID.m_kSet_iPortalID.begin();
			for (; itor!=kGetPortalID.m_kSet_iPortalID.end(); ++itor)
			{
				AddShowingPortalID(*itor);
			}
			RefreshPortal();

			m_kSet_iShowingPortalID = kGetPortalID.m_kSet_iPortalID;
		}
	}
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
	}
	{
		MapLoadingProfiler::CScope kTargetEffectScope(MapLoadingProfiler::METRIC_UPDATE_TARGET_EFFECTS);
#endif
	// Target Effect Process
	{
		std::map<DWORD, DWORD>::iterator itor = m_kMap_dwTargetID_dwChrID.begin();
		for (; itor != m_kMap_dwTargetID_dwChrID.end(); ++itor)
		{
			DWORD dwTargetID = itor->first;
			DWORD dwChrID = itor->second;

			CInstanceBase * pInstance = CPythonCharacterManager::Instance().GetInstancePtr(dwChrID);

			if (!pInstance)
				continue;

			TPixelPosition kPixelPosition;
			pInstance->NEW_GetPixelPosition(&kPixelPosition);

			CreateSpecialEffect(dwTargetID,
								+kPixelPosition.x,
								-kPixelPosition.y,
								+kPixelPosition.z,
								g_strEffectName.c_str());
		}
	}

#ifdef ENABLE_SEARCH_SHOP
	// Shop Search Target Effect Process
	{
		std::map<DWORD, DWORD>::iterator itor = m_kMap_dwTargetID_dwShopSearchChrID.begin();
		for (; itor != m_kMap_dwTargetID_dwShopSearchChrID.end(); ++itor)
		{
			DWORD dwTargetID = itor->first;
			DWORD dwChrID = itor->second;

			CInstanceBase * pInstance = CPythonCharacterManager::Instance().GetInstancePtr(dwChrID);
			if (!pInstance)
				continue;

			TPixelPosition kPixelPosition;
			pInstance->NEW_GetPixelPosition(&kPixelPosition);

			CreateSpecialEffect(dwTargetID,
								+kPixelPosition.x,
								-kPixelPosition.y,
								+kPixelPosition.z,
								g_strEffectShopSearchName.c_str());
		}
	}
#endif

	// Reserve Target Effect
	{
		std::map<DWORD, SReserveTargetEffect>::iterator itor = m_kMap_dwID_kReserveTargetEffect.begin();
		for (; itor != m_kMap_dwID_kReserveTargetEffect.end();)
		{
			DWORD dwID = itor->first;
			SReserveTargetEffect & rReserveTargetEffect = itor->second;

			float ilx = float(rReserveTargetEffect.ilx);
			float ily = float(rReserveTargetEffect.ily);

			float fHeight = rkMap.GetHeight(ilx, ily);
			if (0.0f == fHeight)
			{
				++itor;
				continue;
			}

			CreateSpecialEffect(dwID, ilx, ily, fHeight, g_strEffectName.c_str());

			itor = m_kMap_dwID_kReserveTargetEffect.erase(itor);
		}
	}
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
	}
#endif
}

bool CPythonBackground::__IsSame(std::set<int> & rleft, std::set<int> & rright)
{
	std::set<int>::iterator itor_l;
	std::set<int>::iterator itor_r;

	for (itor_l=rleft.begin(); itor_l!=rleft.end(); ++itor_l)
	{
		if (rright.end() == rright.find(*itor_l))
			return false;
	}

	for (itor_r=rright.begin(); itor_r!=rright.end(); ++itor_r)
	{
		if (rleft.end() == rleft.find(*itor_r))
			return false;
	}

	return true;
}

void CPythonBackground::Render()
{
	if (!IsMapReady())
		return;

	m_SnowEnvironment.Deform();

	CMapOutdoor& rkMap=GetMapOutdoorRef();
	rkMap.Render();
	if (m_bVisibleGuildArea)
		rkMap.RenderMarkedArea();
}

void CPythonBackground::RenderSnow()
{
	m_SnowEnvironment.Render();
}

void CPythonBackground::RenderPCBlocker()
{
	if (!IsMapReady())
		return;

	CMapOutdoor& rkMap=GetMapOutdoorRef();
	rkMap.RenderPCBlocker();
}

void CPythonBackground::RenderCollision()
{
	if (!IsMapReady())
		return;

	CMapOutdoor& rkMap=GetMapOutdoorRef();
	rkMap.RenderCollision();
}

void CPythonBackground::RenderCharacterShadowToTexture()
{
	extern bool GRAPHICS_CAPS_CAN_NOT_DRAW_SHADOW;
	if (GRAPHICS_CAPS_CAN_NOT_DRAW_SHADOW)
		return;

	if (!IsMapReady())
		return;

	CMapOutdoor& rkMap=GetMapOutdoorRef();
	DWORD t1=ELTimer_GetMSec();

#if defined(__BL_SHADOW_RENDER_QUALITY_OPTION__)
	if (m_eShadowTargetLevel == SHADOW_TARGET_GROUND ||
		m_eShadowTargetLevel == SHADOW_TARGET_GROUND_AND_SOLO ||
		m_eShadowTargetLevel == SHADOW_TARGET_ALL)
	{
		D3DXMATRIX matWorld;
		STATEMANAGER.GetTransform(D3DTS_WORLD, &matWorld);

		if (rkMap.BeginRenderCharacterShadowToTexture())
		{
			CPythonCharacterManager& rkChrMgr = CPythonCharacterManager::Instance();

			if (m_eShadowTargetLevel == SHADOW_TARGET_GROUND_AND_SOLO)
				rkChrMgr.RenderShadowMainInstance();
			else if (m_eShadowTargetLevel == SHADOW_TARGET_ALL)
				rkChrMgr.RenderShadowAllInstances();

#ifdef DYNAMIC_TREE
			/* - DYNAMIC_TREE_SHADOWS ------------------------------ */
			/* - DYNAMIC_OBJECT_SHADOWS ---------------------------- */
			STATEMANAGER.SaveRenderState(D3DRS_ZENABLE, FALSE);
			STATEMANAGER.SaveRenderState(D3DRS_ZWRITEENABLE, FALSE);
			STATEMANAGER.SaveRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
			STATEMANAGER.SaveRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
			STATEMANAGER.SaveRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
			/* ----------------------------------------------------- */

			/* - DYNAMIC_OBJECT_SHADOWS ---------------------------- */
			rkMap.RenderObjectShadowsToTexture();
			/* ----------------------------------------------------- */

			/* - DYNAMIC_TREE_SHADOWS ------------------------------ */
			rkMap.RenderTree(Forest_RenderBranches | Forest_RenderLeaves | Forest_RenderFronds | Forest_RenderToShadow);
			/* ----------------------------------------------------- */

			/* - DYNAMIC_TREE_SHADOWS ------------------------------ */
			/* - DYNAMIC_OBJECT_SHADOWS ---------------------------- */
			STATEMANAGER.RestoreRenderState(D3DRS_ZENABLE);
			STATEMANAGER.RestoreRenderState(D3DRS_ZWRITEENABLE);
			STATEMANAGER.RestoreRenderState(D3DRS_ALPHABLENDENABLE);
			STATEMANAGER.RestoreRenderState(D3DRS_SRCBLEND);
			STATEMANAGER.RestoreRenderState(D3DRS_DESTBLEND);
			/* ----------------------------------------------------- */
#endif
		}
		rkMap.EndRenderCharacterShadowToTexture();

		STATEMANAGER.SetTransform(D3DTS_WORLD, &matWorld);
	}
#else
	if (m_eShadowLevel == SHADOW_ALL ||
		m_eShadowLevel == SHADOW_ALL_HIGH ||
		m_eShadowLevel == SHADOW_ALL_MAX ||
		m_eShadowLevel == SHADOW_GROUND_AND_SOLO)
	{
		D3DXMATRIX matWorld;
		STATEMANAGER.GetTransform(D3DTS_WORLD, &matWorld);

		bool canRender=rkMap.BeginRenderCharacterShadowToTexture();
		if (canRender)
		{
			CPythonCharacterManager& rkChrMgr=CPythonCharacterManager::Instance();

			if (m_eShadowLevel == SHADOW_GROUND_AND_SOLO)
				rkChrMgr.RenderShadowMainInstance();
			else
				rkChrMgr.RenderShadowAllInstances();


#ifdef DYNAMIC_TREE
				/* - DYNAMIC_TREE_SHADOWS ------------------------------ */
				/* - DYNAMIC_OBJECT_SHADOWS ---------------------------- */
				STATEMANAGER.SaveRenderState(D3DRS_ZENABLE, FALSE);
				STATEMANAGER.SaveRenderState(D3DRS_ZWRITEENABLE, FALSE);
				STATEMANAGER.SaveRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
				STATEMANAGER.SaveRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
				STATEMANAGER.SaveRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
				/* ----------------------------------------------------- */

				/* - DYNAMIC_OBJECT_SHADOWS ---------------------------- */
				rkMap.RenderObjectShadowsToTexture();
				/* ----------------------------------------------------- */

				/* - DYNAMIC_TREE_SHADOWS ------------------------------ */
				rkMap.RenderTree(Forest_RenderBranches | Forest_RenderLeaves | Forest_RenderFronds | Forest_RenderToShadow);
				/* ----------------------------------------------------- */

				/* - DYNAMIC_TREE_SHADOWS ------------------------------ */
				/* - DYNAMIC_OBJECT_SHADOWS ---------------------------- */
				STATEMANAGER.RestoreRenderState(D3DRS_ZENABLE);
				STATEMANAGER.RestoreRenderState(D3DRS_ZWRITEENABLE);
				STATEMANAGER.RestoreRenderState(D3DRS_ALPHABLENDENABLE);
				STATEMANAGER.RestoreRenderState(D3DRS_SRCBLEND);
				STATEMANAGER.RestoreRenderState(D3DRS_DESTBLEND);
				/* ----------------------------------------------------- */
#endif

		}
		rkMap.EndRenderCharacterShadowToTexture();

		STATEMANAGER.SetTransform(D3DTS_WORLD, &matWorld);
	}
#endif

	DWORD t2=ELTimer_GetMSec();

	m_dwRenderShadowTime=t2-t1;
}

inline float Interpolate(float fStart, float fEnd, float fPercent)
{
	return fStart + (fEnd - fStart) * fPercent;
}
struct CollisionChecker
{
	bool isBlocked;
	CInstanceBase* pInstance;
	CollisionChecker(CInstanceBase* pInstance) : pInstance(pInstance), isBlocked(false) {}
	void operator () (CGraphicObjectInstance* pOpponent)
	{
		if (isBlocked)
			return;

		if (!pOpponent)
			return;

		if (pInstance->IsBlockObject(*pOpponent))
			isBlocked=true;
	}
};

struct CollisionAdjustChecker
{
	bool isBlocked;
	CInstanceBase* pInstance;
	CollisionAdjustChecker(CInstanceBase* pInstance) : pInstance(pInstance), isBlocked(false) {}
	void operator () (CGraphicObjectInstance* pOpponent)
	{
		if (!pOpponent)
			return;

		if (pInstance->AvoidObject(*pOpponent))
			isBlocked=true;
	}
};

bool CPythonBackground::CheckAdvancing(CInstanceBase * pInstance)
{

// Przechodzenie przez ściany bedąc GM.
        if (pInstance->IsPC() && pInstance->IsGameMaster() && pInstance->IsWalking())
            return false;
// Przechodzenie przez ściany bedąc GM.

	if (!IsMapReady())
		return true;

	Vector3d center;
	float radius;
	pInstance->GetGraphicThingInstanceRef().GetBoundingSphere(center,radius);

	CCullingManager & rkCullingMgr = CCullingManager::Instance();

	CollisionAdjustChecker kCollisionAdjustChecker(pInstance);
	rkCullingMgr.ForInRange(center, radius, &kCollisionAdjustChecker);
	if (kCollisionAdjustChecker.isBlocked)
	{
		CollisionChecker kCollisionChecker(pInstance);
		rkCullingMgr.ForInRange(center, radius, &kCollisionChecker);
		if (kCollisionChecker.isBlocked)
		{
			pInstance->BlockMovement();
			return true;
		}
		else
		{
			pInstance->NEW_MoveToDestPixelPositionDirection(pInstance->NEW_GetDstPixelPositionRef());
		}
		return false;
	}
	return false;
}

void CPythonBackground::RenderSky()
{
	if (!IsMapReady())
		return;

	CMapOutdoor& rkMap=GetMapOutdoorRef();
	rkMap.RenderSky();
}

void CPythonBackground::RenderCloud()
{
	if (!IsMapReady())
		return;

	CMapOutdoor& rkMap=GetMapOutdoorRef();
	rkMap.RenderCloud();
}

void CPythonBackground::RenderWater()
{
	if (!IsMapReady())
		return;

	CMapOutdoor& rkMap=GetMapOutdoorRef();
	rkMap.RenderWater();
}

void CPythonBackground::RenderEffect()
{
	if (!IsMapReady())
		return;

	CMapOutdoor& rkMap=GetMapOutdoorRef();
	rkMap.RenderEffect();
}

void CPythonBackground::RenderBeforeLensFlare()
{
	if (!IsMapReady())
		return;

	CMapOutdoor& rkMap=GetMapOutdoorRef();
	rkMap.RenderBeforeLensFlare();
}

void CPythonBackground::RenderAfterLensFlare()
{
	if (!IsMapReady())
		return;

	CMapOutdoor& rkMap=GetMapOutdoorRef();
	rkMap.RenderAfterLensFlare();
}

void CPythonBackground::ClearGuildArea()
{
	if (!IsMapReady())
		return;

	CMapOutdoor& rkMap=GetMapOutdoorRef();
	rkMap.ClearGuildArea();
}

void CPythonBackground::RegisterGuildArea(int isx, int isy, int iex, int iey)
{
	if (!IsMapReady())
		return;

	CMapOutdoor& rkMap=GetMapOutdoorRef();
	rkMap.RegisterGuildArea(isx, isy, iex, iey);
}

void CPythonBackground::SetCharacterDirLight()
{
	if (!IsMapReady())
		return;

	if (!mc_pcurEnvironmentData)
		return;

	STATEMANAGER.SetLight(0, &mc_pcurEnvironmentData->DirLights[ENV_DIRLIGHT_CHARACTER]);
}

void CPythonBackground::SetBackgroundDirLight()
{
	if (!IsMapReady())
		return;
	if (!mc_pcurEnvironmentData)
		return;

	STATEMANAGER.SetLight(0, &mc_pcurEnvironmentData->DirLights[ENV_DIRLIGHT_BACKGROUND]);
}

void CPythonBackground::GlobalPositionToLocalPosition(LONG& rGlobalX, LONG& rGlobalY)
{
	rGlobalX-=m_dwBaseX;
	rGlobalY-=m_dwBaseY;
}

void CPythonBackground::LocalPositionToGlobalPosition(LONG& rLocalX, LONG& rLocalY)
{
	rLocalX+=m_dwBaseX;
	rLocalY+=m_dwBaseY;
}

void CPythonBackground::RegisterDungeonMapName(const char * c_szMapName)
{
	m_kSet_strDungeonMapName.insert(c_szMapName);
}

CPythonBackground::TMapInfo* CPythonBackground::GlobalPositionToMapInfo(DWORD dwGlobalX, DWORD dwGlobalY)
{
	TMapInfoVector::iterator f = std::find_if(m_kVct_kMapInfo.begin(), m_kVct_kMapInfo.end(), FFindWarpMapName(dwGlobalX, dwGlobalY));
	if (f == m_kVct_kMapInfo.end())
		return NULL;

	return &(*f);
}

void CPythonBackground::Warp(DWORD dwX, DWORD dwY)
{
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
	MapLoadingProfiler::Mark("background_warp_begin");
	MapLoadingProfiler::CScope kBackgroundWarpScope(MapLoadingProfiler::METRIC_BACKGROUND_WARP);
#endif
	TMapInfo* pkMapInfo = GlobalPositionToMapInfo(dwX, dwY);
	if (!pkMapInfo)
	{
		TraceError("NOT_FOUND_GLOBAL_POSITION(%d, %d)", dwX, dwY);
		return;
	}

#if defined(__BL_SHADOW_RENDER_QUALITY_OPTION__)
	RefreshShadowTargetLevel();
	RefreshShadowQualityLevel();
#else
	RefreshShadowLevel();
#endif
	TMapInfo & rMapInfo = *pkMapInfo;
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
	MapLoadingProfiler::SetMapName(rMapInfo.m_strName.c_str());
#endif
	assert( (dwX >= rMapInfo.m_dwBaseX) && (dwY >= rMapInfo.m_dwBaseY) );

#ifdef TELEMETRIA_TELEPORT
	TeleportTiming::Mark("map_start");
#endif
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
	MapLoadingProfiler::Mark("map_start");
#endif

	if (!LoadMap(rMapInfo.m_strName, float(dwX - rMapInfo.m_dwBaseX), float(dwY - rMapInfo.m_dwBaseY), 0))
	{
		// LOAD_MAP_ERROR_HANDLING
		PostQuitMessage(0);
		// END_OF_LOAD_MAP_ERROR_HANDLING
		return;
	}

	CPythonMiniMap::Instance().LoadAtlas();

	m_dwBaseX=rMapInfo.m_dwBaseX;
	m_dwBaseY=rMapInfo.m_dwBaseY;

	m_strMapName = rMapInfo.m_strName;

#ifdef TELEMETRIA_TELEPORT
	TeleportTiming::SetToMap(m_strMapName.c_str());
#endif

#ifdef ENABLE_TEXTURE_CHANGER
	__ApplyTextureSetOverride(m_strMapName);
#endif

	SetXMaxTree(m_iXMasTreeGrade);

	if (m_kSet_strDungeonMapName.end() != m_kSet_strDungeonMapName.find(m_strMapName))
	{
		EnableTerrainOnlyForHeight();

		CMapOutdoor& rkMap=GetMapOutdoorRef();
		rkMap.EnablePortal(TRUE);
	}

	m_kSet_iShowingPortalID.clear();
	m_kMap_dwTargetID_dwChrID.clear();
#ifdef ENABLE_SEARCH_SHOP
	m_kMap_dwTargetID_dwShopSearchChrID.clear();
#endif
	m_kMap_dwID_kReserveTargetEffect.clear();

#if defined(__BL_FOG_FIX__)
	bool bFogMode = CPythonSystem::Instance().GetFogMode();

	if (!m_strMapName.compare("metin2_map_defensewave"))
		bFogMode = true;

	SetFogMode(bFogMode);
#endif


#if defined(__BL_ENVIRONMENT_EFFECT_OPTION__)
	if (IsSnowMap(m_strMapName))
	{
		if (GetXMasShowEvent())
		{
			if (GetSnowModeOption())
				EnableSnowEnvironment();
			
			SetSnowTexture(GetSnowTextureModeOption());
		}
	}
	else
	{
		DisableSnowEnvironment();
	}

	if (GetDayMode() != DAY_MODE_LIGHT && GetNightModeOption() && IsBoomMap(m_strMapName))
	{
		RegisterEnvironmentData(DAY_MODE_DARK, "d:/ymir work/environment/moonlight04.msenv");

		const TEnvironmentData* c_pEnvironmenData;
		if (GetEnvironmentData(DAY_MODE_DARK, &c_pEnvironmenData))
			ResetEnvironmentDataPtr(c_pEnvironmenData);
	}
#endif

#ifdef TELEMETRIA_TELEPORT
	TeleportTiming::Mark("map_end");
#endif
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
	MapLoadingProfiler::Mark("map_end");
#endif
}

void CPythonBackground::VisibleGuildArea()
{
	if (!IsMapReady())
		return;

	CMapOutdoor& rkMap=GetMapOutdoorRef();
	rkMap.VisibleMarkedArea();

	m_bVisibleGuildArea = TRUE;
}

void CPythonBackground::DisableGuildArea()
{
	if (!IsMapReady())
		return;

	CMapOutdoor& rkMap=GetMapOutdoorRef();
	rkMap.DisableMarkedArea();

	m_bVisibleGuildArea = FALSE;
}

const char * CPythonBackground::GetWarpMapName()
{
	return m_strMapName.c_str();
}

#ifdef ENABLE_TEXTURE_CHANGER
void CPythonBackground::SetTextureSetOverride(const char * c_szMapName, const char * c_szTextureSetFile)
{
	if (!c_szMapName || !*c_szMapName || !c_szTextureSetFile || !*c_szTextureSetFile)
		return;

	m_mapTextureSetOverride[std::string(c_szMapName)] = std::string(c_szTextureSetFile);
}

void CPythonBackground::ClearTextureSetOverride(const char * c_szMapName)
{
	if (!c_szMapName || !*c_szMapName)
		return;

	m_mapTextureSetOverride.erase(std::string(c_szMapName));
}

void CPythonBackground::ClearAllTextureSetOverrides()
{
	m_mapTextureSetOverride.clear();
}

void CPythonBackground::ReloadCurrentTextureSet()
{
	__ApplyTextureSetOverride(m_strMapName);
}

void CPythonBackground::ReloadCurrentBaseTextureSet(const char * c_szTextureSetDirectory)
{
	if (!m_pkMap || !c_szTextureSetDirectory || !*c_szTextureSetDirectory)
		return;

	GetMapOutdoorRef().ReloadBaseTextureSet(c_szTextureSetDirectory);
}

bool CPythonBackground::__ApplyTextureSetOverride(const std::string & mapName)
{
	if (mapName.empty() || !m_pkMap)
		return false;

	if (CPythonSystem::Instance().GetTerrainTextureStyle() == 1)
		return false;

	std::map<std::string, std::string>::const_iterator it = m_mapTextureSetOverride.find(mapName);
	if (it == m_mapTextureSetOverride.end())
		return false;

	GetMapOutdoorRef().TextureChange(it->second.c_str());
	return true;
}
#endif

void CPythonBackground::ChangeToDay()
{
	m_iDayMode = DAY_MODE_LIGHT;
}

void CPythonBackground::ChangeToNight()
{
	m_iDayMode = DAY_MODE_DARK;
}

void CPythonBackground::EnableSnowEnvironment()
{
	m_SnowEnvironment.Enable();
}

void CPythonBackground::DisableSnowEnvironment()
{
	m_SnowEnvironment.Disable();
}

const D3DXVECTOR3 c_v3TreePos = D3DXVECTOR3(76500.0f, -60900.0f, 20215.0f);

void CPythonBackground::SetXMaxTree(int iGrade)
{
	if (!m_pkMap)
		return;

	assert(iGrade >= 0 && iGrade <= 3);
	m_iXMasTreeGrade = iGrade;

	CMapOutdoor& rkMap=GetMapOutdoorRef();

	if ("map_n_snowm_01" != m_strMapName)
	{
		rkMap.XMasTree_Destroy();
		return;
	}

	if (0 == iGrade)
	{
		rkMap.XMasTree_Destroy();
		return;
	}

	//////////////////////////////////////////////////////////////////////

	iGrade -= 1;
	iGrade = max(iGrade, 0);
	iGrade = min(iGrade, 2);

	static std::string s_strTreeName[3] = {
		"d:/ymir work/tree/christmastree1.spt",
		"d:/ymir work/tree/christmastree2.spt",
		"d:/ymir work/tree/christmastree3.spt"
	};
	static std::string s_strEffectName[3] = {
		"d:/ymir work/effect/etc/christmas_tree/tree_1s.mse",
		"d:/ymir work/effect/etc/christmas_tree/tree_2s.mse",
		"d:/ymir work/effect/etc/christmas_tree/tree_3s.mse",
	};
	rkMap.XMasTree_Set(c_v3TreePos.x, c_v3TreePos.y, c_v3TreePos.z, s_strTreeName[iGrade].c_str(), s_strEffectName[iGrade].c_str());
}

void CPythonBackground::CreateTargetEffect(DWORD dwID, DWORD dwChrVID)
{
	m_kMap_dwTargetID_dwChrID.emplace(dwID, dwChrVID);
}

#ifdef ENABLE_SEARCH_SHOP
void CPythonBackground::CreateTargetEffectShopSearch(DWORD dwID, DWORD dwChrVID)
{
	m_kMap_dwTargetID_dwShopSearchChrID.emplace(dwID, dwChrVID);
}
#endif

void CPythonBackground::CreateTargetEffect(DWORD dwID, long lx, long ly)
{
	if (m_kMap_dwTargetID_dwChrID.end() != m_kMap_dwTargetID_dwChrID.find(dwID))
		return;

	CMapOutdoor& rkMap=GetMapOutdoorRef();

	DWORD dwBaseX;
	DWORD dwBaseY;
	rkMap.GetBaseXY(&dwBaseX, &dwBaseY);

	int ilx = +(lx-int(dwBaseX));
	int ily = -(ly-int(dwBaseY));

	float fHeight = rkMap.GetHeight(float(ilx), float(ily));

	if (0.0f == fHeight)
	{
		SReserveTargetEffect ReserveTargetEffect;
		ReserveTargetEffect.ilx = ilx;
		ReserveTargetEffect.ily = ily;
		m_kMap_dwID_kReserveTargetEffect.emplace(dwID, ReserveTargetEffect);
		return;
	}

	CreateSpecialEffect(dwID, ilx, ily, fHeight, g_strEffectName.c_str());
}

void CPythonBackground::DeleteTargetEffect(DWORD dwID)
{
	if (m_kMap_dwID_kReserveTargetEffect.end() != m_kMap_dwID_kReserveTargetEffect.find(dwID))
	{
		m_kMap_dwID_kReserveTargetEffect.erase(dwID);
	}
	if (m_kMap_dwTargetID_dwChrID.end() != m_kMap_dwTargetID_dwChrID.find(dwID))
	{
		m_kMap_dwTargetID_dwChrID.erase(dwID);
	}
#ifdef ENABLE_SEARCH_SHOP
	if (m_kMap_dwTargetID_dwShopSearchChrID.end() != m_kMap_dwTargetID_dwShopSearchChrID.find(dwID))
	{
		m_kMap_dwTargetID_dwShopSearchChrID.erase(dwID);
	}
#endif

	DeleteSpecialEffect(dwID);
}

void CPythonBackground::CreateSpecialEffect(DWORD dwID, float fx, float fy, float fz, const char * c_szFileName)
{
	CMapOutdoor& rkMap=GetMapOutdoorRef();
	rkMap.SpecialEffect_Create(dwID, fx, fy, fz, c_szFileName);
}

void CPythonBackground::DeleteSpecialEffect(DWORD dwID)
{
	CMapOutdoor& rkMap=GetMapOutdoorRef();
	rkMap.SpecialEffect_Delete(dwID);
}

#if defined(__BL_ENVIRONMENT_EFFECT_OPTION__)
void CPythonBackground::SetXMasShowEvent(bool bMode)
{
	m_bXMasShowEvent = bMode;
}

bool CPythonBackground::GetXMasShowEvent() const
{
	return m_bXMasShowEvent;
}

bool CPythonBackground::IsBoomMap(const std::string& sMapName) const
{
	static const std::vector<std::string> vMapName
	{
		"season1/metin2_map_sungzi_flame_hill_01",
		"season1/metin2_map_sungzi_flame_hill_02",
		"season1/metin2_map_sungzi_flame_hill_03",
		"season1/metin2_map_sungzi_desert_01",
		"season1/metin2_map_sungzi_desert_hill_01",
		"season1/metin2_map_sungzi_desert_hill_02",
		"season1/metin2_map_sungzi_desert_hill_03",
		"season2/metin2_map_empirewar03",
		"metin2_map_devilsCatacomb",
		"metin2_map_Mt_Thunder",
		"metin2_map_n_flame_dungeon_01",
		"metin2_map_n_snow_dungeon_01",
		"metin2_map_spiderdungeon_01",
		"metin2_map_spiderdungeon_02",
		"metin2_map_spiderdungeon_03",
		"metin2_map_deviltower1",
		"metin2_map_dawnmist_dungeon_01",
		"metin2_map_Mt_Th_dungeon_01",
		"metin2_12zi_stage",
		"metin2_map_n_flame_dragon",
		"metin2_map_defensewave",
		"metin2_map_defensewave_port",
		"metin2_map_mists_of_island",
		"metin2_map_miniboss_01",
		"metin2_map_miniboss_02",
		"metin2_map_labyrinth",
		"metin2_map_boss_crack_skipia",
		"metin2_map_boss_crack_flame",
		"metin2_map_boss_crack_snow",
		"metin2_map_boss_crack_dawnmist",
		"metin2_map_boss_awaken_skipia",
		"metin2_map_boss_awaken_flame",
		"metin2_map_boss_awaken_snow",
		"metin2_map_boss_awaken_dawnmist",
		"metin2_map_elemental_01",
		"metin2_map_elemental_02",
		"metin2_map_elemental_03",
		"metin2_map_elemental_04",
		"metin2_map_smhdungeon_01",
		"metin2_map_smhdungeon_02",
		"metin2_map_snake_temple_02",
		"metin2_map_whitedragoncave_01",
		"metin2_map_whitedragoncave_02",
		"metin2_map_whitedragoncave_boss",
		"metin2_map_anglar_dungeon_01",
		"metin2_map_otherworld_01",
		"metin2_map_otherworld_02",
		"metin2_map_otherworld_03",
		"metin2_map_otherworld_04",
		"metin2_map_smhgate_a1",
		"metin2_map_smhgate_b1",
		"metin2_map_smhgate_c1",
		"metin2_map_smhgate_threeway",
		"metin2_map_smhgate_desert",
		"metin2_map_smhgate_flame",
		"metin2_map_smhgate_snow",
		"metin2_map_smhgate_devils",
		"metin2_map_smhgate_dawnmist",
	};

	return std::find(vMapName.begin(), vMapName.end(), sMapName) == vMapName.end();
}

bool CPythonBackground::IsSnowMap(const std::string& sMapName) const
{
	static const std::vector<std::string> vMapName
	{
		"metin2_map_n_flame_01",
		"metin2_map_n_desert_01",
		"season1/metin2_map_sungzi_flame_hill_01",
		"season1/metin2_map_sungzi_flame_hill_02",
		"season1/metin2_map_sungzi_flame_hill_03",
		"season1/metin2_map_sungzi_desert_01",
		"season1/metin2_map_sungzi_desert_hill_01",
		"season1/metin2_map_sungzi_desert_hill_02",
		"season1/metin2_map_sungzi_desert_hill_03",
		"season2/metin2_map_empirewar03",
		"metin2_map_devilsCatacomb",
		"metin2_map_Mt_Thunder",
		"metin2_map_n_flame_dungeon_01",
		"metin2_map_spiderdungeon_01",
		"metin2_map_spiderdungeon_02",
		"metin2_map_spiderdungeon_03",
		"metin2_map_deviltower1",
		"metin2_map_dawnmist_dungeon_01",
		"metin2_map_Mt_Th_dungeon_01",
		"metin2_12zi_stage",
		"metin2_map_n_flame_dragon",
		"metin2_map_defensewave",
		"metin2_map_defensewave_port",
		"metin2_map_mists_of_island",
		"metin2_map_miniboss_01",
		"metin2_map_miniboss_02",
		"metin2_map_labyrinth",
		"metin2_map_boss_crack_skipia",
		"metin2_map_boss_crack_flame",
		"metin2_map_boss_crack_snow",
		"metin2_map_boss_crack_dawnmist",
		"metin2_map_boss_awaken_skipia",
		"metin2_map_boss_awaken_flame",
		"metin2_map_boss_awaken_snow",
		"metin2_map_boss_awaken_dawnmist",
		"metin2_guild_pve",
		"metin2_map_elemental_01",
		"metin2_map_elemental_02",
		"metin2_map_elemental_03",
		"metin2_map_elemental_04",
		"metin2_map_battleroyale",
		"metin2_map_maze_dungeon1",
		"metin2_map_maze_dungeon2",
		"metin2_map_maze_dungeon3",
		"metin2_map_smhdungeon_01",
		"metin2_map_smhdungeon_02",
		"metin2_map_snake_temple_02",
		"metin2_map_whitedragoncave_01",
		"metin2_map_whitedragoncave_02",
		"metin2_map_whitedragoncave_boss",
		"metin2_map_anglar_dungeon_01",
		"metin2_map_otherworld_01",
		"metin2_map_otherworld_02",
		"metin2_map_otherworld_03",
		"metin2_map_otherworld_04",
		"metin2_map_secretdungeon_01",
		"metin2_map_smhgate_a1",
		"metin2_map_smhgate_b1",
		"metin2_map_smhgate_c1",
		"metin2_map_smhgate_threeway",
		"metin2_map_smhgate_desert",
		"metin2_map_smhgate_flame",
		"metin2_map_smhgate_snow",
		"metin2_map_smhgate_devils",
		"metin2_map_smhgate_dawnmist",
	};

	return std::find(vMapName.begin(), vMapName.end(), sMapName) == vMapName.end();
}

void CPythonBackground::SetNightModeOption(bool bMode)
{
	m_bNightMode = bMode;
}

bool CPythonBackground::GetNightModeOption() const
{
	return m_bNightMode;
}

void CPythonBackground::SetSnowModeOption(bool bMode)
{
	m_bSnowMode = bMode;
}

bool CPythonBackground::GetSnowModeOption() const
{
	return m_bSnowMode;
}

void CPythonBackground::SetSnowTextureModeOption(bool bMode)
{
	m_bSnowTextureMode = bMode;
}

bool CPythonBackground::GetSnowTextureModeOption() const
{
	return m_bSnowTextureMode;
}

int CPythonBackground::GetDayMode() const
{
	return m_iDayMode;
}
#endif
