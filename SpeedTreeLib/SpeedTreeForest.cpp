///////////////////////////////////////////////////////////////////////
//	CSpeedTreeForest Class

///////////////////////////////////////////////////////////////////////
//	Include Files
#include "StdAfx.h"

#include <vector>
#include "../EterBase/Filename.h"
#include "../EterBase/MappedFile.h"
#include "../EterPack/EterPackManager.h"

#include "SpeedTreeForest.h"
#include "SpeedTreeConfig.h"
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
#include "../EterBase/MapLoadingProfiler.h"
#endif
#include <cfloat>

using namespace std;

///////////////////////////////////////////////////////////////////////
//	CSpeedTreeForest constructor

CSpeedTreeForest::CSpeedTreeForest()
#ifdef ENABLE_SPEEDTREE_PERSISTENT_CACHE
: m_ullInactiveKnownBytes(0), m_fWindStrength(0.0f)
#else
: m_fWindStrength(0.0f)
#endif
{
	CSpeedTreeRT::SetNumWindMatrices(c_nNumWindMatrices);

	m_afForestExtents[0] = m_afForestExtents[1] = m_afForestExtents[2] = FLT_MAX;
	m_afForestExtents[3] = m_afForestExtents[4] = m_afForestExtents[5] = -FLT_MAX;
}

///////////////////////////////////////////////////////////////////////
//	CSpeedTreeForest destructor

CSpeedTreeForest::~CSpeedTreeForest()
{
	Clear();
}

void CSpeedTreeForest::Clear()
{
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
	const bool bHasTrees = !m_pMainTreeMap.empty()
#ifdef ENABLE_SPEEDTREE_PERSISTENT_CACHE
		|| !m_listInactiveTrees.empty()
#endif
		;
	const bool bProfileClear = MapLoadingProfiler::IsActive() && bHasTrees;
	DWORD dwActiveBases = 0;
	DWORD dwInactiveBases = 0;
	if (bProfileClear)
	{
		const MapLoadingProfiler::SSpeedTreeLifetime& rkStats = MapLoadingProfiler::GetSpeedTreeLifetime();
		MapLoadingProfiler::RecordSpeedTreeClearBegin(rkStats.dwBaseCurrent, rkStats.dwInstancesCurrent,
			rkStats.ullCpuBytes, rkStats.ullVertexBufferBytes, rkStats.ullIndexBufferBytes, rkStats.dwVertexBufferCount, rkStats.dwIndexBufferCount);
	}
#endif
	TTreeMap::iterator itor = m_pMainTreeMap.begin();
	UINT uiCount;
	while (itor != m_pMainTreeMap.end())
	{
		CSpeedTreeWrapper * pMainTree = (itor++)->second;
		CSpeedTreeWrapper ** ppInstances = pMainTree->GetInstances(uiCount);
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
		if (bProfileClear)
		{
			if (uiCount)
				++dwActiveBases;
			else
				++dwInactiveBases;
		}
#endif
		for (UINT i = 0; i < uiCount; ++i)
			delete ppInstances[i];
		delete pMainTree;
	}
	m_pMainTreeMap.clear();
#ifdef ENABLE_SPEEDTREE_PERSISTENT_CACHE
	m_mapBaseIdentity.clear();
	for (TInactiveTreeList::iterator it = m_listInactiveTrees.begin(); it != m_listInactiveTrees.end(); ++it)
	{
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
		if (bProfileClear)
			++dwInactiveBases;
#endif
		delete it->pTree;
	}
	m_listInactiveTrees.clear();
	m_ullInactiveKnownBytes = 0;
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
	MapLoadingProfiler::RecordSpeedTreePersistentCacheState(0, 0);
#endif
#endif
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
	if (bProfileClear)
	{
		MapLoadingProfiler::RecordSpeedTreeClearPopulation(dwActiveBases, dwInactiveBases);
		MapLoadingProfiler::RecordSpeedTreeClearEnd(0);
	}
#endif
}

#ifdef ENABLE_SPEEDTREE_PERSISTENT_CACHE
namespace
{
	const DWORD c_dwMaxInactiveSpeedTreeBases = 32;
	const unsigned __int64 c_ullMaxInactiveSpeedTreeKnownBytes = 8ULL * 1024ULL * 1024ULL;

	bool IsCacheableSpeedTreeMetadata(const CEterPackManager::SResourceMetadata& rMetadata)
	{
		return rMetadata.eStatus == CEterPackManager::METADATA_RESOLVE_FOUND &&
			rMetadata.eSourceType == CEterPackManager::METADATA_SOURCE_PACK &&
			rMetadata.bIsUnambiguous && !rMetadata.bFallbackSourcePossible &&
			rMetadata.szNormalizedPath[0] != 0 && rMetadata.szPackName[0] != 0;
	}

	void CopySpeedTreeIdentity(CSpeedTreeForest::SBaseIdentity& rIdentity, DWORD dwCRC, DWORD dwSeed,
		float fSize, float fSizeVariance, const CEterPackManager::SResourceMetadata& rMetadata)
	{
		rIdentity.dwCRC = dwCRC;
		rIdentity.dwSeed = dwSeed;
		rIdentity.fSize = fSize;
		rIdentity.fSizeVariance = fSizeVariance;
		strncpy_s(rIdentity.szPath, rMetadata.szNormalizedPath, _TRUNCATE);
		strncpy_s(rIdentity.szPackName, rMetadata.szPackName, _TRUNCATE);
		rIdentity.lIndexId = rMetadata.lIndexId;
		rIdentity.lReservedDataSize = rMetadata.lReservedDataSize;
		rIdentity.lStoredDataSize = rMetadata.lStoredDataSize;
		rIdentity.lDataPosition = rMetadata.lDataPosition;
		rIdentity.dwIndexFilenameCRC = rMetadata.dwIndexFilenameCRC;
		rIdentity.dwStoredDataCRC32 = rMetadata.dwStoredDataCRC32;
		memcpy(rIdentity.abStoredDataMD5, rMetadata.abStoredDataMD5, sizeof(rIdentity.abStoredDataMD5));
		rIdentity.byCompressionType = rMetadata.byCompressionType;
		rIdentity.byChecksumType = static_cast<BYTE>(rMetadata.eChecksumType);
		rIdentity.iSearchMode = CEterPackManager::Instance().GetSearchMode();
	}

	bool SameSpeedTreeIdentityKey(const CSpeedTreeForest::SBaseIdentity& rLeft, const CSpeedTreeForest::SBaseIdentity& rRight)
	{
		return rLeft.dwCRC == rRight.dwCRC && rLeft.dwSeed == rRight.dwSeed &&
			rLeft.fSize == rRight.fSize && rLeft.fSizeVariance == rRight.fSizeVariance &&
			0 == strcmp(rLeft.szPath, rRight.szPath);
	}

	bool SameSpeedTreeMetadata(const CSpeedTreeForest::SBaseIdentity& rLeft, const CSpeedTreeForest::SBaseIdentity& rRight)
	{
		return 0 == strcmp(rLeft.szPackName, rRight.szPackName) &&
			rLeft.lIndexId == rRight.lIndexId && rLeft.lReservedDataSize == rRight.lReservedDataSize &&
			rLeft.lStoredDataSize == rRight.lStoredDataSize && rLeft.lDataPosition == rRight.lDataPosition &&
			rLeft.dwIndexFilenameCRC == rRight.dwIndexFilenameCRC && rLeft.dwStoredDataCRC32 == rRight.dwStoredDataCRC32 &&
			rLeft.byCompressionType == rRight.byCompressionType && rLeft.byChecksumType == rRight.byChecksumType &&
			rLeft.iSearchMode == rRight.iSearchMode &&
			0 == memcmp(rLeft.abStoredDataMD5, rRight.abStoredDataMD5, sizeof(rLeft.abStoredDataMD5));
	}
}
#endif

CSpeedTreeWrapper * CSpeedTreeForest::GetMainTree(DWORD dwCRC)
{
	TTreeMap::iterator itor = m_pMainTreeMap.find(dwCRC);

	if (itor == m_pMainTreeMap.end())
		return NULL;

	return itor->second;
}

BOOL CSpeedTreeForest::GetMainTree(DWORD dwCRC, CSpeedTreeWrapper ** ppMainTree, const char * c_pszFileName)
{
	TTreeMap::iterator itor = m_pMainTreeMap.find(dwCRC);

	CSpeedTreeWrapper * pTree;

	if (itor != m_pMainTreeMap.end())
	{
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
		MapLoadingProfiler::RecordAreaTreeCache(true);
		MapLoadingProfiler::RecordAreaPayloadResult(true);
#endif
		pTree = itor->second;
	}
	else
	{
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
		MapLoadingProfiler::RecordAreaTreeCache(false);
#endif
#ifdef ENABLE_SPEEDTREE_PERSISTENT_CACHE
		CEterPackManager::SResourceMetadata kMetadata = {};
		SBaseIdentity kRequestedIdentity = {};
		const bool bMetadataResolved =
			CEterPackManager::Instance().ResolveResourceMetadata(c_pszFileName, &kMetadata) ==
			CEterPackManager::METADATA_RESOLVE_FOUND && IsCacheableSpeedTreeMetadata(kMetadata);
		if (bMetadataResolved)
			CopySpeedTreeIdentity(kRequestedIdentity, dwCRC, 1, -1.0f, -1.0f, kMetadata);

		TInactiveTreeList::iterator cacheIt = m_listInactiveTrees.begin();
		for (; cacheIt != m_listInactiveTrees.end(); )
		{
			if (!bMetadataResolved || !SameSpeedTreeIdentityKey(cacheIt->kIdentity, kRequestedIdentity))
			{
				++cacheIt;
				continue;
			}
			if (SameSpeedTreeMetadata(cacheIt->kIdentity, kRequestedIdentity))
				break;
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
			MapLoadingProfiler::RecordSpeedTreePersistentCacheInvalidation();
#endif
			m_ullInactiveKnownBytes = m_ullInactiveKnownBytes >= cacheIt->ullKnownBytes ? m_ullInactiveKnownBytes - cacheIt->ullKnownBytes : 0;
			delete cacheIt->pTree;
			cacheIt = m_listInactiveTrees.erase(cacheIt);
		}
		if (cacheIt != m_listInactiveTrees.end())
		{
			pTree = cacheIt->pTree;
			m_ullInactiveKnownBytes = m_ullInactiveKnownBytes >= cacheIt->ullKnownBytes ? m_ullInactiveKnownBytes - cacheIt->ullKnownBytes : 0;
			m_listInactiveTrees.erase(cacheIt);
			m_pMainTreeMap.insert(std::map<DWORD, CSpeedTreeWrapper *>::value_type(dwCRC, pTree));
			m_mapBaseIdentity.insert(std::map<DWORD, SBaseIdentity>::value_type(dwCRC, kRequestedIdentity));
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
			MapLoadingProfiler::RecordAreaPayloadResult(true);
			MapLoadingProfiler::RecordSpeedTreePersistentCacheHit(true);
			MapLoadingProfiler::RecordSpeedTreePersistentCacheState(static_cast<DWORD>(m_listInactiveTrees.size()), m_ullInactiveKnownBytes);
#endif
			*ppMainTree = pTree;
			return TRUE;
		}
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
		MapLoadingProfiler::RecordSpeedTreePersistentCacheMiss();
#endif
#endif
		CMappedFile file;
		LPCVOID c_pvData;
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
		bool bFileLoaded;
		{
			MapLoadingProfiler::CAreaStageScope kTreePackGetScope(MapLoadingProfiler::AREA_STAGE_SPEEDTREE_PACK_GET);
			bFileLoaded = CEterPackManager::Instance().Get(file, c_pszFileName, &c_pvData);
			if (bFileLoaded)
				kTreePackGetScope.SetBytes(static_cast<unsigned __int64>(file.Size()));
		}
		if (!bFileLoaded)
			return FALSE;
		MapLoadingProfiler::RecordAreaPayloadRead(true, static_cast<unsigned __int64>(file.Size()));
#else
		if (!CEterPackManager::Instance().Get(file, c_pszFileName, &c_pvData))
			return FALSE;
#endif

		pTree = new CSpeedTreeWrapper;
		BOOL bTreeLoaded;
		const UINT seed=1;const float size=-1.0f;const float variance=-1.0f;
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
		LARGE_INTEGER loadStart={},loadEnd={};BOOL bLoadStartValid=QueryPerformanceCounter(&loadStart);BOOL bLoadEndValid=FALSE;
#endif
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
		{
			MapLoadingProfiler::CAreaStageScope kTreeLoadScope(MapLoadingProfiler::AREA_STAGE_SPEEDTREE_LOAD_TREE);
			bTreeLoaded = pTree->LoadTree(c_pszFileName, (const BYTE *) c_pvData, file.Size(), seed, size, variance);
		}
		bLoadEndValid=QueryPerformanceCounter(&loadEnd);
#else
		bTreeLoaded = pTree->LoadTree(c_pszFileName, (const BYTE *) c_pvData, file.Size(), seed, size, variance);
#endif
		if (!bTreeLoaded)
		{
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
			MapLoadingProfiler::RecordAreaPayloadResult(false);
#endif
			delete pTree;
			return FALSE;
		}

#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
		MapLoadingProfiler::RecordAreaPayloadResult(true);
		unsigned __int64 cpu,vb,ib;DWORD vertexCount,indexCount;pTree->GetProfilerMemoryEstimate(cpu,vb,ib,vertexCount,indexCount);pTree->SetProfilerMemoryEstimate(cpu,vb,ib,vertexCount,indexCount);pTree->SetProfilerBaseTracked();MapLoadingProfiler::RecordSpeedTreeBaseCreated(cpu,vb,ib,vertexCount,indexCount);
		MapLoadingProfiler::RecordSpeedTreeBasePrepared(dwCRC,c_pszFileName,seed,size,variance,static_cast<unsigned __int64>(file.Size()),bLoadStartValid&&bLoadEndValid&&loadEnd.QuadPart>=loadStart.QuadPart?static_cast<unsigned __int64>(loadEnd.QuadPart-loadStart.QuadPart):0,cpu,vb,ib,vertexCount,indexCount);
#endif
#ifdef ENABLE_SPEEDTREE_PERSISTENT_CACHE
		if (bMetadataResolved)
			m_mapBaseIdentity.insert(std::map<DWORD, SBaseIdentity>::value_type(dwCRC, kRequestedIdentity));
#endif
		m_pMainTreeMap.insert(std::map<DWORD, CSpeedTreeWrapper *>::value_type(dwCRC, pTree));

		file.Destroy();
	}

	*ppMainTree = pTree;
	return TRUE;
}

CSpeedTreeWrapper* CSpeedTreeForest::CreateInstance(float x, float y, float z, DWORD dwTreeCRC, const char * c_szTreeName)
{
	CSpeedTreeWrapper * pMainTree;
	if (!GetMainTree(dwTreeCRC, &pMainTree, c_szTreeName))
		return NULL;

#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
	MapLoadingProfiler::CAreaStageScope kTreeInstanceScope(MapLoadingProfiler::AREA_STAGE_SPEEDTREE_MAKE_INSTANCE);
#endif
	CSpeedTreeWrapper* pTreeInst = pMainTree->MakeInstance();
	pTreeInst->SetPosition(x, y, z);
	pTreeInst->RegisterBoundingSphere();
	return pTreeInst;
}

#ifdef ENABLE_SPEEDTREE_PERSISTENT_CACHE
void CSpeedTreeForest::ClearForMapTransition()
{
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
	const bool bProfileClear = MapLoadingProfiler::IsActive() &&
		(!m_pMainTreeMap.empty() || !m_listInactiveTrees.empty());
	if (bProfileClear)
	{
		const MapLoadingProfiler::SSpeedTreeLifetime& rkStats = MapLoadingProfiler::GetSpeedTreeLifetime();
		MapLoadingProfiler::RecordSpeedTreeClearBegin(rkStats.dwBaseCurrent, rkStats.dwInstancesCurrent,
			rkStats.ullCpuBytes, rkStats.ullVertexBufferBytes, rkStats.ullIndexBufferBytes, rkStats.dwVertexBufferCount, rkStats.dwIndexBufferCount);
	}
	DWORD dwActiveBases = 0;
	DWORD dwInactiveBefore = static_cast<DWORD>(m_listInactiveTrees.size());
	DWORD dwEmptyActiveBases = 0;
#endif
	for (TTreeMap::iterator it = m_pMainTreeMap.begin(); it != m_pMainTreeMap.end(); ++it)
	{
		CSpeedTreeWrapper* pMainTree = it->second;
		UINT uiCount = 0;
		pMainTree->GetInstances(uiCount);
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
		if (bProfileClear)
		{
			if (uiCount)
				++dwActiveBases;
			else
				++dwEmptyActiveBases;
		}
#endif
		while (pMainTree->GetInstances(uiCount) && uiCount)
		{
			CSpeedTreeWrapper** ppInstances = pMainTree->GetInstances(uiCount);
			pMainTree->DeleteInstance(ppInstances[0]);
		}

		std::map<DWORD, SBaseIdentity>::iterator identityIt = m_mapBaseIdentity.find(it->first);
		if (identityIt != m_mapBaseIdentity.end())
		{
			unsigned __int64 ullCpu = 0, ullVertex = 0, ullIndex = 0;
			DWORD dwVertexCount = 0, dwIndexCount = 0;
			pMainTree->GetProfilerMemoryEstimate(ullCpu, ullVertex, ullIndex, dwVertexCount, dwIndexCount);
			const unsigned __int64 ullKnownBytes = ullCpu + ullVertex + ullIndex;
			if (ullKnownBytes <= c_ullMaxInactiveSpeedTreeKnownBytes)
			{
				SInactiveTree kInactive = {};
				kInactive.pTree = pMainTree;
				kInactive.kIdentity = identityIt->second;
				kInactive.ullKnownBytes = ullKnownBytes;
				m_listInactiveTrees.push_back(kInactive);
				m_ullInactiveKnownBytes += ullKnownBytes;
				continue;
			}
		}
		delete pMainTree;
	}
	m_pMainTreeMap.clear();
	m_mapBaseIdentity.clear();
	EvictInactiveTrees();
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
	if (bProfileClear)
	{
		MapLoadingProfiler::RecordSpeedTreeClearPopulation(dwActiveBases,
			dwInactiveBefore + dwEmptyActiveBases);
		MapLoadingProfiler::RecordSpeedTreeClearEnd(static_cast<DWORD>(m_listInactiveTrees.size()));
	}
	MapLoadingProfiler::RecordSpeedTreePersistentCacheState(static_cast<DWORD>(m_listInactiveTrees.size()), m_ullInactiveKnownBytes);
#endif
}

void CSpeedTreeForest::EvictInactiveTrees()
{
	while (!m_listInactiveTrees.empty() &&
		(m_listInactiveTrees.size() > c_dwMaxInactiveSpeedTreeBases ||
		 m_ullInactiveKnownBytes > c_ullMaxInactiveSpeedTreeKnownBytes))
	{
		TInactiveTreeList::iterator it = m_listInactiveTrees.begin();
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
		LARGE_INTEGER liStart = {}, liEnd = {};
		const bool bStartValid = QueryPerformanceCounter(&liStart) != FALSE;
#endif
		const unsigned __int64 ullKnownBytes = it->ullKnownBytes;
		delete it->pTree;
		m_listInactiveTrees.erase(it);
		m_ullInactiveKnownBytes = m_ullInactiveKnownBytes >= ullKnownBytes ? m_ullInactiveKnownBytes - ullKnownBytes : 0;
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
		if (QueryPerformanceCounter(&liEnd) && bStartValid && liEnd.QuadPart >= liStart.QuadPart)
			MapLoadingProfiler::RecordSpeedTreePersistentCacheEviction(
				static_cast<unsigned __int64>(liEnd.QuadPart - liStart.QuadPart),
				static_cast<DWORD>(m_listInactiveTrees.size()), m_ullInactiveKnownBytes);
		else
			MapLoadingProfiler::RecordSpeedTreePersistentCacheEviction(0,
				static_cast<DWORD>(m_listInactiveTrees.size()), m_ullInactiveKnownBytes);
#endif
	}
}
#endif

void CSpeedTreeForest::DeleteInstance(CSpeedTreeWrapper * pInstance)
{
	if (!pInstance)
		return;

	CSpeedTreeWrapper * pParentTree = pInstance->InstanceOf();

	if (!pParentTree)
		return;

	pParentTree->DeleteInstance(pInstance);
}

void CSpeedTreeForest::UpdateSystem(float fCurrentTime)
{
	static float fLastTime = fCurrentTime;
	float fElapsedTime = fCurrentTime - fLastTime;
	CSpeedTreeRT::SetTime(fElapsedTime);

	m_fAccumTime += fElapsedTime;
	SetupWindMatrices(m_fAccumTime);
}

///////////////////////////////////////////////////////////////////////
//	CSpeedTreeForest::AdjustExtents
void CSpeedTreeForest::AdjustExtents(float x, float y, float z)
{
    // min
    m_afForestExtents[0] = __min(m_afForestExtents[0], x);
    m_afForestExtents[1] = __min(m_afForestExtents[1], y);
    m_afForestExtents[2] = __min(m_afForestExtents[2], z);

    // max
    m_afForestExtents[3] = __max(m_afForestExtents[3], x);
    m_afForestExtents[4] = __max(m_afForestExtents[4], y);
    m_afForestExtents[5] = __max(m_afForestExtents[5], z);
}

///////////////////////////////////////////////////////////////////////
//	CSpeedTreeForest::SetWindStrength
void CSpeedTreeForest::SetWindStrength(float fStrength)
{
	if (m_fWindStrength == fStrength)
		return;

	m_fWindStrength = fStrength;

	TTreeMap::iterator itor = m_pMainTreeMap.begin();
	UINT uiCount;

	while (itor != m_pMainTreeMap.end())
	{
		CSpeedTreeWrapper * pMainTree = (itor++)->second;
		CSpeedTreeWrapper ** ppInstances = pMainTree->GetInstances(uiCount);

		for (UINT i = 0; i < uiCount; ++i)
			ppInstances[i]->GetSpeedTree()->SetWindStrength(m_fWindStrength);
	}
}

///////////////////////////////////////////////////////////////////////
//	CSpeedTreeForest::SetupWindMatrices
void CSpeedTreeForest::SetupWindMatrices(float fTimeInSecs)
{
	// matrix computational data
	static float afMatrixTimes[c_nNumWindMatrices] = { 0.0f };
	static float afFrequencies[c_nNumWindMatrices][2] =
	{
		{ 0.15f, 0.17f },
		{ 0.25f, 0.15f },
		{ 0.19f, 0.05f },
		{ 0.15f, 0.22f }
	};

	// compute time since last call
	static float fTimeOfLastCall = 0.0f;
	float fTimeSinceLastCall = fTimeInSecs - fTimeOfLastCall;
	fTimeOfLastCall = fTimeInSecs;

	// wind strength
	static float fOldStrength = m_fWindStrength;

	// increment matrix times
	for (int i = 0; i < c_nNumWindMatrices; ++i)
		afMatrixTimes[i] += fTimeSinceLastCall;

	// compute maximum branch throw
	float fBaseAngle = m_fWindStrength * 35.0f;

	// build rotation matrices
	for (int j = 0; j < c_nNumWindMatrices; ++j)
	{
		// adjust time to prevent "jumping"
		if (m_fWindStrength != 0.0f)
			afMatrixTimes[j] = (afMatrixTimes[j] * fOldStrength) / m_fWindStrength;

		// compute percentages for each axis
		float fBaseFreq = m_fWindStrength * 20.0f;
		float fXPercent = sinf(fBaseFreq * afFrequencies[j % c_nNumWindMatrices][0] * afMatrixTimes[j]);
		float fYPercent = cosf(fBaseFreq * afFrequencies[j % c_nNumWindMatrices][1] * afMatrixTimes[j]);

		// build compound rotation matrix (rotate on 'x' then on 'y')
		const float c_fDeg2Rad = 57.2957795f;
        float fSinX = sinf(fBaseAngle * fXPercent / c_fDeg2Rad);
        float fSinY = sinf(fBaseAngle * fYPercent / c_fDeg2Rad);
        float fCosX = cosf(fBaseAngle * fXPercent / c_fDeg2Rad);
        float fCosY = cosf(fBaseAngle * fYPercent / c_fDeg2Rad);

        float afMatrix[16] = { 0.0f };
        afMatrix[0] = fCosY;
        afMatrix[2] = -fSinY;
        afMatrix[4] = fSinX * fSinY;
        afMatrix[5] = fCosX;
        afMatrix[6] = fSinX * fCosY;
        afMatrix[8] = fSinY * fCosX;
        afMatrix[9] = -fSinX;
        afMatrix[10] = fCosX * fCosY;
        afMatrix[15] = 1.0f;

		#ifdef WRAPPER_USE_CPU_WIND
			CSpeedTreeRT::SetWindMatrix(j, afMatrix);
		#endif

		#ifdef WRAPPER_USE_GPU_WIND
			// graphics API specific
			UploadWindMatrix(c_nVertexShader_WindMatrices + j * 4, afMatrix);
		#endif
	}

	// track wind strength
	fOldStrength = m_fWindStrength;
}

///////////////////////////////////////////////////////////////////////
//	CSpeedTreeForest::SetLodLimits
/*
void CSpeedTreeForest::SetLodLimits(void)
{
	// find tallest tree
	float fTallest = -1.0f;

	TTreeMap::iterator itor = m_pMainTreeMap.begin();
	UINT uiCount;

	while (itor != m_pMainTreeMap.end())
	{
		CSpeedTreeWrapper * pMainTree = (itor++)->second;
		CSpeedTreeWrapper ** ppInstances = pMainTree->GetInstances(uiCount);

		float fHeight;
		fHeight = pMainTree->GetBoundingBox()[5] - pMainTree->GetBoundingBox()[0];
		fTallest = __max(fHeight, fTallest);

		for (UINT i = 0; i < uiCount; ++i)
		{
			fHeight = ppInstances[i]->GetBoundingBox()[5] - ppInstances[i]->GetBoundingBox()[0];
			fTallest = __max(fHeight, fTallest);
		}
	}

	itor = m_pMainTreeMap.begin();

	while (itor != m_pMainTreeMap.end())
	{
		CSpeedTreeWrapper * pMainTree = (itor++)->second;
		CSpeedTreeWrapper ** ppInstances = pMainTree->GetInstances(uiCount);

		pMainTree->GetSpeedTree()->SetLodLimits(fTallest * c_fNearLodFactor, fTallest * c_fFarLodFactor);

		for (UINT i = 0; i < uiCount; ++i)
			ppInstances[i]->GetSpeedTree()->SetLodLimits(fTallest * c_fNearLodFactor, fTallest * c_fFarLodFactor);
	}
}
*/
void CSpeedTreeForest::SetLight(const float * afDirection, const float * afAmbient, const float * afDiffuse)
{
	m_afLighting[0] = afDirection[0];
	m_afLighting[1] = afDirection[1];
	m_afLighting[2] = afDirection[2];
	m_afLighting[3] = 1.0f;

	m_afLighting[4] = afAmbient[0];
	m_afLighting[5] = afAmbient[1];
	m_afLighting[6] = afAmbient[2];
	m_afLighting[7] = afAmbient[3];

	m_afLighting[8] = afDiffuse[0];
	m_afLighting[9] = afDiffuse[1];
	m_afLighting[10] = afDiffuse[2];
	m_afLighting[11] = afDiffuse[3];
}

void CSpeedTreeForest::SetFog(float fFogNear, float fFogFar)
{
	const float c_fFogLinearScale = (1.0f / (fFogFar - fFogNear));

	m_afFog[0] = fFogNear;
	m_afFog[1] = fFogFar;
	m_afFog[2] = c_fFogLinearScale;
	m_afFog[3] = 0.0f;
}
//martysama0134's 2e58d0b8baeb072acdf3afc4a5d1999f
