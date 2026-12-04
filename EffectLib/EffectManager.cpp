#include "StdAfx.h"
#include "../eterBase/Random.h"
#include "../eterlib/StateManager.h"
#include "EffectManager.h"



#ifdef ENABLE_EFFECT_TERRAIN_DEFORMATION
CEffectManager::FTerrainHeightQuery CEffectManager::ms_pTerrainHeightQuery = NULL;
CEffectManager::FTerrainRevisionQuery CEffectManager::ms_pTerrainRevisionQuery = NULL;
CEffectManager::FTerrainCellScaleQuery CEffectManager::ms_pTerrainCellScaleQuery = NULL;

void CEffectManager::SetTerrainHeightProvider(FTerrainHeightQuery pHeightQuery, FTerrainRevisionQuery pRevisionQuery, FTerrainCellScaleQuery pCellScaleQuery)
{
	ms_pTerrainHeightQuery = pHeightQuery;
	ms_pTerrainRevisionQuery = pRevisionQuery;
	ms_pTerrainCellScaleQuery = pCellScaleQuery;
}

void CEffectManager::ClearTerrainHeightProvider()
{
	ms_pTerrainHeightQuery = NULL;
	ms_pTerrainRevisionQuery = NULL;
	ms_pTerrainCellScaleQuery = NULL;
}

bool CEffectManager::HasTerrainHeightProvider()
{
	return NULL != ms_pTerrainHeightQuery;
}

bool CEffectManager::QueryTerrainHeight(float fx, float fy, float * pfHeight)
{
	if (!ms_pTerrainHeightQuery)
		return false;

	return ms_pTerrainHeightQuery(fx, fy, pfHeight);
}

DWORD CEffectManager::GetTerrainHeightProviderRevision()
{
	if (!ms_pTerrainRevisionQuery)
		return 0;

	return ms_pTerrainRevisionQuery();
}

float CEffectManager::GetTerrainHeightProviderCellScale()
{
	if (!ms_pTerrainCellScaleQuery)
		return 200.0f;

	const float fCellScale = ms_pTerrainCellScaleQuery();
	return fCellScale > 1.0f ? fCellScale : 200.0f;
}
#endif

#ifdef ENABLE_EFFECT_LIMIT
static const float EFFECT_CULL_DISTANCE_RENDER = 25000.0f;
static const float EFFECT_CULL_DISTANCE_FAR = 40000.0f;
static const float EFFECT_CULL_DISTANCE_MID = 25000.0f;
static const int EFFECT_FRAME_SKIP_FAR = 8;
static const int EFFECT_FRAME_SKIP_MID = 4;
#endif

void CEffectManager::GetInfo(std::string* pstInfo)
{
	char szInfo[256];

	sprintf(szInfo, "Effect: Inst - ED %d, EI %d Pool - PSI %d, MI %d, LI %d, PI %d, EI %d, ED %d, PSD %d, EM %d, LD %d",
		m_kEftDataMap.size(),
		m_kEftInstMap.size(),
		CParticleSystemInstance::ms_kPool.GetCapacity(),
		CEffectMeshInstance::ms_kPool.GetCapacity(),
		CLightInstance::ms_kPool.GetCapacity(),
		CParticleInstance::ms_kPool.GetCapacity(),
		//CRayParticleInstance::ms_kPool.GetCapacity(),
		CEffectInstance::ms_kPool.GetCapacity(),
		CEffectData::ms_kPool.GetCapacity(),
		CParticleSystemData::ms_kPool.GetCapacity(),
		CEffectMeshScript::ms_kPool.GetCapacity(),
		CLightData::ms_kPool.GetCapacity()
	);
	pstInfo->append(szInfo);
}

void CEffectManager::UpdateSound()
{
	for (TEffectInstanceMap::iterator itor = m_kEftInstMap.begin(); itor != m_kEftInstMap.end(); ++itor)
	{
		CEffectInstance * pEffectInstance = itor->second;

		pEffectInstance->UpdateSound();
	}
}

bool CEffectManager::IsAliveEffect(DWORD dwInstanceIndex)
{
	TEffectInstanceMap::iterator f = m_kEftInstMap.find(dwInstanceIndex);
	if (m_kEftInstMap.end()==f)
		return false;

	return f->second->isAlive() ? true : false;
}

void CEffectManager::Update()
{
#ifdef ENABLE_EFFECT_LIMIT
	++ms_dwUpdateFrameCounter;
#endif

	for (TEffectInstanceMap::iterator itor = m_kEftInstMap.begin(); itor != m_kEftInstMap.end();)
	{
		CEffectInstance * pEffectInstance = itor->second;

#ifdef ENABLE_EFFECT_LIMIT
		bool bShouldUpdate = true;
		{
			const D3DXMATRIX& c_rmatGlobal = pEffectInstance->GetGlobalMatrix();
			D3DXVECTOR3 v3Pos(c_rmatGlobal._41, c_rmatGlobal._42, c_rmatGlobal._43);
			const float fDist = GetDistanceFromPlayer(v3Pos);
			pEffectInstance->m_fCachedDistFromPlayer = fDist;

			if (fDist > EFFECT_CULL_DISTANCE_FAR)
			{
				if ((ms_dwUpdateFrameCounter % EFFECT_FRAME_SKIP_FAR) != (itor->first % EFFECT_FRAME_SKIP_FAR))
					bShouldUpdate = false;
			}
			else if (fDist > EFFECT_CULL_DISTANCE_MID)
			{
				if ((ms_dwUpdateFrameCounter % EFFECT_FRAME_SKIP_MID) != (itor->first % EFFECT_FRAME_SKIP_MID))
					bShouldUpdate = false;
			}
		}

		if (bShouldUpdate)
#endif
			pEffectInstance->Update(/*fElapsedTime*/);

		if (!pEffectInstance->isAlive())
		{
			if (m_pSelectedEffectInstance == pEffectInstance)
				m_pSelectedEffectInstance = NULL;

			itor = m_kEftInstMap.erase(itor);

			CEffectInstance::Delete(pEffectInstance);
#ifdef ENABLE_EFFECT_LIMIT
			DecreaseActiveEffectCount();
#endif
		}
		else
		{
			++itor;
		}
	}
}

struct CEffectManager_LessEffectInstancePtrRenderOrder
{
	bool operator() (CEffectInstance* pkLeft, CEffectInstance* pkRight)
	{
		return pkLeft->LessRenderOrder(pkRight);
	}
};

struct CEffectManager_FEffectInstanceRender
{
	inline void operator () (CEffectInstance * pkEftInst)
	{

		pkEftInst->Render();
	}
};

void CEffectManager::Render()
{
	STATEMANAGER.SetTexture(0, NULL);
	STATEMANAGER.SetTexture(1, NULL);

#ifdef ENABLE_EFFECT_RENDER_OPTIMIZATION
	m_kVct_pkEftInstVisible.clear();

	if (m_kEftInstMap.empty())
		return;

	m_kVct_pkEftInstVisible.reserve(m_kEftInstMap.size());

	TEffectInstanceMap::iterator itor;
	for (itor = m_kEftInstMap.begin(); itor != m_kEftInstMap.end(); ++itor)
	{
		CEffectInstance * pEffectInstance = itor->second;
		if (!pEffectInstance->isShow())
			continue;

#ifdef ENABLE_EFFECT_LIMIT
		if (pEffectInstance->m_fCachedDistFromPlayer > EFFECT_CULL_DISTANCE_RENDER)
			continue;
#endif

		m_kVct_pkEftInstVisible.push_back(pEffectInstance);
	}

	if (m_kVct_pkEftInstVisible.empty())
		return;

	if (!m_isDisableSortRendering)
		std::sort(m_kVct_pkEftInstVisible.begin(), m_kVct_pkEftInstVisible.end(), CEffectManager_LessEffectInstancePtrRenderOrder());

#ifdef DIRECTX9
	STATEMANAGER.SaveSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_ANISOTROPIC);
	STATEMANAGER.SaveSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_ANISOTROPIC);
#else
	STATEMANAGER.SaveTextureStageState(0, D3DTSS_MINFILTER, D3DTEXF_NONE);
	STATEMANAGER.SaveTextureStageState(0, D3DTSS_MAGFILTER, D3DTEXF_NONE);
#endif
	STATEMANAGER.SaveRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
	STATEMANAGER.SaveRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
	STATEMANAGER.SaveRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
	STATEMANAGER.SaveRenderState(D3DRS_ALPHATESTENABLE, FALSE);
	STATEMANAGER.SaveRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
	STATEMANAGER.SaveRenderState(D3DRS_ZWRITEENABLE, FALSE);

	STATEMANAGER.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TFACTOR);
	STATEMANAGER.SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TEXTURE);
	STATEMANAGER.SetTextureStageState(0, D3DTSS_COLOROP,   D3DTOP_MODULATE);
	STATEMANAGER.SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TFACTOR);
	STATEMANAGER.SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_TEXTURE);
	STATEMANAGER.SetTextureStageState(0, D3DTSS_ALPHAOP,   D3DTOP_MODULATE);
#ifdef DIRECTX9
	STATEMANAGER.SaveFVF(D3DFVF_XYZ | D3DFVF_TEX1);
#else
	STATEMANAGER.SetVertexShader(D3DFVF_XYZ | D3DFVF_TEX1);
#endif

	for (DWORD i = 0; i < m_kVct_pkEftInstVisible.size(); ++i)
	{
#ifdef DIRECTX9
		STATEMANAGER.SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_ANISOTROPIC);
		STATEMANAGER.SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_ANISOTROPIC);
#else
		STATEMANAGER.SetTextureStageState(0, D3DTSS_MINFILTER, D3DTEXF_NONE);
		STATEMANAGER.SetTextureStageState(0, D3DTSS_MAGFILTER, D3DTEXF_NONE);
#endif
		STATEMANAGER.SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
		STATEMANAGER.SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
		STATEMANAGER.SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
		STATEMANAGER.SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
		STATEMANAGER.SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
		STATEMANAGER.SetRenderState(D3DRS_ZWRITEENABLE, FALSE);

		STATEMANAGER.SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TFACTOR);
		STATEMANAGER.SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TEXTURE);
		STATEMANAGER.SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
		STATEMANAGER.SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TFACTOR);
		STATEMANAGER.SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_TEXTURE);
		STATEMANAGER.SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
#ifdef DIRECTX9
		STATEMANAGER.SetFVF(D3DFVF_XYZ | D3DFVF_TEX1);
#else
		STATEMANAGER.SetVertexShader(D3DFVF_XYZ | D3DFVF_TEX1);
#endif

		m_kVct_pkEftInstVisible[i]->RenderElements();
	}

#ifdef DIRECTX9
	STATEMANAGER.RestoreFVF();
	STATEMANAGER.RestoreSamplerState(0, D3DSAMP_MINFILTER);
	STATEMANAGER.RestoreSamplerState(0, D3DSAMP_MAGFILTER);
#else
	STATEMANAGER.RestoreTextureStageState(0, D3DTSS_MINFILTER);
	STATEMANAGER.RestoreTextureStageState(0, D3DTSS_MAGFILTER);
#endif
	STATEMANAGER.RestoreRenderState(D3DRS_ALPHABLENDENABLE);
	STATEMANAGER.RestoreRenderState(D3DRS_SRCBLEND);
	STATEMANAGER.RestoreRenderState(D3DRS_DESTBLEND);
	STATEMANAGER.RestoreRenderState(D3DRS_ALPHATESTENABLE);
	STATEMANAGER.RestoreRenderState(D3DRS_CULLMODE);
	STATEMANAGER.RestoreRenderState(D3DRS_ZWRITEENABLE);
#else
	if (m_isDisableSortRendering)
	{
		for (TEffectInstanceMap::iterator itor = m_kEftInstMap.begin(); itor != m_kEftInstMap.end();)
		{
			CEffectInstance * pEffectInstance = itor->second;

#ifdef ENABLE_EFFECT_LIMIT
			if (pEffectInstance->m_fCachedDistFromPlayer <= EFFECT_CULL_DISTANCE_RENDER)
#endif
			pEffectInstance->Render();
			++itor;
		}
	}
	else
	{
		static std::vector<CEffectInstance*> s_kVct_pkEftInstSort;
		s_kVct_pkEftInstSort.clear();

		TEffectInstanceMap& rkMap_pkEftInstSrc=m_kEftInstMap;
		TEffectInstanceMap::iterator i;
		for (i=rkMap_pkEftInstSrc.begin(); i!=rkMap_pkEftInstSrc.end(); ++i)
		{
#ifdef ENABLE_EFFECT_LIMIT
			if (i->second->m_fCachedDistFromPlayer > EFFECT_CULL_DISTANCE_RENDER)
				continue;
#endif
			s_kVct_pkEftInstSort.emplace_back(i->second);
		}

		std::sort(s_kVct_pkEftInstSort.begin(), s_kVct_pkEftInstSort.end(), CEffectManager_LessEffectInstancePtrRenderOrder());
		std::for_each(s_kVct_pkEftInstSort.begin(), s_kVct_pkEftInstSort.end(), CEffectManager_FEffectInstanceRender());
	}
#endif
}

BOOL CEffectManager::RegisterEffect(const char * c_szFileName,bool isExistDelete,bool isNeedCache)
{
	std::string strFileName;
	StringPath(c_szFileName, strFileName);
	DWORD dwCRC = GetCaseCRC32(strFileName.c_str(), strFileName.length());
	(void)isNeedCache;

	TEffectDataMap::iterator itor = m_kEftDataMap.find(dwCRC);
	if (m_kEftDataMap.end() != itor)
	{
		if (isExistDelete)
		{
			CEffectData* pkEftData=itor->second;
			CEffectData::Delete(pkEftData);
			m_kEftDataMap.erase(itor);
		}
		else
		{
			//TraceError("CEffectManager::RegisterEffect - m_kEftDataMap.find [%s] Already Exist", c_szFileName);
			return TRUE;
		}
	}

	CEffectData * pkEftData = CEffectData::New();
	if (!pkEftData)
		return FALSE;

	if (!pkEftData->LoadScript(c_szFileName))
	{
		TraceError("CEffectManager::RegisterEffect - LoadScript(%s) Error", c_szFileName);
		CEffectData::Delete(pkEftData);
		return FALSE;
	}

	m_kEftDataMap.emplace(dwCRC, pkEftData);

	return TRUE;
}
BOOL CEffectManager::RegisterEffect2(const char * c_szFileName, DWORD* pdwRetCRC, bool isNeedCache)
{
	std::string strFileName;
	StringPath(c_szFileName, strFileName);
	DWORD dwCRC = GetCaseCRC32(strFileName.c_str(), strFileName.length());
	*pdwRetCRC=dwCRC;

	return RegisterEffect(c_szFileName,false,isNeedCache);
}

int CEffectManager::CreateEffect(const char * c_szFileName, const D3DXVECTOR3 & c_rv3Position, const D3DXVECTOR3 & c_rv3Rotation, int iPriority)
{
	std::string strFileName;
	StringPath(c_szFileName, strFileName); //@fixme030
	DWORD dwID = GetCaseCRC32(strFileName.c_str(), strFileName.size());
	return CreateEffect(dwID, c_rv3Position, c_rv3Rotation, iPriority);
}

int CEffectManager::CreateEffect(DWORD dwID, const D3DXVECTOR3 & c_rv3Position, const D3DXVECTOR3 & c_rv3Rotation, int iPriority)
{
#ifdef ENABLE_EFFECT_LIMIT
	if (!CanCreateEffect(c_rv3Position, iPriority))
		return -1;
#endif

	int iInstanceIndex = GetEmptyIndex();

	CreateEffectInstance(iInstanceIndex, dwID, iPriority);
	if (!SelectEffectInstance(iInstanceIndex))
		return -1;

	D3DXMATRIX mat;
	D3DXMatrixRotationYawPitchRoll(&mat,D3DXToRadian(c_rv3Rotation.x),D3DXToRadian(c_rv3Rotation.y),D3DXToRadian(c_rv3Rotation.z));
	mat._41 = c_rv3Position.x;
	mat._42 = c_rv3Position.y;
	mat._43 = c_rv3Position.z;
	SetEffectInstanceGlobalMatrix(mat);

	return iInstanceIndex;
}

void CEffectManager::CreateEffectInstance(DWORD dwInstanceIndex, DWORD dwID, int iPriority)
{
	if (!dwID)
		return;

#ifdef ENABLE_EFFECT_LIMIT
	if (m_kEftInstMap.find(dwInstanceIndex) == m_kEftInstMap.end() && !__CanCreateEffect(iPriority))
		return;
#endif

	CEffectData * pEffect;
	if (!GetEffectData(dwID, &pEffect))
	{
		Tracef("CEffectManager::CreateEffectInstance - NO DATA :%d\n", dwID);
		return;
	}

	CEffectInstance * pEffectInstance = CEffectInstance::New();
	if (!pEffectInstance)
		return;
	pEffectInstance->SetEffectDataPointer(pEffect);
	if (!pEffectInstance->isAlive())
	{
		CEffectInstance::Delete(pEffectInstance);
		return;
	}

	TEffectInstanceMap::iterator itor = m_kEftInstMap.find(dwInstanceIndex);
	if (itor != m_kEftInstMap.end())
	{
		if (m_pSelectedEffectInstance == itor->second)
			m_pSelectedEffectInstance = NULL;

		CEffectInstance::Delete(itor->second);
		m_kEftInstMap.erase(itor);
#ifdef ENABLE_EFFECT_LIMIT
		DecreaseActiveEffectCount();
#endif
	}

	m_kEftInstMap.emplace(dwInstanceIndex, pEffectInstance);
#ifdef ENABLE_EFFECT_LIMIT
	IncreaseActiveEffectCount();
#endif
}

bool CEffectManager::DestroyEffectInstance(DWORD dwInstanceIndex)
{
	TEffectInstanceMap::iterator itor = m_kEftInstMap.find(dwInstanceIndex);

	if (itor == m_kEftInstMap.end())
		return false;

	CEffectInstance * pEffectInstance = itor->second;

	m_kEftInstMap.erase(itor);

	if (m_pSelectedEffectInstance == pEffectInstance)
		m_pSelectedEffectInstance = NULL;

	CEffectInstance::Delete(pEffectInstance);
#ifdef ENABLE_EFFECT_LIMIT
	DecreaseActiveEffectCount();
#endif

	return true;
}

void CEffectManager::DeactiveEffectInstance(DWORD dwInstanceIndex)
{
	TEffectInstanceMap::iterator itor = m_kEftInstMap.find(dwInstanceIndex);

	if (itor == m_kEftInstMap.end())
		return;

	CEffectInstance * pEffectInstance = itor->second;
	pEffectInstance->SetDeactive();
}

void CEffectManager::CreateUnsafeEffectInstance(DWORD dwEffectDataID, CEffectInstance ** ppEffectInstance)
{
	if (!ppEffectInstance)
		return;

	*ppEffectInstance = NULL;

	CEffectData * pEffect{nullptr}; //@fixme030
	if (!GetEffectData(dwEffectDataID, &pEffect))
	{
		Tracef("CEffectManager::CreateUnsafeEffectInstance - NO DATA :%d\n", dwEffectDataID);
		return;
	}

	CEffectInstance* pkEftInstNew=CEffectInstance::New();
	if (!pkEftInstNew)
		return;
	pkEftInstNew->SetEffectDataPointer(pEffect);

	*ppEffectInstance = pkEftInstNew;
}

bool CEffectManager::DestroyUnsafeEffectInstance(CEffectInstance * pEffectInstance)
{
	if (!pEffectInstance)
		return false;

	CEffectInstance::Delete(pEffectInstance);

	return true;
}

int CEffectManager::GetRenderingEffectCount()
{
	return CEffectInstance::GetRenderingEffectCount();
}

BOOL CEffectManager::SelectEffectInstance(DWORD dwInstanceIndex)
{
	TEffectInstanceMap::iterator itor = m_kEftInstMap.find(dwInstanceIndex);

	m_pSelectedEffectInstance = NULL;

	if (m_kEftInstMap.end() == itor)
		return FALSE;

	m_pSelectedEffectInstance = itor->second;

	return TRUE;
}

void CEffectManager::SetEffectTextures(DWORD dwID,std::vector<string> textures)
{
	CEffectData * pEffectData;
	if (!GetEffectData(dwID, &pEffectData))
	{
		Tracef("CEffectManager::SetEffectTextures - NO DATA :%d\n", dwID);
		return;
	}

	DWORD dwParticleCount = pEffectData->GetParticleCount();
	DWORD dwTextureCount = textures.size();
	if (dwTextureCount > dwParticleCount)
		dwTextureCount = dwParticleCount;

	for(DWORD i = 0; i < dwTextureCount; i++)
	{
		CParticleSystemData * pParticle = pEffectData->GetParticlePointer(i);
		pParticle->ChangeTexture(textures.at(i).c_str());
	}
}

void CEffectManager::SetEffectInstancePosition(const D3DXVECTOR3 & c_rv3Position)
{
	if (!m_pSelectedEffectInstance)
	{
//		assert(!"Instance to use is not yet set!");
		return;
	}

	m_pSelectedEffectInstance->SetPosition(c_rv3Position);
}

void CEffectManager::SetEffectInstanceRotation(const D3DXVECTOR3 & c_rv3Rotation)
{
	if (!m_pSelectedEffectInstance)
	{
//		assert(!"Instance to use is not yet set!");
		return;
	}

	m_pSelectedEffectInstance->SetRotation(c_rv3Rotation.x,c_rv3Rotation.y,c_rv3Rotation.z);
}

void CEffectManager::SetEffectInstanceGlobalMatrix(const D3DXMATRIX & c_rmatGlobal)
{
	if (!m_pSelectedEffectInstance)
		return;

	m_pSelectedEffectInstance->SetGlobalMatrix(c_rmatGlobal);
}

void CEffectManager::ShowEffect()
{
	if (!m_pSelectedEffectInstance)
		return;

	m_pSelectedEffectInstance->Show();
}

void CEffectManager::HideEffect()
{
	if (!m_pSelectedEffectInstance)
		return;

	m_pSelectedEffectInstance->Hide();
}

#ifdef __ENABLE_STEALTH_FIX__
void CEffectManager::ApplyAlwaysHidden()
{
	if (!m_pSelectedEffectInstance)
		return;
	m_pSelectedEffectInstance->ApplyAlwaysHidden();
}

void CEffectManager::ReleaseAlwaysHidden()
{
	if (!m_pSelectedEffectInstance)
		return;
	m_pSelectedEffectInstance->ReleaseAlwaysHidden();
}
#endif

bool CEffectManager::GetEffectData(DWORD dwID, CEffectData ** ppEffect)
{
	TEffectDataMap::iterator itor = m_kEftDataMap.find(dwID);

	if (itor == m_kEftDataMap.end())
		return false;

	*ppEffect = itor->second;

	return true;
}

bool CEffectManager::GetEffectData(DWORD dwID, const CEffectData ** c_ppEffect)
{
	TEffectDataMap::iterator itor = m_kEftDataMap.find(dwID);

	if (itor == m_kEftDataMap.end())
		return false;

	*c_ppEffect = itor->second;

	return true;
}

DWORD CEffectManager::GetRandomEffect()
{
	int iIndex = random() % m_kEftDataMap.size();

	TEffectDataMap::iterator itor = m_kEftDataMap.begin();
	for (int i = 0; i < iIndex; ++i, ++itor);

	return itor->first;
}

int CEffectManager::GetEmptyIndex()
{
	static int iMaxIndex=1;

	if (iMaxIndex>2100000000)
		iMaxIndex = 1;

	int iNextIndex = iMaxIndex++;
	while(m_kEftInstMap.find(iNextIndex) != m_kEftInstMap.end())
		iNextIndex++;

	return iNextIndex;
}

void CEffectManager::DeleteAllInstances()
{
	__DestroyEffectInstanceMap();
}

void CEffectManager::__DestroyEffectInstanceMap()
{
	m_pSelectedEffectInstance = NULL;

	for (TEffectInstanceMap::iterator i = m_kEftInstMap.begin(); i != m_kEftInstMap.end(); ++i)
	{
		CEffectInstance * pkEftInst = i->second;
		CEffectInstance::Delete(pkEftInst);
	}

	m_kEftInstMap.clear();
#ifdef ENABLE_EFFECT_LIMIT
	ms_iActiveEffectCount = 0;
#endif

#ifdef ENABLE_EFFECT_RENDER_OPTIMIZATION
	m_kVct_pkEftInstVisible.clear();
#endif
}

void CEffectManager::__DestroyEffectDataMap()
{
	for (TEffectDataMap::iterator i = m_kEftDataMap.begin(); i != m_kEftDataMap.end(); ++i)
	{
		CEffectData * pData = i->second;
		CEffectData::Delete(pData);
	}

	m_kEftDataMap.clear();
}

void CEffectManager::Destroy()
{
	__DestroyEffectInstanceMap();
	__DestroyEffectDataMap();

	__Initialize();
}

void CEffectManager::__Initialize()
{
	m_pSelectedEffectInstance = NULL;
	m_isDisableSortRendering = false;
#ifdef ENABLE_EFFECT_RENDER_OPTIMIZATION
	m_kVct_pkEftInstVisible.clear();
#endif
}

CEffectManager::CEffectManager()
{
	__Initialize();
}

CEffectManager::~CEffectManager()
{
	Destroy();
}

#ifdef ENABLE_EFFECT_LIMIT
int CEffectManager::ms_iEffectLimit = EFFECT_LIMIT_DEFAULT;
int CEffectManager::ms_iActiveEffectCount = 0;
D3DXVECTOR3 CEffectManager::ms_v3PlayerPosition(0.0f, 0.0f, 0.0f);
DWORD CEffectManager::ms_dwUpdateFrameCounter = 0;

float CEffectManager::GetDistanceFromPlayer(const D3DXVECTOR3& v3Pos)
{
	D3DXVECTOR3 v3Diff = v3Pos - ms_v3PlayerPosition;
	return D3DXVec3Length(&v3Diff);
}

int CEffectManager::__GetEffectLimitForPriority(int iPriority)
{
	int iReservePercent;
	switch (iPriority)
	{
		case EFFECT_PRIORITY_CRITICAL:
			iReservePercent = 0;
			break;

		case EFFECT_PRIORITY_IMPORTANT:
			iReservePercent = EFFECT_LIMIT_CRITICAL_RESERVE_PERCENT;
			break;

		case EFFECT_PRIORITY_NORMAL:
		default:
			iReservePercent = EFFECT_LIMIT_IMPORTANT_RESERVE_PERCENT;
			break;
	}

	if (iReservePercent < 0)
		iReservePercent = 0;
	else if (iReservePercent > 100)
		iReservePercent = 100;

	long long llPriorityLimit = static_cast<long long>(ms_iEffectLimit) * (100 - iReservePercent) / 100;
	if (llPriorityLimit < 1)
		llPriorityLimit = 1;
	else if (llPriorityLimit > ms_iEffectLimit)
		llPriorityLimit = ms_iEffectLimit;

	return static_cast<int>(llPriorityLimit);
}

bool CEffectManager::__CanCreateEffect(int iPriority)
{
	if (ms_iEffectLimit <= 0)
		return true;

	return ms_iActiveEffectCount < __GetEffectLimitForPriority(iPriority);
}

bool CEffectManager::CanCreateEffect(const D3DXVECTOR3& v3Pos, int iPriority)
{
	if (ms_iEffectLimit <= 0)
		return true;

	if (!__CanCreateEffect(iPriority))
		return false;

	if (iPriority != EFFECT_PRIORITY_IMPORTANT &&
		iPriority != EFFECT_PRIORITY_CRITICAL &&
		ms_iActiveEffectCount >= static_cast<int>(static_cast<long long>(ms_iEffectLimit) * 8 / 10) &&
		GetDistanceFromPlayer(v3Pos) > EFFECT_LIMIT_DISTANCE_DEFAULT)
		return false;

	return true;
}
#endif

// just for map effect
//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec
