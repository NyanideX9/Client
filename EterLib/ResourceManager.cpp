#include "StdAfx.h"
#include <io.h>
#include "../eterBase/CRC32.h"
#include "../eterBase/Timer.h"
#include "../eterBase/Stl.h"
#include "../eterPack/EterPackManager.h"

#include "ResourceManager.h"
#include "GrpImage.h"

#ifdef LOADING_PERFORMANCE_IMPROVEMENTS
int g_iLoadingDelayTime = 1;
const long c_Deleting_Wait_Time = 3600000*4;			// 3600000 = 1 h
const long c_DeletingCountPerFrame = 1;
const long c_Reference_Decrease_Wait_Time = 3600000*4;	// 3600000 = 1 h
#else
const long c_Deleting_Wait_Time = 30000;
const long c_DeletingCountPerFrame = 30;
const long c_Reference_Decrease_Wait_Time = 30000;
#endif

CFileLoaderThread CResourceManager::ms_loadingThread;

#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING)
namespace
{
	unsigned __int64 GetResourcePerformanceCounter()
	{
		static LARGE_INTEGER s_liFrequency = { 0 };
		LARGE_INTEGER liCounter;

		if (!s_liFrequency.QuadPart)
			QueryPerformanceFrequency(&s_liFrequency);

		if (s_liFrequency.QuadPart && QueryPerformanceCounter(&liCounter))
			return static_cast<unsigned __int64>(liCounter.QuadPart);

		return static_cast<unsigned __int64>(ELTimer_GetMSec()) * 1000;
	}

	unsigned __int64 GetResourcePerformanceTimeMicroseconds(unsigned __int64 ullStart, unsigned __int64 ullEnd)
	{
		static LARGE_INTEGER s_liFrequency = { 0 };

		if (!s_liFrequency.QuadPart)
			QueryPerformanceFrequency(&s_liFrequency);

		if (!s_liFrequency.QuadPart || ullEnd < ullStart)
			return ullEnd >= ullStart ? ullEnd - ullStart : 0;

		return static_cast<unsigned __int64>((static_cast<double>(ullEnd - ullStart) * 1000000.0) / static_cast<double>(s_liFrequency.QuadPart));
	}
}
#endif

#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING)
unsigned __int64 CResourceManager::GetPerformanceCounter()
{
	return GetResourcePerformanceCounter();
}

unsigned __int64 CResourceManager::GetPerformanceTimeMicroseconds(unsigned __int64 ullStart, unsigned __int64 ullEnd)
{
	return GetResourcePerformanceTimeMicroseconds(ullStart, ullEnd);
}

void CResourceManager::SetPerformanceProfilingEnabled(bool bEnabled)
{
	m_bPerformanceProfilingEnabled = bEnabled;
}

bool CResourceManager::IsPerformanceProfilingEnabled() const
{
	return m_bPerformanceProfilingEnabled;
}

void CResourceManager::ResetPerformanceStats()
{
	ZeroMemory(&m_kPerformanceStats, sizeof(m_kPerformanceStats));
}

void CResourceManager::GetPerformanceStats(TResourcePerformanceStats* pStats) const
{
	if (!pStats)
		return;

	*pStats = m_kPerformanceStats;
	pStats->dwResourceRegistryEntries = static_cast<DWORD>(m_pResMap.size());
	pStats->dwResourceCacheEntries = static_cast<DWORD>(m_pCacheMap.size());
	pStats->dwResourceDeletingEntries = static_cast<DWORD>(m_ResourceDeletingMap.size());
#if defined(__BL_GR2_FILE_LOAD_IMPROVE__)
	pStats->dwGrannyCacheEntries = static_cast<DWORD>(m_pGrannyCacheMap.size());
#endif
}

void CResourceManager::RecordResourceRegistryLookup(bool bHit)
{
	if (!m_bPerformanceProfilingEnabled)
		return;

	if (bHit)
		++m_kPerformanceStats.ullResourceRegistryHits;
	else
		++m_kPerformanceStats.ullResourceRegistryMisses;
}

void CResourceManager::RecordResourcePayloadLookup(bool bHit)
{
	if (!m_bPerformanceProfilingEnabled)
		return;

	if (bHit)
		++m_kPerformanceStats.ullResourcePayloadHits;
	else
		++m_kPerformanceStats.ullResourcePayloadMisses;
}

void CResourceManager::RecordResourceLoad()
{
	if (!m_bPerformanceProfilingEnabled)
		return;

	++m_kPerformanceStats.ullResourceLoadOperations;
}

void CResourceManager::RecordResourceLoadFailure(const char* c_szFileName, const char* c_szType, const char* c_szStage, const char* c_szParent)
{
	if (!m_bPerformanceProfilingEnabled)
		return;

	++m_kPerformanceStats.ullResourceLoadFailures;
	strncpy(m_kPerformanceStats.szLastResourceLoadFailurePath, c_szFileName ? c_szFileName : "", sizeof(m_kPerformanceStats.szLastResourceLoadFailurePath) - 1);
	m_kPerformanceStats.szLastResourceLoadFailurePath[sizeof(m_kPerformanceStats.szLastResourceLoadFailurePath) - 1] = '\0';
	strncpy(m_kPerformanceStats.szLastResourceLoadFailureType, c_szType ? c_szType : "", sizeof(m_kPerformanceStats.szLastResourceLoadFailureType) - 1);
	m_kPerformanceStats.szLastResourceLoadFailureType[sizeof(m_kPerformanceStats.szLastResourceLoadFailureType) - 1] = '\0';
	strncpy(m_kPerformanceStats.szLastResourceLoadFailureStage, c_szStage ? c_szStage : "", sizeof(m_kPerformanceStats.szLastResourceLoadFailureStage) - 1);
	m_kPerformanceStats.szLastResourceLoadFailureStage[sizeof(m_kPerformanceStats.szLastResourceLoadFailureStage) - 1] = '\0';
	strncpy(m_kPerformanceStats.szLastResourceLoadFailureParent, c_szParent ? c_szParent : "", sizeof(m_kPerformanceStats.szLastResourceLoadFailureParent) - 1);
	m_kPerformanceStats.szLastResourceLoadFailureParent[sizeof(m_kPerformanceStats.szLastResourceLoadFailureParent) - 1] = '\0';
}

void CResourceManager::RecordResourceClear()
{
	if (m_bPerformanceProfilingEnabled)
		++m_kPerformanceStats.ullResourceClearOperations;
}

void CResourceManager::RecordPackRead(unsigned __int64 ullElapsedMicroseconds)
{
	if (!m_bPerformanceProfilingEnabled)
		return;

	m_kPerformanceStats.ullPackReadTimeMicroseconds += ullElapsedMicroseconds;
	if (ullElapsedMicroseconds > m_kPerformanceStats.ullPackReadWorstMicroseconds)
		m_kPerformanceStats.ullPackReadWorstMicroseconds = ullElapsedMicroseconds;
}

void CResourceManager::RecordGrannyPackRead(unsigned __int64 ullElapsedMicroseconds)
{
	if (!m_bPerformanceProfilingEnabled)
		return;

	m_kPerformanceStats.ullGrannyPackReadTimeMicroseconds += ullElapsedMicroseconds;
	if (ullElapsedMicroseconds > m_kPerformanceStats.ullGrannyPackReadWorstMicroseconds)
		m_kPerformanceStats.ullGrannyPackReadWorstMicroseconds = ullElapsedMicroseconds;
}

void CResourceManager::RecordGrannyCacheLookup(bool bHit)
{
	if (!m_bPerformanceProfilingEnabled)
		return;

	if (bHit)
		++m_kPerformanceStats.ullGrannyCacheHits;
	else
		++m_kPerformanceStats.ullGrannyCacheMisses;
}

void CResourceManager::RecordGrannyInputBytes(unsigned __int64 ullBytes)
{
	if (m_bPerformanceProfilingEnabled)
		m_kPerformanceStats.ullGrannyInputBytes += ullBytes;
}

void CResourceManager::RecordGrannyLoad(unsigned __int64 ullElapsedMicroseconds, const char* c_szFileName, bool bFailed)
{
	if (!m_bPerformanceProfilingEnabled)
		return;

	++m_kPerformanceStats.ullGrannyLoadOperations;
	if (bFailed)
		++m_kPerformanceStats.ullGrannyLoadFailures;

	m_kPerformanceStats.ullGrannyLoadTimeMicroseconds += ullElapsedMicroseconds;
	if (ullElapsedMicroseconds > m_kPerformanceStats.ullGrannyLoadWorstMicroseconds)
	{
		m_kPerformanceStats.ullGrannyLoadWorstMicroseconds = ullElapsedMicroseconds;
		if (c_szFileName)
		{
			strncpy(m_kPerformanceStats.szSlowestGrannyFile, c_szFileName, sizeof(m_kPerformanceStats.szSlowestGrannyFile) - 1);
			m_kPerformanceStats.szSlowestGrannyFile[sizeof(m_kPerformanceStats.szSlowestGrannyFile) - 1] = '\0';
		}
	}
}

void CResourceManager::RecordGrannyRead(unsigned __int64 ullElapsedMicroseconds)
{
	if (!m_bPerformanceProfilingEnabled)
		return;

	m_kPerformanceStats.ullGrannyReadTimeMicroseconds += ullElapsedMicroseconds;
	if (ullElapsedMicroseconds > m_kPerformanceStats.ullGrannyReadWorstMicroseconds)
		m_kPerformanceStats.ullGrannyReadWorstMicroseconds = ullElapsedMicroseconds;
}

void CResourceManager::RecordPreCacheQueued()
{
	if (m_bPerformanceProfilingEnabled)
		++m_kPerformanceStats.ullPreCacheQueuedTasks;
}

void CResourceManager::RecordPreCacheDuplicate()
{
	if (m_bPerformanceProfilingEnabled)
		++m_kPerformanceStats.ullPreCacheDuplicatesSkipped;
}

void CResourceManager::RecordPreCacheBudgetDeferral()
{
	if (m_bPerformanceProfilingEnabled)
		++m_kPerformanceStats.ullPreCacheBudgetDeferrals;
}

void CResourceManager::RecordPreCacheForcedProgress()
{
	if (m_bPerformanceProfilingEnabled)
		++m_kPerformanceStats.ullPreCacheForcedProgress;
}

void CResourceManager::RecordRace112ManifestEnqueue(unsigned __int64 ullElapsedMicroseconds)
{
	if (m_bPerformanceProfilingEnabled)
		m_kPerformanceStats.ullRace112ManifestEnqueueTimeMicroseconds += ullElapsedMicroseconds;
}

void CResourceManager::RecordRace112DataLoad(unsigned __int64 ullElapsedMicroseconds)
{
	if (!m_bPerformanceProfilingEnabled)
		return;

	++m_kPerformanceStats.ullRace112DataLoadCalls;
	m_kPerformanceStats.ullRace112DataLoadTimeMicroseconds += ullElapsedMicroseconds;
	if (ullElapsedMicroseconds > m_kPerformanceStats.ullRace112DataLoadWorstMicroseconds)
		m_kPerformanceStats.ullRace112DataLoadWorstMicroseconds = ullElapsedMicroseconds;
}

void CResourceManager::SetPreCacheFrameTime(unsigned __int64 ullElapsedMicroseconds)
{
	if (m_bPerformanceProfilingEnabled)
		m_kPerformanceStats.ullPreCacheFrameTimeMicroseconds = ullElapsedMicroseconds;
}

void CResourceManager::RecordPreCacheTask(unsigned __int64 ullElapsedMicroseconds)
{
	if (!m_bPerformanceProfilingEnabled)
		return;

	++m_kPerformanceStats.ullPreCacheExecutedTasks;
	m_kPerformanceStats.ullPreCacheTaskTimeMicroseconds += ullElapsedMicroseconds;
	if (ullElapsedMicroseconds > m_kPerformanceStats.ullPreCacheTaskWorstMicroseconds)
		m_kPerformanceStats.ullPreCacheTaskWorstMicroseconds = ullElapsedMicroseconds;
	if (ullElapsedMicroseconds > 1000)
		++m_kPerformanceStats.ullPreCacheTasksOver1ms;
	if (ullElapsedMicroseconds > 2000)
		++m_kPerformanceStats.ullPreCacheTasksOver2ms;
	if (ullElapsedMicroseconds > 4000)
		++m_kPerformanceStats.ullPreCacheTasksOver4ms;
	if (ullElapsedMicroseconds > 8000)
		++m_kPerformanceStats.ullPreCacheTasksOver8ms;
	if (ullElapsedMicroseconds > 16000)
		++m_kPerformanceStats.ullPreCacheTasksOver16ms;
}

void CResourceManager::SetPreCachePendingTasks(DWORD dwCount)
{
	if (m_bPerformanceProfilingEnabled)
		m_kPerformanceStats.dwPreCachePendingTasks = dwCount;
}

void CResourceManager::RecordAreaObjectScan(unsigned __int64 ullElapsedMicroseconds, unsigned __int64 ullEntriesChecked)
{
	if (!m_bPerformanceProfilingEnabled)
		return;

	++m_kPerformanceStats.ullAreaObjectScans;
	m_kPerformanceStats.ullAreaObjectEntriesChecked += ullEntriesChecked;
	m_kPerformanceStats.ullAreaObjectScanTimeMicroseconds += ullElapsedMicroseconds;
	if (ullElapsedMicroseconds > m_kPerformanceStats.ullAreaObjectScanWorstMicroseconds)
		m_kPerformanceStats.ullAreaObjectScanWorstMicroseconds = ullElapsedMicroseconds;
}

void CResourceManager::RecordAreaObjectCreated(unsigned __int64 ullElapsedMicroseconds)
{
	if (!m_bPerformanceProfilingEnabled)
		return;

	++m_kPerformanceStats.ullAreaObjectInstancesCreated;
	m_kPerformanceStats.ullAreaObjectCreateTimeMicroseconds += ullElapsedMicroseconds;
}

void CResourceManager::RecordAreaObjectDestroyed(unsigned __int64 ullElapsedMicroseconds)
{
	if (!m_bPerformanceProfilingEnabled)
		return;

	++m_kPerformanceStats.ullAreaObjectInstancesDestroyed;
	m_kPerformanceStats.ullAreaObjectDestroyTimeMicroseconds += ullElapsedMicroseconds;
}

void CResourceManager::RecordOfflineShopTask(unsigned __int64 ullElapsedMicroseconds)
{
	if (!m_bPerformanceProfilingEnabled)
		return;

	++m_kPerformanceStats.ullOfflineShopExecutedTasks;
	m_kPerformanceStats.ullOfflineShopTaskTimeMicroseconds += ullElapsedMicroseconds;
	if (ullElapsedMicroseconds > m_kPerformanceStats.ullOfflineShopTaskWorstMicroseconds)
		m_kPerformanceStats.ullOfflineShopTaskWorstMicroseconds = ullElapsedMicroseconds;
}

void CResourceManager::SetOfflineShopPendingTasks(DWORD dwCount)
{
	if (m_bPerformanceProfilingEnabled)
		m_kPerformanceStats.dwOfflineShopPendingTasks = dwCount;
}
#endif

void CResourceManager::LoadStaticCache(const char* c_szFileName)
{
	if (!c_szFileName || !*c_szFileName)
	{
		TraceError("CResourceManager::LoadStaticCache: empty filename");
		return;
	}

	if (!IsFileExist(c_szFileName))
	{
		TraceError("CResourceManager::LoadStaticCache: file not exist %s", c_szFileName);
		return;
	}

	CResource* pkRes=GetResourcePointer(c_szFileName);
	if (!pkRes)
	{
		TraceError("CResourceManager::LoadStaticCache: unsupported resource %s", c_szFileName);
		return;
	}

	// DEV: klucz cache musi używać tej samej kanonicznej ścieżki co mapa zasobów, aby '/' i '\\' nie dublowały referencji.
	DWORD dwCacheKey=__GetFileCRC(pkRes->GetFileName());
	if (m_pCacheMap.find(dwCacheKey) != m_pCacheMap.end())
		return;

	pkRes->AddReference();
	if (pkRes->IsEmpty())
	{
		// DEV: STATE_ERROR is also reported as IsData(), so validate the resource payload directly.
		pkRes->Release();
		TraceError("CResourceManager::LoadStaticCache: load failed %s", pkRes->GetFileName());
		return;
	}

	m_pCacheMap.emplace(dwCacheKey, pkRes);
	return;
}

void CResourceManager::PreloadResource(const char* c_szFileName)
{
	if (!c_szFileName || !*c_szFileName)
	{
		TraceError("CResourceManager::PreloadResource: empty filename");
		return;
	}

	if (!IsFileExist(c_szFileName))
	{
		TraceError("CResourceManager::PreloadResource: file not exist %s", c_szFileName);
		return;
	}

	CResource* pkRes=GetResourcePointer(c_szFileName);
	if (!pkRes)
	{
		TraceError("CResourceManager::PreloadResource: unsupported resource %s", c_szFileName);
		return;
	}

	pkRes->AddReference();
	if (pkRes->IsEmpty())
		TraceError("CResourceManager::PreloadResource: load failed %s", pkRes->GetFileName());

	// Warm the resource and Granny cache without keeping an artificial lifetime reference.
	pkRes->Release();
}

void CResourceManager::ProcessBackgroundLoading()
{
	TResourceRequestMap::iterator itor = m_RequestMap.begin();

	while (itor != m_RequestMap.end())
	{
		DWORD dwFileCRC = itor->first;
		std::string & stFileName = itor->second;

		if (isResourcePointerData(dwFileCRC) ||
			(m_WaitingMap.end() != m_WaitingMap.find(dwFileCRC)))
		{
			//printf("SKP %s\n", stFileName.c_str());
			itor = m_RequestMap.erase(itor);
			continue;
		}

		//printf("REQ %s\n", stFileName.c_str());
		ms_loadingThread.Request(stFileName);
		m_WaitingMap.emplace(dwFileCRC, stFileName);
		itor = m_RequestMap.erase(itor);
	}

	DWORD dwCurrentTime = ELTimer_GetMSec();

	CFileLoaderThread::TData * pData;
	while (ms_loadingThread.Fetch(&pData))
	{
		//printf("LOD %s\n", pData->stFileName.c_str());
		CResource * pResource = GetResourcePointer(pData->stFileName.c_str());

		if (pResource)
		{
			if (pResource->IsEmpty())
			{
				pResource->OnLoad(pData->dwSize, pData->pvBuf);
				pResource->AddReferenceOnly();

				m_pResRefDecreaseWaitingMap.emplace(dwCurrentTime, pResource);
			}
		}

		m_WaitingMap.erase(GetCRC32(pData->stFileName.c_str(), pData->stFileName.size()));

		delete [] ((char *) pData->pvBuf);
		delete pData;
	}

	long lCurrentTime = ELTimer_GetMSec();

	TResourceRefDecreaseWaitingMap::iterator itorRef = m_pResRefDecreaseWaitingMap.begin();

	while (itorRef != m_pResRefDecreaseWaitingMap.end())
	{
		const long & rCreatingTime = itorRef->first;

		if (lCurrentTime - rCreatingTime > c_Reference_Decrease_Wait_Time)
		{
			CResource * pResource = itorRef->second;

			// Decrease Reference Count
			pResource->Release();
			itorRef = m_pResRefDecreaseWaitingMap.erase(itorRef);
			//Tracef("Decrease Pre Loading Resource\n", rCreatingTime);
		}
		else
			++itorRef;
	}
}

void CResourceManager::PushBackgroundLoadingSet(std::set<std::string> & LoadingSet)
{
	std::set<std::string>::iterator itor = LoadingSet.begin();

	while (itor != LoadingSet.end())
	{
		DWORD dwFileCRC = __GetFileCRC(itor->c_str());

		if (NULL != isResourcePointerData(dwFileCRC))
		{
			++itor;
			continue;
		}

		m_RequestMap.emplace(dwFileCRC, itor->c_str());
		++itor;
	}
}

void CResourceManager::__DestroyCacheMap()
{
	TResourcePointerMap::iterator i;
	for (i = m_pCacheMap.begin(); i != m_pCacheMap.end(); ++i)
	{
		CResource* pResource = i->second;
		pResource->Release();
	}

#ifndef LOADING_PERFORMANCE_IMPROVEMENTS
	m_pCacheMap.clear();
#endif
}

void CResourceManager::__DestroyDeletingResourceMap()
{
	Tracenf("CResourceManager::__DestroyDeletingResourceMap %d", m_ResourceDeletingMap.size());
	for (TResourceDeletingMap::iterator i = m_ResourceDeletingMap.begin(); i != m_ResourceDeletingMap.end(); ++i)
		(i->first)->Clear();

	m_ResourceDeletingMap.clear();
#ifdef ENABLE_RESOURCE_DELETING_FAST_PATH
	m_dwEarliestDeletingResourceTime = 0;
	m_bEarliestDeletingResourceTimeValid = false;
	m_bDeletingDeadlineAmbiguous = false;
#endif
}

#ifdef ENABLE_RESOURCE_DELETING_FAST_PATH
void CResourceManager::__RebuildDeletingResourceDeadline()
{
	m_bEarliestDeletingResourceTimeValid = false;
	if (m_ResourceDeletingMap.empty())
	{
		m_bDeletingDeadlineAmbiguous = false;
		return;
	}

	for (TResourceDeletingMap::const_iterator it = m_ResourceDeletingMap.begin(); it != m_ResourceDeletingMap.end(); ++it)
	{
#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING)
		if (m_bPerformanceProfilingEnabled)
			++m_kPerformanceStats.ullResourceDeletingEntriesChecked;
#endif
		if (!m_bEarliestDeletingResourceTimeValid || it->second < m_dwEarliestDeletingResourceTime)
		{
			m_dwEarliestDeletingResourceTime = it->second;
			m_bEarliestDeletingResourceTimeValid = true;
		}
	}
}
#endif

void CResourceManager::__DestroyResourceMap()
{
	Tracenf("CResourceManager::__DestroyResourceMap %d", m_pResMap.size());

	TResourcePointerMap::iterator i;
	for (i = m_pResMap.begin(); i != m_pResMap.end(); ++i)
	{
		CResource* pResource = i->second;
		pResource->Clear();
	}

	stl_wipe_second(m_pResMap);
}

void CResourceManager::DestroyDeletingList()
{
	CResource::SetDeleteImmediately(true);

	__DestroyCacheMap();
	__DestroyDeletingResourceMap();
}

void CResourceManager::Destroy()
{
	assert(m_ResourceDeletingMap.empty() && "CResourceManager::Destroy - YOU MUST CALL DestroyDeletingList");
	__DestroyResourceMap();
}

void CResourceManager::RegisterResourceNewFunctionPointer(const char* c_szFileExt, CResource* (*pNewFunc)(const char* c_szFileName))
{
	m_pResNewFuncMap[c_szFileExt] = pNewFunc;
}

void CResourceManager::RegisterResourceNewFunctionByTypePointer(int iType, CResource* (*pNewFunc) (const char* c_szFileName))
{
	assert(iType >= 0);
	m_pResNewFuncByTypeMap[iType] = pNewFunc;
}

CResource * CResourceManager::InsertResourcePointer(DWORD dwFileCRC, CResource* pResource)
{
	TResourcePointerMap::iterator itor = m_pResMap.find(dwFileCRC);

	if (m_pResMap.end() != itor)
	{
		TraceError("CResource::InsertResourcePointer: %s is already registered\n", pResource->GetFileName());
		assert(!"CResource::InsertResourcePointer: Resource already resistered");
		delete pResource;
		return itor->second;
	}

	m_pResMap.emplace(dwFileCRC, pResource);
	return pResource;
}

int __ConvertPathName(const char * c_szPathName, char * pszRetPathName, int retLen)
{
	const char * pc;
	int len = 0;

	for (pc = c_szPathName; *pc && len < retLen; ++pc, ++len)
	{
		if (*pc == '/')
			*(pszRetPathName++) = '\\';
		else
			*(pszRetPathName++) = (char) korean_tolower(*pc);
	}

	*pszRetPathName = '\0';
	return len;
}

CResource * CResourceManager::GetTypeResourcePointer(const char * c_szFileName, int iType)
{
	if (!c_szFileName || !*c_szFileName)
	{
		assert(c_szFileName != NULL && *c_szFileName != '\0');
		return NULL;
	}

	const char * c_pszFile;
	DWORD dwFileCRC = __GetFileCRC(c_szFileName, &c_pszFile);
	CResource * pResource = FindResourcePointer(dwFileCRC);

	if (pResource)
		return pResource;

	CResource *	(*newFunc) (const char *) = NULL;

	if (iType != -1)
	{
		TResourceNewFunctionByTypePointerMap::iterator f = m_pResNewFuncByTypeMap.find(iType);

		if (m_pResNewFuncByTypeMap.end() != f)
			newFunc = f->second;
	}
	else
	{
		const char * pcFileExt = strrchr(c_pszFile, '.');

		if (pcFileExt)
		{
			static char s_szFileExt[8 + 1];
			strncpy(s_szFileExt, pcFileExt + 1, 8);

			TResourceNewFunctionPointerMap::iterator f = m_pResNewFuncMap.find(s_szFileExt);

			if (m_pResNewFuncMap.end() != f)
				newFunc = f->second;
		}
	}

	if (!newFunc)
	{
		TraceError("ResourceManager::GetResourcePointer: NOT SUPPORT FILE %s", c_pszFile);
		return NULL;
	}

	pResource = InsertResourcePointer(dwFileCRC, newFunc(c_pszFile));
	return pResource;
}

CResource * CResourceManager::GetResourcePointer(const char * c_szFileName)
{
	if (!c_szFileName || !*c_szFileName)
	{
		TraceError("CResourceManager::GetResourcePointer: filename error!");
		return NULL;
	}

	const char * c_pszFile;
	DWORD dwFileCRC = __GetFileCRC(c_szFileName, &c_pszFile);
	CResource * pResource = FindResourcePointer(dwFileCRC);

	if (pResource)
		return pResource;

	const char * pcFileExt = strrchr(c_pszFile, '.');

#ifdef _DEBUG
	if (!IsFileExist(c_szFileName) )
	{
		if( pcFileExt == NULL || (stricmp( pcFileExt, ".fnt" ) != 0) ) {
			TraceError("CResourceManager::GetResourcePointer: File not exist %s", c_szFileName);
		}
	}
#endif

	CResource *	(*newFunc) (const char *) = NULL;

	if (pcFileExt)
	{
		static char s_szFileExt[8 + 1];
		strncpy(s_szFileExt, pcFileExt + 1, 8);

		TResourceNewFunctionPointerMap::iterator f = m_pResNewFuncMap.find(s_szFileExt);

		if (m_pResNewFuncMap.end() != f)
			newFunc = f->second;
	}

	if (!newFunc)
	{
		TraceError("ResourceManager::GetResourcePointer: NOT SUPPORT FILE %s", c_pszFile);
		return NULL;
	}

	pResource = InsertResourcePointer(dwFileCRC, newFunc(c_pszFile));
	return pResource;
}

CResource * CResourceManager::FindResourcePointer(DWORD dwFileCRC)
{
	TResourcePointerMap::iterator itor = m_pResMap.find(dwFileCRC);

#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING)
	if (m_bPerformanceProfilingEnabled)
		RecordResourceRegistryLookup(m_pResMap.end() != itor);
#endif

	if (m_pResMap.end() == itor)
		return NULL;

	return itor->second;
}

bool CResourceManager::isResourcePointerData(DWORD dwFileCRC)
{
	TResourcePointerMap::iterator itor = m_pResMap.find(dwFileCRC);

	if (m_pResMap.end() == itor)
		return NULL;

	return (itor->second)->IsData();
}

DWORD CResourceManager::__GetFileCRC(const char * c_szFileName, const char ** c_ppszLowerFileName)
{
	static char s_szFullPathFileName[MAX_PATH];
	const char * src = c_szFileName;
	char * dst = s_szFullPathFileName;
	int	len = 0;

	while (src[len])
	{
		if (src[len]=='/')
			dst[len] = '\\';
		else
			dst[len] = (char) korean_tolower(src[len]);

		++len;
	}

	dst[len] = '\0';

	if (c_ppszLowerFileName)
		*c_ppszLowerFileName = &s_szFullPathFileName[0];

	return (GetCRC32(s_szFullPathFileName, len));
}

typedef struct SDumpData
{
	const char *	filename;
	float			KB;
	DWORD			cost;
} TDumpData;

bool DumpKBCompare(const TDumpData& lhs, const TDumpData& rhs)
{
	return (lhs.KB > rhs.KB) ? true : false;
}

bool DumpCostCompare(const TDumpData& lhs, const TDumpData& rhs)
{
	return (lhs.cost > rhs.cost) ? true : false;
}

struct FDumpPrint
{
	FILE * m_fp;
	static float m_totalKB;

	void operator () (TDumpData & data)
	{
		m_totalKB += data.KB;
		fprintf(m_fp, "%6.1f %s\n", data.KB, data.filename);
	}
};

float FDumpPrint::m_totalKB;

struct FDumpCostPrint
{
	FILE * m_fp;

	void operator() (TDumpData & data)
	{
		fprintf(m_fp, "%-4d %s\n", data.cost, data.filename);
	}
};

void CResourceManager::DumpFileListToTextFile(const char* c_szFileName)
{
	std::vector<TDumpData> dumpVector;

	for (TResourcePointerMap::iterator i = m_pResMap.begin(); i != m_pResMap.end(); ++i)
	{
		CResource* pResource = i->second;
		TDumpData data;

		if (pResource->IsEmpty())
			continue;

		data.filename = pResource->GetFileName();

		int filesize;

		const char * ext = strrchr(data.filename, '.');

		if (pResource->IsType(CGraphicImage::Type()) && strnicmp(ext, ".sub", 4))
			filesize = ((CGraphicImage*) pResource)->GetWidth() * ((CGraphicImage*) pResource)->GetHeight() * 4;
		else
		{
			FILE * fp2 = fopen(data.filename, "rb");

			if (fp2)
			{
				fseek(fp2, 0L, SEEK_END);
				filesize = ftell(fp2);
				fclose(fp2);
			}
			else
				filesize = 0;
		}

		data.KB = (float) filesize / (float) 1024;
		data.cost = pResource->GetLoadCostMilliSecond();

		dumpVector.emplace_back(data);
	}

	FILE * fp = fopen(c_szFileName, "w");

	if (fp)
	{
		std::sort(dumpVector.begin(), dumpVector.end(), DumpKBCompare);

		FDumpPrint DumpPrint;
		DumpPrint.m_fp = fp;
		DumpPrint.m_totalKB = 0;

		std::for_each(dumpVector.begin(), dumpVector.end(), DumpPrint);
		fprintf(fp,	"total: %.2fmb", DumpPrint.m_totalKB / 1024.0f);

		FDumpCostPrint DumpCostPrint;
		DumpCostPrint.m_fp = fp;

		std::sort(dumpVector.begin(), dumpVector.end(), DumpCostCompare);
		std::for_each(dumpVector.begin(), dumpVector.end(), DumpCostPrint);
		fprintf(fp,	"total: %.2fmb", DumpPrint.m_totalKB / 1024.0f);

		fclose(fp);
	}
}

bool CResourceManager::IsFileExist(const char * c_szFileName)
{
	return CEterPackManager::Instance().isExist(c_szFileName);
}

void CResourceManager::Update()
{
	DWORD CurrentTime = ELTimer_GetMSec();
	CResource * pResource;
	int Count = 0;
#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING)
	unsigned __int64 ullUpdateStart = 0;
	unsigned __int64 ullDeletingScanStart = 0;
	if (m_bPerformanceProfilingEnabled)
	{
		ullUpdateStart = GetPerformanceCounter();
		ullDeletingScanStart = ullUpdateStart;
		++m_kPerformanceStats.ullResourceUpdateCalls;
	}
#endif

#ifdef ENABLE_RESOURCE_DELETING_FAST_PATH
	if (m_bHasLastDeletingUpdateTime && CurrentTime < m_dwLastDeletingUpdateTime)
	{
		// ELTimer_GetMSec() wrapped or was reset; keep the original scan semantics.
		m_bDeletingDeadlineAmbiguous = true;
		m_bEarliestDeletingResourceTimeValid = false;
	}
	m_dwLastDeletingUpdateTime = CurrentTime;
	m_bHasLastDeletingUpdateTime = true;

	bool bDeletingMinimumRemoved = false;
	bool bSkipDeletingScan = m_ResourceDeletingMap.empty();
	if (!bSkipDeletingScan && !m_bDeletingDeadlineAmbiguous && m_bEarliestDeletingResourceTimeValid && CurrentTime < m_dwEarliestDeletingResourceTime)
	{
		bSkipDeletingScan = true;
#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING)
		if (m_bPerformanceProfilingEnabled)
			++m_kPerformanceStats.ullDeletingFastPathSkips;
#endif
	}
#endif

	bool bDeletingScanPerformed = true;
#ifdef ENABLE_RESOURCE_DELETING_FAST_PATH
	bDeletingScanPerformed = !bSkipDeletingScan;
#endif
	if (bDeletingScanPerformed)
	{
	TResourceDeletingMap::iterator itor = m_ResourceDeletingMap.begin();

	while (itor != m_ResourceDeletingMap.end())
	{
		pResource = itor->first;

#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING)
		if (m_bPerformanceProfilingEnabled)
			++m_kPerformanceStats.ullResourceDeletingEntriesChecked;
#endif

		if (CurrentTime >= itor->second)
		{
#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING)
			if (m_bPerformanceProfilingEnabled)
				++m_kPerformanceStats.ullResourceDeletingExpiredEntries;
#endif
			if (pResource->canDestroy())
			{
				//Tracef("Resource Clear %s\n", pResource->GetFileName());
				#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING)
				if (m_bPerformanceProfilingEnabled)
					++m_kPerformanceStats.ullResourceDeletingClearedResources;
				#endif
				pResource->Clear();

			}

			#ifdef ENABLE_RESOURCE_DELETING_FAST_PATH
			if (m_bEarliestDeletingResourceTimeValid && itor->second == m_dwEarliestDeletingResourceTime)
				bDeletingMinimumRemoved = true;
			#endif
			itor = m_ResourceDeletingMap.erase(itor);

			if (++Count >= c_DeletingCountPerFrame)
				break;
		}
		else
			++itor;
	}
	}

#ifdef ENABLE_RESOURCE_DELETING_FAST_PATH
	if (m_ResourceDeletingMap.empty())
	{
		m_dwEarliestDeletingResourceTime = 0;
		m_bEarliestDeletingResourceTimeValid = false;
		m_bDeletingDeadlineAmbiguous = false;
	}
	else if (!m_bDeletingDeadlineAmbiguous && (!m_bEarliestDeletingResourceTimeValid || bDeletingMinimumRemoved))
	{
		__RebuildDeletingResourceDeadline();
#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING)
		if (m_bPerformanceProfilingEnabled)
			++m_kPerformanceStats.ullDeletingDeadlineRebuilds;
#endif
	}
#endif

#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING)
	if (m_bPerformanceProfilingEnabled)
		m_kPerformanceStats.ullResourceDeletingScanTimeMicroseconds += GetPerformanceTimeMicroseconds(ullDeletingScanStart, GetPerformanceCounter());
#endif

	ProcessBackgroundLoading();

#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING)
	if (m_bPerformanceProfilingEnabled)
	{
		const unsigned __int64 ullUpdateTime = GetPerformanceTimeMicroseconds(ullUpdateStart, GetPerformanceCounter());
		m_kPerformanceStats.ullResourceUpdateTimeMicroseconds += ullUpdateTime;
		if (ullUpdateTime > m_kPerformanceStats.ullResourceUpdateWorstMicroseconds)
			m_kPerformanceStats.ullResourceUpdateWorstMicroseconds = ullUpdateTime;
	}
#endif
}

void CResourceManager::ReserveDeletingResource(CResource * pResource)
{
	DWORD dwCurrentTime = ELTimer_GetMSec();
	const DWORD dwDeletingTime = dwCurrentTime + c_Deleting_Wait_Time;
	std::pair<TResourceDeletingMap::iterator, bool> result = m_ResourceDeletingMap.emplace(pResource, dwDeletingTime);
#ifdef ENABLE_RESOURCE_DELETING_FAST_PATH
	if (result.second)
	{
		if (dwDeletingTime < dwCurrentTime)
		{
			// A wrapped deadline cannot safely drive the fast-path comparison.
			m_bDeletingDeadlineAmbiguous = true;
			m_bEarliestDeletingResourceTimeValid = false;
		}
		else if (!m_bDeletingDeadlineAmbiguous && (!m_bEarliestDeletingResourceTimeValid || dwDeletingTime < m_dwEarliestDeletingResourceTime))
		{
			m_dwEarliestDeletingResourceTime = dwDeletingTime;
			m_bEarliestDeletingResourceTimeValid = true;
		}
	}
#endif
}

CResourceManager::CResourceManager()
{
#ifdef ENABLE_RESOURCE_DELETING_FAST_PATH
	m_dwEarliestDeletingResourceTime = 0;
	m_dwLastDeletingUpdateTime = 0;
	m_bEarliestDeletingResourceTimeValid = false;
	m_bHasLastDeletingUpdateTime = false;
	m_bDeletingDeadlineAmbiguous = false;
#endif
#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING)
	m_bPerformanceProfilingEnabled = false;
	ResetPerformanceStats();
#endif

	//ms_loadingThread.Create(0);
}

CResourceManager::~CResourceManager()
{
	Destroy();
#if defined(__BL_GR2_FILE_LOAD_IMPROVE__)
	for (TResourceGrannyCacheMap::const_iterator it = m_pGrannyCacheMap.begin(); it != m_pGrannyCacheMap.end(); ++it)
	{
		granny_file* grnFile = it->second;
		if (!grnFile)
			continue;

		GrannyFreeFileSection(grnFile, GrannyStandardRigidVertexSection);
		GrannyFreeFileSection(grnFile, GrannyStandardRigidIndexSection);
		GrannyFreeFileSection(grnFile, GrannyStandardDeformableIndexSection);
		GrannyFreeFileSection(grnFile, GrannyStandardTextureSection);
		GrannyFreeFile(grnFile);
	}
	m_pGrannyCacheMap.clear();
#endif


	//ms_loadingThread.Shutdown();
}


#if defined(__BL_GR2_FILE_LOAD_IMPROVE__)
bool CResourceManager::LoadGraphicThing(CGraphicThing* pResource, int iSize, const void* c_pvBuf, const std::string& sFileName)
{
#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING)
	unsigned __int64 ullLoadStart = 0;
	const bool bProfilingEnabled = m_bPerformanceProfilingEnabled;
	if (bProfilingEnabled)
	{
		ullLoadStart = GetPerformanceCounter();
		RecordGrannyInputBytes(iSize > 0 ? static_cast<unsigned __int64>(iSize) : 0);
	}
#endif

	if (!pResource)
		return false;
	
	if (!c_pvBuf)
		return false;

	TResourceGrannyCacheMap::const_iterator it = m_pGrannyCacheMap.find(sFileName);
	if (it != m_pGrannyCacheMap.end())
	{
		#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING)
		if (bProfilingEnabled)
			RecordGrannyCacheLookup(true);
		#endif
		const bool bLoadSuccess = pResource->LoadNew(it->second, true);
		#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING)
		if (bProfilingEnabled)
			RecordGrannyLoad(GetPerformanceTimeMicroseconds(ullLoadStart, GetPerformanceCounter()), sFileName.c_str(), !bLoadSuccess);
		#endif
		return bLoadSuccess;
	}

	#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING)
	if (bProfilingEnabled)
		RecordGrannyCacheLookup(false);
	#endif

	const DWORD dwCurrentTime = ELTimer_GetMSec();
	#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING)
	unsigned __int64 ullGrannyReadStart = 0;
	if (bProfilingEnabled)
		ullGrannyReadStart = GetPerformanceCounter();
	#endif
	
	granny_file* pgrnFile = GrannyReadEntireFileFromMemory(iSize, (void*)c_pvBuf);
	#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING)
	if (bProfilingEnabled)
		RecordGrannyRead(GetPerformanceTimeMicroseconds(ullGrannyReadStart, GetPerformanceCounter()));
	#endif
	if (!pgrnFile)
	{
		#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING)
		if (bProfilingEnabled)
			RecordGrannyLoad(GetPerformanceTimeMicroseconds(ullLoadStart, GetPerformanceCounter()), sFileName.c_str(), true);
		#endif
		return false;
	}

	const bool bCacheFile = (ELTimer_GetMSec() - dwCurrentTime) >= 2;
	const bool bLoadSuccess = pResource->LoadNew(pgrnFile, bCacheFile);
	if (!bLoadSuccess)
	{
		// LoadNew leaves cached files owned by ResourceManager; this file is not cached yet.
		if (bCacheFile)
			GrannyFreeFile(pgrnFile);

		#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING)
		if (bProfilingEnabled)
			RecordGrannyLoad(GetPerformanceTimeMicroseconds(ullLoadStart, GetPerformanceCounter()), sFileName.c_str(), true);
		#endif
		return false;
	}

	if (bCacheFile)
	{
		m_pGrannyCacheMap.insert(TResourceGrannyCacheMap::value_type(sFileName, pgrnFile));
	}

	#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING)
	if (bProfilingEnabled)
		RecordGrannyLoad(GetPerformanceTimeMicroseconds(ullLoadStart, GetPerformanceCounter()), sFileName.c_str(), false);
	#endif

	return true;
}
#endif
