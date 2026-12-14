#include "stdafx.h"
#include "pythoncharactermanager.h"
#include "PythonBackground.h"
#include "PythonNonPlayer.h"
#include "AbstractPlayer.h"
#include "packet.h"

#include "../eterLib/Camera.h"
#include "../eterLib/GrpScreen.h"

#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING) && defined(ENABLE_TEST_BENCHMARK)
#include "../EterLib/ResourceManager.h"
#endif

#ifdef ENABLE_EFFECT_LIMIT
#include "../EffectLib/EffectManager.h"
#endif

#ifdef ENABLE_GPU_SKINNING
#include "../EterGrnLib/ModelShader.h"
#endif

int CPythonCharacterManager::ms_iCulledCount = 0;
int CPythonCharacterManager::ms_iRenderedCount = 0;
#ifdef ENABLE_FRUSTUM_CULLING
int CPythonCharacterManager::ms_iTotalCount = 0;
#endif

#ifdef ENABLE_CHAR_RENDER_LIMIT
int CPythonCharacterManager::ms_iRenderLimit = CHAR_RENDER_LIMIT_DEFAULT;
int CPythonCharacterManager::ms_iSkippedByLimit = 0;
const float CPythonCharacterManager::kDeadActorMaxDistance = 3000.0f;
const size_t CPythonCharacterManager::kDeadActorMaxRender = 32;
#endif

#ifdef ENABLE_RENDER_MODE_GROUPING
int CPythonCharacterManager::ms_iRenderModeNormal = 0;
int CPythonCharacterManager::ms_iRenderModeBlend = 0;
int CPythonCharacterManager::ms_iRenderModeAdd = 0;
int CPythonCharacterManager::ms_iRenderModeModulate = 0;
#endif

#ifdef ENABLE_UPDATE_CULLING
int CPythonCharacterManager::ms_iUpdateSkipped = 0;
int CPythonCharacterManager::ms_iUpdateFull = 0;
int CPythonCharacterManager::ms_iUpdateReduced = 0;
#endif
#if defined(ENABLE_UPDATE_CULLING) || defined(ENABLE_DEFORM_CULLING) || defined(ENABLE_ANIMATION_LOD) || defined(ENABLE_SHADOW_RENDER_LIMIT)
DWORD CPythonCharacterManager::ms_dwFrameCounter = 0;
#endif

#ifdef ENABLE_DEFORM_CULLING
int CPythonCharacterManager::ms_iDeformSkipped = 0;
int CPythonCharacterManager::ms_iDeformRendered = 0;
#endif

#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING) && defined(ENABLE_TEST_BENCHMARK)
DWORD CPythonCharacterManager::ms_dwBenchmarkAliveCount = 0;
DWORD CPythonCharacterManager::ms_dwBenchmarkFrustumCulledCount = 0;
DWORD CPythonCharacterManager::ms_dwBenchmarkSortInputCount = 0;
DWORD CPythonCharacterManager::ms_dwBenchmarkRenderedCount = 0;
DWORD CPythonCharacterManager::ms_dwBenchmarkSortTimeMicroseconds = 0;
DWORD CPythonCharacterManager::ms_dwBenchmarkFrustumTestTimeMicroseconds = 0;
DWORD CPythonCharacterManager::ms_dwBenchmarkRenderListTotalTimeMicroseconds = 0;

static DWORD GetCharacterBenchmarkTimeMicroseconds(unsigned __int64 ullStart, unsigned __int64 ullEnd)
{
	if (ullEnd < ullStart)
		return 0;

	const unsigned __int64 ullElapsed = CResourceManager::GetPerformanceTimeMicroseconds(ullStart, ullEnd);
	return ullElapsed > 0xFFFFFFFFULL ? 0xFFFFFFFFUL : (DWORD)ullElapsed;
}
#endif

void CPythonCharacterManager::ResetCullingStats()
{
	ms_iCulledCount = 0;
	ms_iRenderedCount = 0;
#ifdef ENABLE_FRUSTUM_CULLING
	ms_iTotalCount = 0;
#endif
#ifdef ENABLE_CHAR_RENDER_LIMIT
	ms_iSkippedByLimit = 0;
#endif
#ifdef ENABLE_RENDER_MODE_GROUPING
	ms_iRenderModeNormal = 0;
	ms_iRenderModeBlend = 0;
	ms_iRenderModeAdd = 0;
	ms_iRenderModeModulate = 0;
#endif
}

///////////////////////////////////////////////////////////////////////////////////////////////////
// Frame Process

int CHAR_STAGE_VIEW_BOUND = 200*100;

struct FCharacterManagerCharacterInstanceUpdate
{
	inline void operator () (const std::pair<DWORD,CInstanceBase *>& cr_Pair)
	{
		cr_Pair.second->Update();
	}
};

void CPythonCharacterManager::AdjustCollisionWithOtherObjects(CActorInstance* pInst )
{
	if( !pInst->IsPC() )
		return;

	CPythonCharacterManager& rkChrMgr=CPythonCharacterManager::Instance();
	for(CPythonCharacterManager::CharacterIterator i = rkChrMgr.CharacterInstanceBegin(); i!=rkChrMgr.CharacterInstanceEnd();++i)
	{
		CInstanceBase*  pkInstEach=*i;
		CActorInstance* rkActorEach=pkInstEach->GetGraphicThingInstancePtr();

		if (rkActorEach==pInst)
			continue;

		if( rkActorEach->IsPC() || rkActorEach->IsNPC() || rkActorEach->IsEnemy() )
			continue;

		if(pInst->TestPhysicsBlendingCollision(*rkActorEach) )
		{
			TPixelPosition curPos;
			pInst->GetPixelPosition(&curPos);
			pInst->SetBlendingPosition(curPos);
			//Tracef("!!!!!! Collision Adjusted\n");
			break;
		}
	}
}

void CPythonCharacterManager::EnableSortRendering(bool isEnable)
{
}

void CPythonCharacterManager::InsertPVPKey(DWORD dwVIDSrc, DWORD dwVIDDst)
{
	CInstanceBase::InsertPVPKey(dwVIDSrc, dwVIDDst);

	CInstanceBase* pkInstSrc=GetInstancePtr(dwVIDSrc);
	if (pkInstSrc)
		pkInstSrc->RefreshTextTail();

	CInstanceBase* pkInstDst=GetInstancePtr(dwVIDDst);
	if (pkInstDst)
		pkInstDst->RefreshTextTail();
}

void CPythonCharacterManager::RemovePVPKey(DWORD dwVIDSrc, DWORD dwVIDDst)
{
	CInstanceBase::RemovePVPKey(dwVIDSrc, dwVIDDst);

	CInstanceBase* pkInstSrc=GetInstancePtr(dwVIDSrc);
	if (pkInstSrc)
		pkInstSrc->RefreshTextTail();

	CInstanceBase* pkInstDst=GetInstancePtr(dwVIDDst);
	if (pkInstDst)
		pkInstDst->RefreshTextTail();
}

void CPythonCharacterManager::ChangeGVG(DWORD dwSrcGuildID, DWORD dwDstGuildID)
{
	TCharacterInstanceMap::iterator itor;
	for (itor = m_kAliveInstMap.begin(); itor != m_kAliveInstMap.end(); itor++)
	{
		CInstanceBase * pInstance = itor->second;

		DWORD dwInstanceGuildID = pInstance->GetGuildID();
		if (dwSrcGuildID == dwInstanceGuildID || dwDstGuildID == dwInstanceGuildID)
		{
			pInstance->RefreshTextTail();
		}
	}
}

#ifdef ENABLE_AREA_OPTIMIZATION
void CPythonCharacterManager::RefreshAllCharacterHeights()
{
	const float fNudgeEpsilon = 0.01f;
	CPythonBackground& rkBg = CPythonBackground::Instance();
	for (auto itor = m_kAliveInstMap.begin(); itor != m_kAliveInstMap.end(); ++itor)
	{
		CInstanceBase* pInstance = itor->second;
		TPixelPosition kPPos;
		pInstance->NEW_GetPixelPosition(&kPPos);
		kPPos.z = rkBg.GetHeight(kPPos.x, kPPos.y);
		pInstance->NEW_SetPixelPosition(kPPos);
		kPPos.x += fNudgeEpsilon;
		pInstance->NEW_SetPixelPosition(kPPos);
		kPPos.x -= fNudgeEpsilon;
		pInstance->NEW_SetPixelPosition(kPPos);
	}
}
#endif

void CPythonCharacterManager::ClearMainInstance()
{
	m_pkInstMain=NULL;
}

bool CPythonCharacterManager::SetMainInstance(DWORD dwVID)
{
	m_pkInstMain=GetInstancePtr(dwVID);

	if (!m_pkInstMain)
		return false;

	return true;
}

CInstanceBase* CPythonCharacterManager::GetMainInstancePtr()
{
	return m_pkInstMain;
}

void CPythonCharacterManager::GetInfo(std::string* pstInfo)
{
	pstInfo->append("Actor: ");

	CInstanceBase::GetInfo(pstInfo);

	char szInfo[256];
	sprintf(szInfo, "Container - Live %d, Dead %d", m_kAliveInstMap.size(), m_kDeadInstList.size());
	pstInfo->append(szInfo);
}

bool CPythonCharacterManager::IsCacheMode()
{
	static bool s_isOldCacheMode=false;

	bool isCacheMode=s_isOldCacheMode;
	if (s_isOldCacheMode)
	{
		if (m_kAliveInstMap.size()<30)
			isCacheMode=false;
	}
	else
	{
		if (m_kAliveInstMap.size()>40)
			isCacheMode=true;
	}
	s_isOldCacheMode=isCacheMode;

	return isCacheMode;
}

void CPythonCharacterManager::Update()
{
#ifdef __PERFORMANCE_CHECKER__
	DWORD t1=timeGetTime();
#endif
	CInstanceBase::ResetPerformanceCounter();


	CInstanceBase* pkInstMain=GetMainInstancePtr();
#ifdef __PERFORMANCE_CHECKER__
	DWORD t2=timeGetTime();
	DWORD dwDeadInstCount=0;
	DWORD dwForceVisibleInstCount=0;
#endif

#if defined(ENABLE_UPDATE_CULLING) || defined(ENABLE_DEFORM_CULLING) || defined(ENABLE_ANIMATION_LOD) || defined(ENABLE_SHADOW_RENDER_LIMIT)
	++ms_dwFrameCounter;
#endif
#ifdef ENABLE_UPDATE_CULLING
	ms_iUpdateSkipped = 0;
	ms_iUpdateFull = 0;
	ms_iUpdateReduced = 0;
#endif

	TCharacterInstanceMap::iterator i=m_kAliveInstMap.begin();
	while (m_kAliveInstMap.end()!=i)
	{
		TCharacterInstanceMap::iterator c=i++;

		CInstanceBase* pkInstEach=c->second;
		float fDistance = 0.0f;
		if (pkInstMain && pkInstEach != pkInstMain)
		{
			fDistance = pkInstEach->NEW_GetDistanceFromDestInstance(*pkInstMain);
			pkInstEach->m_fCachedDistanceFromMain = fDistance;
#if defined(ENABLE_UPDATE_CULLING) || defined(ENABLE_DEFORM_CULLING) || defined(ENABLE_ANIMATION_LOD) || defined(ENABLE_SHADOW_RENDER_LIMIT)
			pkInstEach->m_dwCachedDistanceFrame = ms_dwFrameCounter;
#endif
		}

		pkInstEach->Update();

#if defined(ENABLE_UPDATE_CULLING) || defined(ENABLE_DEFORM_CULLING)
		CActorInstance& rkActorBlend = pkInstEach->GetGraphicThingInstanceRef();
		if (rkActorBlend.IsAlphaBlendOverdue())
			rkActorBlend.CompleteAlphaBlend();
#endif

		if (pkInstMain)
		{
#ifdef __PERFORMANCE_CHECKER__
			if (pkInstEach->IsForceVisible())
			{
				dwForceVisibleInstCount++;
				continue;
			}
#endif

			if ((int)fDistance > CHAR_STAGE_VIEW_BOUND + 10)
			{
				__DeleteBlendOutInstance(pkInstEach);
				m_kAliveInstMap.erase(c);
#ifdef __PERFORMANCE_CHECKER__
				dwDeadInstCount++;
#endif
			}
		}
	}
#ifdef __PERFORMANCE_CHECKER__
	DWORD t3=timeGetTime();
#endif
	UpdateTransform();
#ifdef __PERFORMANCE_CHECKER__
	DWORD t4=timeGetTime();
#endif

	UpdateDeleting();
#ifdef __PERFORMANCE_CHECKER__
	DWORD t5=timeGetTime();
#endif

	__NEW_Pick();
#ifdef __PERFORMANCE_CHECKER__
	DWORD t6=timeGetTime();
#endif

#ifdef __PERFORMANCE_CHECKER__
	{
		static FILE* fp=fopen("perf_chrmgr_update.txt", "w");

		if (t6-t1>1)
		{
			fprintf(fp, "CU.Total %d (Time %d, Alive %d, Dead %d)\n",
				t6-t1, ELTimer_GetMSec(),
				m_kAliveInstMap.size(),
				m_kDeadInstList.size());
			fprintf(fp, "CU.Counter %d\n", t2-t1);
			fprintf(fp, "CU.ForEach %d\n", t3-t2);
			fprintf(fp, "CU.Trans %d\n", t4-t3);
			fprintf(fp, "CU.Del %d\n", t5-t4);
			fprintf(fp, "CU.Pick %d\n", t6-t5);
			fprintf(fp, "CU.AI %d\n", m_kAliveInstMap.size());
			fprintf(fp, "CU.DI %d\n", dwDeadInstCount);
			fprintf(fp, "CU.FVI %d\n", dwForceVisibleInstCount);
			fprintf(fp, "-------------------------------- \n");
			fflush(fp);
		}
	}
#endif
}

void CPythonCharacterManager::ShowPointEffect(DWORD ePoint, DWORD dwVID)
{
	CInstanceBase * pkInstSel = (dwVID == 0xffffffff) ? GetMainInstancePtr() : GetInstancePtr(dwVID);

	if (!pkInstSel)
		return;

	switch (ePoint)
	{
		case POINT_LEVEL:
			pkInstSel->LevelUp();
			break;
		case POINT_LEVEL_STEP:
			pkInstSel->SkillUp();
			break;
	}
}

bool CPythonCharacterManager::RegisterPointEffect(DWORD ePoint, const char* c_szFileName)
{
	if (ePoint>=POINT_MAX_NUM)
		return false;

	CEffectManager& rkEftMgr=CEffectManager::Instance();
	rkEftMgr.RegisterEffect2(c_szFileName, &m_adwPointEffect[ePoint]);

	return true;
}

void CPythonCharacterManager::UpdateTransform()
{
#ifdef __PERFORMANCE_CHECKER__
	DWORD t1=timeGetTime();
	DWORD t2=timeGetTime();
#endif

	CInstanceBase * pMainInstance = GetMainInstancePtr();
	if (pMainInstance)
	{
		CPythonBackground& rkBG=CPythonBackground::Instance();
		for (TCharacterInstanceMap::iterator i = m_kAliveInstMap.begin(); i != m_kAliveInstMap.end(); ++i)
		{
			CInstanceBase * pSrcInstance = i->second;

			pSrcInstance->CheckAdvancing();

			if (pSrcInstance->IsPushing())
				rkBG.CheckAdvancing(pSrcInstance);
		}
#ifdef __PERFORMANCE_CHECKER__
		t2=timeGetTime();
#endif

#ifdef __MOVIE_MODE__
		if (!m_pkInstMain->IsMovieMode())
		{
			rkBG.CheckAdvancing(m_pkInstMain);
		}
#else
		rkBG.CheckAdvancing(m_pkInstMain);
#endif
	}

#ifdef __PERFORMANCE_CHECKER__
	DWORD t3=timeGetTime();
#endif

	{
		for (TCharacterInstanceMap::iterator itor = m_kAliveInstMap.begin(); itor != m_kAliveInstMap.end(); ++itor)
		{
			CInstanceBase * pInstance = itor->second;
			bool bUpdateLODLevel = true;

#ifdef ENABLE_UPDATE_CULLING
			if (pMainInstance && pInstance != pMainInstance)
			{
				const float fDistance = pInstance->m_dwCachedDistanceFrame == ms_dwFrameCounter
					? pInstance->m_fCachedDistanceFromMain
					: pInstance->NEW_GetDistanceFromDestInstance(*pMainInstance);
				const DWORD dwVID = pInstance->GetVirtualID();

				if (fDistance > UPDATE_CULLING_DISTANCE_FAR)
				{
					if ((ms_dwFrameCounter % UPDATE_CULLING_FRAME_SKIP_FAR) != (dwVID % UPDATE_CULLING_FRAME_SKIP_FAR))
					{
						bUpdateLODLevel = false;
						++ms_iUpdateSkipped;
					}
					else
					{
						++ms_iUpdateReduced;
					}
				}
				else if (fDistance > UPDATE_CULLING_DISTANCE_MID)
				{
					if ((ms_dwFrameCounter % UPDATE_CULLING_FRAME_SKIP_MID) != (dwVID % UPDATE_CULLING_FRAME_SKIP_MID))
					{
						bUpdateLODLevel = false;
						++ms_iUpdateSkipped;
					}
					else
					{
						++ms_iUpdateReduced;
					}
				}
				else
				{
					++ms_iUpdateFull;
				}
			}
			else
			{
				++ms_iUpdateFull;
			}
#endif

			pInstance->Transform(bUpdateLODLevel);
		}
	}

#ifdef __PERFORMANCE_CHECKER__
	DWORD t4=timeGetTime();
#endif

#ifdef __PERFORMANCE_CHECKER__
	{
		static FILE* fp=fopen("perf_chrmgr_updatetransform.txt", "w");

		if (t4-t1>5)
		{
			fprintf(fp, "CUT.Total %d (Time %f, Alive %d, Dead %d)\n",
				t4-t1, ELTimer_GetMSec()/1000.0f,
				m_kAliveInstMap.size(),
				m_kDeadInstList.size());
			fprintf(fp, "CUT.ChkAdvInst %d\n", t2-t1);
			fprintf(fp, "CUT.ChkAdvBG %d\n", t3-t2);
			fprintf(fp, "CUT.Trans %d\n", t4-t3);

			fprintf(fp, "-------------------------------- \n");
			fflush(fp);
		}

		fflush(fp);
	}
#endif
}
void CPythonCharacterManager::UpdateDeleting()
{
	TCharacterInstanceList::iterator itor = m_kDeadInstList.begin();
	for (; itor != m_kDeadInstList.end();)
	{
		CInstanceBase * pInstance = *itor;

		if (pInstance->UpdateDeleting())
		{
			++itor;
		}
		else
		{
			CInstanceBase::Delete(pInstance);
			itor = m_kDeadInstList.erase(itor);
		}
	}
}

struct FCharacterManagerCharacterInstanceDeform
{
	inline void operator () (const std::pair<DWORD,CInstanceBase *>& cr_Pair)
	{
		cr_Pair.second->Deform();
		//pInstance->Update();
	}
};
struct FCharacterManagerCharacterInstanceListDeform
{
	inline void operator () (CInstanceBase * pInstance)
	{
		pInstance->Deform();
	}
};

void CPythonCharacterManager::Deform()
{
#ifdef ENABLE_DEFORM_CULLING
	ms_iDeformSkipped = 0;
	ms_iDeformRendered = 0;

	CInstanceBase* pkInstMain = GetMainInstancePtr();
	for (TCharacterInstanceMap::iterator itor = m_kAliveInstMap.begin(); itor != m_kAliveInstMap.end(); ++itor)
	{
		CInstanceBase* pkInst = itor->second;

		if (pkInst == pkInstMain)
		{
			pkInst->Deform();
			++ms_iDeformRendered;
			continue;
		}

		if (pkInstMain)
		{
			float fDistance = pkInst->m_dwCachedDistanceFrame == ms_dwFrameCounter
				? pkInst->m_fCachedDistanceFromMain
				: pkInst->NEW_GetDistanceFromDestInstance(*pkInstMain);

			if (fDistance > UPDATE_CULLING_DISTANCE_FAR)
			{
				++ms_iDeformSkipped;
				continue;
			}

#ifdef ENABLE_ANIMATION_LOD
			DWORD dwVID = pkInst->GetVirtualID();
			if (fDistance > ANIMATION_LOD_DISTANCE_MID)
			{
				if ((ms_dwFrameCounter % ANIMATION_LOD_SKIP_FRAMES_FAR) != (dwVID % ANIMATION_LOD_SKIP_FRAMES_FAR))
				{
					++ms_iDeformSkipped;
					continue;
				}
			}
			else if (fDistance > ANIMATION_LOD_DISTANCE_HIGH)
			{
				if ((ms_dwFrameCounter % ANIMATION_LOD_SKIP_FRAMES_MID) != (dwVID % ANIMATION_LOD_SKIP_FRAMES_MID))
				{
					++ms_iDeformSkipped;
					continue;
				}
			}
#endif
		}

		pkInst->Deform();
		++ms_iDeformRendered;
	}

	std::for_each(m_kDeadInstList.begin(), m_kDeadInstList.end(), FCharacterManagerCharacterInstanceListDeform());
#else
	std::for_each(m_kAliveInstMap.begin(), m_kAliveInstMap.end(), FCharacterManagerCharacterInstanceDeform());
	std::for_each(m_kDeadInstList.begin(), m_kDeadInstList.end(), FCharacterManagerCharacterInstanceListDeform());
#endif
}

bool CPythonCharacterManager::OLD_GetPickedInstanceVID(DWORD* pdwPickedActorID)
{
	if (!m_pkInstPick)
		return false;

	*pdwPickedActorID=m_pkInstPick->GetVirtualID();
	return true;
}

CInstanceBase * CPythonCharacterManager::OLD_GetPickedInstancePtr()
{
	return m_pkInstPick;
}

D3DXVECTOR2 & CPythonCharacterManager::OLD_GetPickedInstPosReference()
{
	return m_v2PickedInstProjPos;
}

bool CPythonCharacterManager::IsRegisteredVID(DWORD dwVID)
{
	if (m_kAliveInstMap.end()==m_kAliveInstMap.find(dwVID))
		return false;

	return true;
}

bool CPythonCharacterManager::IsAliveVID(DWORD dwVID)
{
	return m_kAliveInstMap.find(dwVID)!=m_kAliveInstMap.end();
}

bool CPythonCharacterManager::IsDeadVID(DWORD dwVID)
{
	for (TCharacterInstanceList::iterator f=m_kDeadInstList.begin(); f!=m_kDeadInstList.end(); ++f)
	{
		if ((*f)->GetVirtualID()==dwVID)
			return true;
	}

	return false;
}

struct LessCharacterInstancePtrRenderOrder
{
#if defined(ENABLE_REDUCE_OVERDRAW_PERFORMANCE) || defined(ENABLE_CHAR_RENDER_LIMIT)
	LessCharacterInstancePtrRenderOrder()
		: m_bUseCameraDistance(false),
		  m_bSortAlphaBackToFront(false)
	{
	}

	bool m_bUseCameraDistance;
	bool m_bSortAlphaBackToFront;
	D3DXVECTOR3 v3CameraPosition;
#endif

	bool operator() (CInstanceBase* pkLeft, CInstanceBase* pkRight)
	{
#if defined(ENABLE_REDUCE_OVERDRAW_PERFORMANCE) || defined(ENABLE_CHAR_RENDER_LIMIT)
		if (m_bUseCameraDistance)
		{
			D3DXVECTOR3 v3Left, v3Right;
			pkLeft->NEW_GetPixelPosition(&v3Left);
			pkRight->NEW_GetPixelPosition(&v3Right);

			v3Left.y *= -1.0f;
			v3Right.y *= -1.0f;

			const D3DXVECTOR3 v3LeftDiff = v3Left - v3CameraPosition;
			const D3DXVECTOR3 v3RightDiff = v3Right - v3CameraPosition;
			const float fLeftDistance = D3DXVec3Dot(&v3LeftDiff, &v3LeftDiff);
			const float fRightDistance = D3DXVec3Dot(&v3RightDiff, &v3RightDiff);

			if (m_bSortAlphaBackToFront)
			{
				const bool bLeftAlpha = pkLeft->GetGraphicThingInstanceRef().GetAlphaValue() < 1.0f;
				const bool bRightAlpha = pkRight->GetGraphicThingInstanceRef().GetAlphaValue() < 1.0f;

				if (bLeftAlpha != bRightAlpha)
					return !bLeftAlpha;

				if (bLeftAlpha)
				{
					if (fLeftDistance > fRightDistance)
						return true;
					if (fLeftDistance < fRightDistance)
						return false;
				}
				else
				{
					if (fLeftDistance < fRightDistance)
						return true;
					if (fLeftDistance > fRightDistance)
						return false;
				}

				return pkLeft->LessRenderOrder(pkRight);
			}

			return fLeftDistance < fRightDistance;
		}
#endif

		return pkLeft->LessRenderOrder(pkRight);
	}
};

struct FCharacterManagerCharacterInstanceRender
{
	inline void operator () (const std::pair<DWORD,CInstanceBase *>& cr_Pair)
	{
		cr_Pair.second->Render();
		cr_Pair.second->RenderTrace();
	}
};
struct FCharacterInstanceRender
{
	inline void operator () (CInstanceBase * pInstance)
	{

		pInstance->Render();
	}
};
struct FCharacterInstanceRenderTrace
{
	inline void operator () (CInstanceBase * pInstance)
	{

		pInstance->RenderTrace();
	}
};

void CPythonCharacterManager::__RenderSortedAliveActorList()
{
	ResetCullingStats();

#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING) && defined(ENABLE_TEST_BENCHMARK)
	ms_dwBenchmarkAliveCount = (DWORD)m_kAliveInstMap.size();
	ms_dwBenchmarkFrustumCulledCount = 0;
	ms_dwBenchmarkSortInputCount = 0;
	ms_dwBenchmarkRenderedCount = 0;
	ms_dwBenchmarkSortTimeMicroseconds = 0;
	ms_dwBenchmarkFrustumTestTimeMicroseconds = 0;
	ms_dwBenchmarkRenderListTotalTimeMicroseconds = 0;
	const bool bBenchmarkProfilingEnabled = CResourceManager::Instance().IsPerformanceProfilingEnabled();
	const unsigned __int64 ullRenderListStart = bBenchmarkProfilingEnabled ? CResourceManager::GetPerformanceCounter() : 0;
#endif

	CInstanceBase* pkInstMain = GetMainInstancePtr();
	if (pkInstMain)
	{
#ifdef ENABLE_EFFECT_LIMIT
		const D3DXVECTOR3& v3PlayerPos = pkInstMain->GetGraphicThingInstanceRef().GetPosition();
		CEffectManager::SetMainPlayerPosition(v3PlayerPos);
#endif
	}

	static std::vector<CInstanceBase*> s_kVct_pkInstAliveSort;
	s_kVct_pkInstAliveSort.clear();

#if defined(ENABLE_REDUCE_OVERDRAW_PERFORMANCE) || defined(ENABLE_CHAR_RENDER_LIMIT)
	CCamera* pCamera = CCameraManager::Instance().GetCurrentCamera();
#ifdef ENABLE_REDUCE_OVERDRAW_PERFORMANCE
	if (!pCamera)
	{
#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING) && defined(ENABLE_TEST_BENCHMARK)
		if (bBenchmarkProfilingEnabled)
			ms_dwBenchmarkRenderListTotalTimeMicroseconds = GetCharacterBenchmarkTimeMicroseconds(ullRenderListStart, CResourceManager::GetPerformanceCounter());
#endif
		return;
	}
#endif
#endif

	TCharacterInstanceMap& rkMap_pkInstAlive=m_kAliveInstMap;
	TCharacterInstanceMap::iterator i;
#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING) && defined(ENABLE_TEST_BENCHMARK) && defined(ENABLE_EARLY_CHARACTER_FRUSTUM_CULLING) && defined(ENABLE_FRUSTUM_CULLING)
	const unsigned __int64 ullFrustumTestStart = bBenchmarkProfilingEnabled ? CResourceManager::GetPerformanceCounter() : 0;
	bool bFrustumTestExecuted = false;
#endif
	for (i=rkMap_pkInstAlive.begin(); i!=rkMap_pkInstAlive.end(); ++i)
	{
		CInstanceBase* pInstance = i->second;
#if defined(ENABLE_EARLY_CHARACTER_FRUSTUM_CULLING) && defined(ENABLE_FRUSTUM_CULLING)
		if (pkInstMain)
		{
			#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING) && defined(ENABLE_TEST_BENCHMARK)
			bFrustumTestExecuted = true;
			#endif
			++ms_iTotalCount;

			D3DXVECTOR3 v3Center;
			float fRadius = 0.0f;
			if (pInstance->GetGraphicThingInstanceRef().GetBoundingSphere(v3Center, fRadius) &&
				CScreen::GetFrustum().ViewVolumeTest(Vector3d(v3Center.x, v3Center.y, v3Center.z), fRadius) == VS_OUTSIDE)
			{
				++ms_iCulledCount;
				continue;
			}
		}
#endif
		s_kVct_pkInstAliveSort.push_back(pInstance);
	}
#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING) && defined(ENABLE_TEST_BENCHMARK) && defined(ENABLE_EARLY_CHARACTER_FRUSTUM_CULLING) && defined(ENABLE_FRUSTUM_CULLING)
	if (bBenchmarkProfilingEnabled && bFrustumTestExecuted)
		ms_dwBenchmarkFrustumTestTimeMicroseconds = GetCharacterBenchmarkTimeMicroseconds(ullFrustumTestStart, CResourceManager::GetPerformanceCounter());
#endif

#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING) && defined(ENABLE_TEST_BENCHMARK)
	ms_dwBenchmarkSortInputCount = (DWORD)s_kVct_pkInstAliveSort.size();
	const unsigned __int64 ullSortStart = bBenchmarkProfilingEnabled ? CResourceManager::GetPerformanceCounter() : 0;
#endif

#if defined(ENABLE_REDUCE_OVERDRAW_PERFORMANCE) || defined(ENABLE_CHAR_RENDER_LIMIT)
	if (pCamera)
	{
		LessCharacterInstancePtrRenderOrder fSortFunc;
#ifdef ENABLE_CHAR_RENDER_LIMIT
		fSortFunc.m_bUseCameraDistance = ms_iRenderLimit > 0;
#endif
#ifdef ENABLE_REDUCE_OVERDRAW_PERFORMANCE
		fSortFunc.m_bUseCameraDistance = true;
		fSortFunc.m_bSortAlphaBackToFront = true;
#endif
		fSortFunc.v3CameraPosition = pCamera->GetEye();
		std::sort(s_kVct_pkInstAliveSort.begin(), s_kVct_pkInstAliveSort.end(), fSortFunc);
	}
	else
	{
		std::sort(s_kVct_pkInstAliveSort.begin(), s_kVct_pkInstAliveSort.end(), LessCharacterInstancePtrRenderOrder());
	}
#else
	std::sort(s_kVct_pkInstAliveSort.begin(), s_kVct_pkInstAliveSort.end(), LessCharacterInstancePtrRenderOrder());
#endif

#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING) && defined(ENABLE_TEST_BENCHMARK)
	if (bBenchmarkProfilingEnabled)
		ms_dwBenchmarkSortTimeMicroseconds = GetCharacterBenchmarkTimeMicroseconds(ullSortStart, CResourceManager::GetPerformanceCounter());
#endif

#ifdef ENABLE_RENDER_MODE_GROUPING
	static std::vector<CInstanceBase*> s_kVct_pkInstNormal;
	static std::vector<CInstanceBase*> s_kVct_pkInstBlend;
	static std::vector<CInstanceBase*> s_kVct_pkInstAdd;
	static std::vector<CInstanceBase*> s_kVct_pkInstModulate;
	s_kVct_pkInstNormal.clear();
	s_kVct_pkInstBlend.clear();
	s_kVct_pkInstAdd.clear();
	s_kVct_pkInstModulate.clear();
#endif

#ifdef ENABLE_CHAR_RENDER_LIMIT
	int iLimitedRenderCount = 0;
#endif

#ifdef ENABLE_GPU_SKINNING
	MODELSHADER.BeginBatch();
#endif

	for (std::vector<CInstanceBase*>::iterator it = s_kVct_pkInstAliveSort.begin(); it != s_kVct_pkInstAliveSort.end(); ++it)
	{
		CInstanceBase* pInstance = *it;

#ifdef ENABLE_CHAR_RENDER_LIMIT
		const bool bIsImportant = (pInstance == pkInstMain) || pInstance->IsPC();
		if (!bIsImportant && ms_iRenderLimit > 0 && iLimitedRenderCount >= ms_iRenderLimit)
		{
			++ms_iSkippedByLimit;
			continue;
		}
#endif

#if defined(ENABLE_FRUSTUM_CULLING) && !defined(ENABLE_EARLY_CHARACTER_FRUSTUM_CULLING)
		if (pkInstMain)
		{
			++ms_iTotalCount;

			D3DXVECTOR3 v3Center;
			float fRadius = 0.0f;
			if (pInstance->GetGraphicThingInstanceRef().GetBoundingSphere(v3Center, fRadius) &&
				CScreen::GetFrustum().ViewVolumeTest(Vector3d(v3Center.x, v3Center.y, v3Center.z), fRadius) == VS_OUTSIDE)
			{
				++ms_iCulledCount;
				continue;
			}
		}
#endif

		++ms_iRenderedCount;
#ifdef ENABLE_CHAR_RENDER_LIMIT
		if (!bIsImportant)
			++iLimitedRenderCount;
#endif

#ifdef ENABLE_RENDER_MODE_GROUPING
		switch (pInstance->GetGraphicThingInstanceRef().GetRenderMode())
		{
			case CActorInstance::RENDER_MODE_BLEND:
				s_kVct_pkInstBlend.push_back(pInstance);
				break;
			case CActorInstance::RENDER_MODE_ADD:
				s_kVct_pkInstAdd.push_back(pInstance);
				break;
			case CActorInstance::RENDER_MODE_MODULATE:
				s_kVct_pkInstModulate.push_back(pInstance);
				break;
			default:
				s_kVct_pkInstNormal.push_back(pInstance);
				break;
		}
#else
		pInstance->Render();
		pInstance->RenderTrace();
#endif
	}
#ifdef ENABLE_RENDER_MODE_GROUPING
	for (std::vector<CInstanceBase*>::iterator it = s_kVct_pkInstNormal.begin(); it != s_kVct_pkInstNormal.end(); ++it)
	{
		(*it)->Render();
		(*it)->RenderTrace();
	}
	for (std::vector<CInstanceBase*>::iterator it = s_kVct_pkInstBlend.begin(); it != s_kVct_pkInstBlend.end(); ++it)
	{
		(*it)->Render();
		(*it)->RenderTrace();
	}
	for (std::vector<CInstanceBase*>::iterator it = s_kVct_pkInstAdd.begin(); it != s_kVct_pkInstAdd.end(); ++it)
	{
		(*it)->Render();
		(*it)->RenderTrace();
	}
	for (std::vector<CInstanceBase*>::iterator it = s_kVct_pkInstModulate.begin(); it != s_kVct_pkInstModulate.end(); ++it)
	{
		(*it)->Render();
		(*it)->RenderTrace();
	}

	ms_iRenderModeNormal = (int)s_kVct_pkInstNormal.size();
	ms_iRenderModeBlend = (int)s_kVct_pkInstBlend.size();
	ms_iRenderModeAdd = (int)s_kVct_pkInstAdd.size();
	ms_iRenderModeModulate = (int)s_kVct_pkInstModulate.size();
#endif

#ifdef ENABLE_GPU_SKINNING
	MODELSHADER.EndBatch();
#endif

#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING) && defined(ENABLE_TEST_BENCHMARK)
	ms_dwBenchmarkFrustumCulledCount = ms_iCulledCount > 0 ? (DWORD)ms_iCulledCount : 0;
	ms_dwBenchmarkRenderedCount = ms_iRenderedCount > 0 ? (DWORD)ms_iRenderedCount : 0;
	if (bBenchmarkProfilingEnabled)
		ms_dwBenchmarkRenderListTotalTimeMicroseconds = GetCharacterBenchmarkTimeMicroseconds(ullRenderListStart, CResourceManager::GetPerformanceCounter());
#endif
}

void CPythonCharacterManager::__RenderSortedDeadActorList()
{
	static std::vector<CInstanceBase*> s_kVct_pkInstDeadSort;
	s_kVct_pkInstDeadSort.clear();

#if defined(ENABLE_REDUCE_OVERDRAW_PERFORMANCE) || defined(ENABLE_CHAR_RENDER_LIMIT)
	CCamera* pCamera = CCameraManager::Instance().GetCurrentCamera();
#ifdef ENABLE_REDUCE_OVERDRAW_PERFORMANCE
	if (!pCamera)
		return;
#endif
#endif

	TCharacterInstanceList& rkLst_pkInstDead=m_kDeadInstList;
	TCharacterInstanceList::iterator i;
#ifdef ENABLE_CHAR_RENDER_LIMIT
	if (pCamera)
	{
		const D3DXVECTOR3 v3Eye = pCamera->GetEye();
		const float fMaxSq = kDeadActorMaxDistance * kDeadActorMaxDistance;
		for (i=rkLst_pkInstDead.begin(); i!=rkLst_pkInstDead.end(); ++i)
		{
			const D3DXVECTOR3& v3Pos = (*i)->GetGraphicThingInstanceRef().GetPosition();
			const float fDx = v3Pos.x - v3Eye.x;
			const float fDy = v3Pos.y - v3Eye.y;
			const float fDz = v3Pos.z - v3Eye.z;
			if ((fDx * fDx + fDy * fDy + fDz * fDz) <= fMaxSq)
				s_kVct_pkInstDeadSort.push_back(*i);
		}

		if (s_kVct_pkInstDeadSort.size() > kDeadActorMaxRender)
		{
			LessCharacterInstancePtrRenderOrder fDistanceSort;
			fDistanceSort.m_bUseCameraDistance = true;
			fDistanceSort.v3CameraPosition = v3Eye;
			std::partial_sort(s_kVct_pkInstDeadSort.begin(),
				s_kVct_pkInstDeadSort.begin() + kDeadActorMaxRender,
				s_kVct_pkInstDeadSort.end(),
				fDistanceSort);
			s_kVct_pkInstDeadSort.resize(kDeadActorMaxRender);
		}
	}
	else
#endif
	{
	for (i=rkLst_pkInstDead.begin(); i!=rkLst_pkInstDead.end(); ++i)
		s_kVct_pkInstDeadSort.push_back(*i);
	}

#ifdef ENABLE_REDUCE_OVERDRAW_PERFORMANCE
	LessCharacterInstancePtrRenderOrder fSortFunc;
	fSortFunc.m_bUseCameraDistance = true;
	fSortFunc.m_bSortAlphaBackToFront = true;
	fSortFunc.v3CameraPosition = pCamera->GetEye();
	std::sort(s_kVct_pkInstDeadSort.begin(), s_kVct_pkInstDeadSort.end(), fSortFunc);
#else
	std::sort(s_kVct_pkInstDeadSort.begin(), s_kVct_pkInstDeadSort.end(), LessCharacterInstancePtrRenderOrder());
#endif
	std::for_each(s_kVct_pkInstDeadSort.begin(), s_kVct_pkInstDeadSort.end(), FCharacterInstanceRender());
}

void CPythonCharacterManager::Render()
{
	ResetCullingStats();



	STATEMANAGER.SetTexture(0, NULL);
	STATEMANAGER.SetTextureStageState(0, D3DTSS_COLORARG1,	D3DTA_TEXTURE);
	STATEMANAGER.SetTextureStageState(0, D3DTSS_COLORARG2,	D3DTA_CURRENT);
	STATEMANAGER.SetTextureStageState(0, D3DTSS_COLOROP,	D3DTOP_MODULATE);
	STATEMANAGER.SetTextureStageState(0, D3DTSS_ALPHAARG1,	D3DTA_TEXTURE);
	STATEMANAGER.SetTextureStageState(0, D3DTSS_ALPHAOP,	D3DTOP_SELECTARG1);

	STATEMANAGER.SetTexture(1, NULL);
	STATEMANAGER.SetTextureStageState(1, D3DTSS_COLOROP,	D3DTOP_DISABLE);
	STATEMANAGER.SetTextureStageState(1, D3DTSS_ALPHAOP,	D3DTOP_DISABLE);

	__RenderSortedAliveActorList();
	__RenderSortedDeadActorList();

	CInstanceBase * pkPickedInst = OLD_GetPickedInstancePtr();
	if (pkPickedInst)
	{
		const D3DXVECTOR3 & c_rv3Position = pkPickedInst->GetGraphicThingInstanceRef().GetPosition();
		CPythonGraphic::Instance().ProjectPosition(c_rv3Position.x, c_rv3Position.y, c_rv3Position.z, &m_v2PickedInstProjPos.x, &m_v2PickedInstProjPos.y);
	}
}

void CPythonCharacterManager::RenderShadowMainInstance()
{
	CInstanceBase* pkInstMain=GetMainInstancePtr();
	if (pkInstMain)
		pkInstMain->RenderToShadowMap();
}

struct FCharacterManagerCharacterInstanceRenderToShadowMap
{
	inline void operator () (const std::pair<DWORD,CInstanceBase *>& cr_Pair)
	{
		cr_Pair.second->RenderToShadowMap();
	}
};

void CPythonCharacterManager::RenderShadowAllInstances()
{
#ifdef ENABLE_SHADOW_RENDER_LIMIT
	if (SHADOW_RENDER_LIMIT_DEFAULT <= 0)
	{
		std::for_each(m_kAliveInstMap.begin(), m_kAliveInstMap.end(), FCharacterManagerCharacterInstanceRenderToShadowMap());
		return;
	}

	CInstanceBase* pkInstMain = GetMainInstancePtr();
	int iShadowCount = 0;
	if (pkInstMain)
	{
		pkInstMain->RenderToShadowMap();
		if (++iShadowCount >= SHADOW_RENDER_LIMIT_DEFAULT)
			return;
	}

	static const float SHADOW_MAX_DISTANCE = 3000.0f;
	for (TCharacterInstanceMap::iterator itor = m_kAliveInstMap.begin();
		 itor != m_kAliveInstMap.end(); ++itor)
	{
		CInstanceBase* pkInst = itor->second;
		if (pkInst == pkInstMain)
			continue;
		if (pkInst->m_dwCachedDistanceFrame == ms_dwFrameCounter &&
			pkInst->m_fCachedDistanceFromMain > SHADOW_MAX_DISTANCE)
			continue;

		pkInst->RenderToShadowMap();
		if (++iShadowCount >= SHADOW_RENDER_LIMIT_DEFAULT)
			break;
	}
#else
	std::for_each(m_kAliveInstMap.begin(), m_kAliveInstMap.end(), FCharacterManagerCharacterInstanceRenderToShadowMap());
#endif
}

struct FCharacterManagerCharacterInstanceRenderCollision
{
	inline void operator () (const std::pair<DWORD,CInstanceBase *>& cr_Pair)
	{
		cr_Pair.second->RenderCollision();
	}
};

void CPythonCharacterManager::RenderCollision()
{
 	std::for_each(m_kAliveInstMap.begin(), m_kAliveInstMap.end(), FCharacterManagerCharacterInstanceRenderCollision());
}

///////////////////////////////////////////////////////////////////////////////////////////////////
// Managing Process

CInstanceBase * CPythonCharacterManager::CreateInstance(const CInstanceBase::SCreateData& c_rkCreateData)
{
	CInstanceBase * pCharacterInstance = RegisterInstance(c_rkCreateData.m_dwVID);
	if (!pCharacterInstance)
	{
		TraceError("CPythonCharacterManager::CreateInstance: VID[%d] - ALREADY EXIST\n", c_rkCreateData.m_dwVID); // @fixme010
		return NULL;
	}

	if (!pCharacterInstance->Create(c_rkCreateData))
	{
		TraceError("CPythonCharacterManager::CreateInstance VID[%d] Race[%d]", c_rkCreateData.m_dwVID, c_rkCreateData.m_dwRace);
		DeleteInstance(c_rkCreateData.m_dwVID);
		return NULL;
	}

	if (c_rkCreateData.m_isMain)
		SelectInstance(c_rkCreateData.m_dwVID);

	return (pCharacterInstance);
}

CInstanceBase * CPythonCharacterManager::RegisterInstance(DWORD VirtualID)
{
	TCharacterInstanceMap::iterator itor = m_kAliveInstMap.find(VirtualID);

	if (m_kAliveInstMap.end() != itor)
	{
		return NULL;
	}

	CInstanceBase * pCharacterInstance = CInstanceBase::New();
	m_kAliveInstMap.insert(TCharacterInstanceMap::value_type(VirtualID, pCharacterInstance));

	return (pCharacterInstance);
}

void CPythonCharacterManager::DeleteInstance(DWORD dwDelVID)
{
	TCharacterInstanceMap::iterator itor = m_kAliveInstMap.find(dwDelVID);

	if (m_kAliveInstMap.end() == itor)
	{
		Tracef("DeleteCharacterInstance: no vid by %d\n", dwDelVID);
		return;
	}

	CInstanceBase * pkInstDel = itor->second;

	if (pkInstDel == m_pkInstBind)
		m_pkInstBind = NULL;

	if (pkInstDel == m_pkInstMain)
		m_pkInstMain = NULL;

	if (pkInstDel == m_pkInstPick)
		m_pkInstPick = NULL;

	CInstanceBase::Delete(pkInstDel);

	m_kAliveInstMap.erase(itor);
}

void CPythonCharacterManager::__DeleteBlendOutInstance(CInstanceBase* pkInstDel)
{
	pkInstDel->DeleteBlendOut();
	m_kDeadInstList.push_back(pkInstDel);

	IAbstractPlayer& rkPlayer=IAbstractPlayer::GetSingleton();
	rkPlayer.NotifyCharacterDead(pkInstDel->GetVirtualID());
}

void CPythonCharacterManager::DeleteInstanceByFade(DWORD dwVID)
{
	TCharacterInstanceMap::iterator f = m_kAliveInstMap.find(dwVID);
	if (m_kAliveInstMap.end() == f)
	{
		return;
	}
	__DeleteBlendOutInstance(f->second);
	m_kAliveInstMap.erase(f);
}

void CPythonCharacterManager::SelectInstance(DWORD VirtualID)
{
	TCharacterInstanceMap::iterator itor = m_kAliveInstMap.find(VirtualID);

	if (m_kAliveInstMap.end() == itor)
	{
		Tracef("SelectCharacterInstance: no vid by %d\n", VirtualID);
		return;
	}

	m_pkInstBind = itor->second;
}

CInstanceBase * CPythonCharacterManager::GetInstancePtr(DWORD VirtualID)
{
	TCharacterInstanceMap::iterator itor = m_kAliveInstMap.find(VirtualID);

	if (m_kAliveInstMap.end() == itor)
		return NULL;

	return itor->second;
}

CInstanceBase * CPythonCharacterManager::GetInstancePtrByName(const char *name)
{
	TCharacterInstanceMap::iterator itor;

	for (itor = m_kAliveInstMap.begin(); itor != m_kAliveInstMap.end(); itor++)
	{
		CInstanceBase * pInstance = itor->second;

		if (!strcmp(pInstance->GetNameString(), name))
			return pInstance;
	}

	return NULL;
}

#ifdef ENABLE_ULTIMATE_REGEN
bool CPythonCharacterManager::IsMobWithVnumInRange(DWORD dwMobVnum, CInstanceBase* pkReference, float fRange) const
{
	if (!pkReference || fRange <= 0.0f)
		return false;

	for (TCharacterInstanceMap::const_iterator itor = m_kAliveInstMap.begin(); itor != m_kAliveInstMap.end(); ++itor)
	{
		CInstanceBase* pkInstance = itor->second;
		if (!pkInstance || pkInstance->GetRace() != dwMobVnum)
			continue;

		if (pkReference->GetDistance(pkInstance) <= fRange)
			return true;
	}

	return false;
}
#endif
CInstanceBase * CPythonCharacterManager::GetSelectedInstancePtr()
{
	return m_pkInstBind;
}

CInstanceBase* CPythonCharacterManager::FindClickableInstancePtr()
{
	return NULL;
}

void CPythonCharacterManager::__UpdateSortPickedActorList()
{
	__UpdatePickedActorList();
	__SortPickedActorList();
}

void CPythonCharacterManager::__UpdatePickedActorList()
{
	m_kVct_pkInstPicked.clear();

	TCharacterInstanceMap::iterator i;
	for (i=m_kAliveInstMap.begin(); i!=m_kAliveInstMap.end(); ++i)
	{
		CInstanceBase* pkInstEach=i->second;
		if (pkInstEach->CanPickInstance())
		{
			if (pkInstEach->IsDead())
			{
				if (pkInstEach->IntersectBoundingBox())
					m_kVct_pkInstPicked.push_back(pkInstEach);
			}
			else
			{
				if (pkInstEach->IntersectDefendingSphere())
					m_kVct_pkInstPicked.push_back(pkInstEach);
			}
		}
	}
}

struct CInstanceBase_SLessCameraDistance
{
	TPixelPosition m_kPPosEye;

	bool operator() (CInstanceBase* pkInstLeft, CInstanceBase* pkInstRight)
	{
		int nLeftDeadPoint=pkInstLeft->IsDead();
		int nRightDeadPoint=pkInstRight->IsDead();

		if (nLeftDeadPoint<nRightDeadPoint)
			return true;

		if (pkInstLeft->CalculateDistanceSq3d(m_kPPosEye)<pkInstRight->CalculateDistanceSq3d(m_kPPosEye))
			return true;

		return false;
	}
};

void CPythonCharacterManager::__SortPickedActorList()
{
	CCamera * pCamera = CCameraManager::Instance().GetCurrentCamera();
	const D3DXVECTOR3& c_rv3EyePos=pCamera->GetEye();

	CInstanceBase_SLessCameraDistance kLess;
	kLess.m_kPPosEye=TPixelPosition(+c_rv3EyePos.x, -c_rv3EyePos.y, +c_rv3EyePos.z);

	std::sort(m_kVct_pkInstPicked.begin(), m_kVct_pkInstPicked.end(), kLess);
}

void CPythonCharacterManager::__NEW_Pick()
{
	__UpdateSortPickedActorList();

	CInstanceBase* pkInstMain=GetMainInstancePtr();

#ifdef __MOVIE_MODE
	if (pkInstMain)
		if (pkInstMain->IsMovieMode())
		{
			if (m_pkInstPick)
				m_pkInstPick->OnUnselected();
			return;
		}
#endif

	{
		std::vector<CInstanceBase*>::iterator f;
		for (f=m_kVct_pkInstPicked.begin(); f!=m_kVct_pkInstPicked.end(); ++f)
		{
			CInstanceBase* pkInstEach=*f;
			if (pkInstEach!=pkInstMain && pkInstEach->IntersectBoundingBox())
			{
				if (m_pkInstPick)
					if (m_pkInstPick!=pkInstEach)
						m_pkInstPick->OnUnselected();

				if (pkInstEach->CanPickInstance())
				{
					m_pkInstPick = pkInstEach;
					m_pkInstPick->OnSelected();
					return;
				}
			}
		}
	}

	{
		std::vector<CInstanceBase*>::iterator f;
		for (f=m_kVct_pkInstPicked.begin(); f!=m_kVct_pkInstPicked.end(); ++f)
		{
			CInstanceBase* pkInstEach=*f;
			if (pkInstEach!=pkInstMain)
			{
				if (m_pkInstPick)
					if (m_pkInstPick!=pkInstEach)
						m_pkInstPick->OnUnselected();

				if (pkInstEach->CanPickInstance())
				{
					m_pkInstPick = pkInstEach;
					m_pkInstPick->OnSelected();
					return;
				}
			}
		}
	}

	if (pkInstMain)
	if (pkInstMain->CanPickInstance())
	if (m_kVct_pkInstPicked.end() != std::find(m_kVct_pkInstPicked.begin(), m_kVct_pkInstPicked.end(), pkInstMain))
	{
		if (m_pkInstPick)
			if (m_pkInstPick!=pkInstMain)
				m_pkInstPick->OnUnselected();

		m_pkInstPick = pkInstMain;
		m_pkInstPick->OnSelected();
		return;
	}

	if (m_pkInstPick)
	{
		m_pkInstPick->OnUnselected();
		m_pkInstPick=NULL;
	}
}

void CPythonCharacterManager::__OLD_Pick()
{
	for (TCharacterInstanceMap::iterator itor = m_kAliveInstMap.begin(); itor != m_kAliveInstMap.end(); ++itor)
	{
		CInstanceBase * pkInstEach = itor->second;

		if (pkInstEach == m_pkInstMain)
			continue;

		if (pkInstEach->IntersectDefendingSphere())
		{
			if (m_pkInstPick)
				if (m_pkInstPick!=pkInstEach)
					m_pkInstPick->OnUnselected();

			m_pkInstPick = pkInstEach;
			m_pkInstPick->OnSelected();

			return;
		}
	}

	if (m_pkInstPick)
	{
		m_pkInstPick->OnUnselected();
		m_pkInstPick=NULL;
	}
}

int CPythonCharacterManager::PickAll()
{
	for (TCharacterInstanceMap::iterator itor = m_kAliveInstMap.begin(); itor != m_kAliveInstMap.end(); ++itor)
	{
		CInstanceBase * pInstance = itor->second;

		if (pInstance->IntersectDefendingSphere())
			return pInstance->GetVirtualID();
	}

	return -1;
}

CInstanceBase * CPythonCharacterManager::GetCloseInstance(CInstanceBase * pInstance)
{
	float fMinDistance = 10000.0f;
	CInstanceBase * pCloseInstance = NULL;

	TCharacterInstanceMap::iterator itor = m_kAliveInstMap.begin();
	for (; itor != m_kAliveInstMap.end(); ++itor)
	{
		CInstanceBase * pTargetInstance = itor->second;

		if (pTargetInstance == pInstance)
			continue;

		DWORD dwVirtualNumber = pTargetInstance->GetVirtualNumber();
		if (CPythonNonPlayer::ON_CLICK_EVENT_BATTLE != CPythonNonPlayer::Instance().GetEventType(dwVirtualNumber))
			continue;

		float fDistance = pInstance->GetDistance(pTargetInstance);
		if (fDistance < fMinDistance)
		{
			fMinDistance = fDistance;
			pCloseInstance = pTargetInstance;
		}
	}

	return pCloseInstance;
}

void CPythonCharacterManager::RefreshAllPCTextTail()
{
	CPythonCharacterManager::CharacterIterator itor = CharacterInstanceBegin();
	CPythonCharacterManager::CharacterIterator itorEnd = CharacterInstanceEnd();
	for (; itor != itorEnd; ++itor)
	{
		CInstanceBase * pInstance = *itor;
		if (!pInstance->IsPC())
			continue;

		pInstance->RefreshTextTail();
	}
}

void CPythonCharacterManager::RefreshAllGuildMark()
{
	CPythonCharacterManager::CharacterIterator itor = CharacterInstanceBegin();
	CPythonCharacterManager::CharacterIterator itorEnd = CharacterInstanceEnd();
	for (; itor != itorEnd; ++itor)
	{
		CInstanceBase * pInstance = *itor;
		if (!pInstance->IsPC())
			continue;

#ifdef ENABLE_GUILD_ICON_LEADER
		pInstance->ChangeGuild(pInstance->GetGuildID(), pInstance->IsGuildLeader());
#else
		pInstance->ChangeGuild(pInstance->GetGuildID());
#endif
		pInstance->RefreshTextTail();
	}
}

void CPythonCharacterManager::DeleteAllInstances()
{
	DestroyAliveInstanceMap();
	DestroyDeadInstanceList();
}

void CPythonCharacterManager::DestroyAliveInstanceMap()
{
	for (TCharacterInstanceMap::iterator i = m_kAliveInstMap.begin(); i != m_kAliveInstMap.end(); ++i)
		CInstanceBase::Delete(i->second);

	m_kAliveInstMap.clear();
}

void CPythonCharacterManager::DestroyDeadInstanceList()
{
	std::for_each(m_kDeadInstList.begin(), m_kDeadInstList.end(), CInstanceBase::Delete);
	m_kDeadInstList.clear();
}

void CPythonCharacterManager::Destroy()
{
	DeleteAllInstances();

	CInstanceBase::DestroySystem();

	__Initialize();
}

void CPythonCharacterManager::__Initialize()
{
	memset(m_adwPointEffect, 0, sizeof(m_adwPointEffect));
	m_pkInstMain = NULL;
	m_pkInstBind = NULL;
	m_pkInstPick = NULL;
	m_v2PickedInstProjPos = D3DXVECTOR2(0.0f, 0.0f);

}

CPythonCharacterManager::CPythonCharacterManager()
{
	__Initialize();
}

CPythonCharacterManager::~CPythonCharacterManager()
{
	Destroy();
}
//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec
