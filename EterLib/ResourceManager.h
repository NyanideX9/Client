#pragma once

#include "Resource.h"
#include "FileLoaderThread.h"

#include <set>
#include <map>
#include <string>

#include "../UserInterface/Locale_inc.h"
#if defined(__BL_GR2_FILE_LOAD_IMPROVE__)
#include "../EterGrnLib/Thing.h"
#endif

#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING)
struct TResourcePerformanceStats
{
	DWORD dwResourceRegistryEntries;
	DWORD dwResourceCacheEntries;
	DWORD dwGrannyCacheEntries;
	DWORD dwResourceDeletingEntries;

	unsigned __int64 ullResourceRegistryHits;
	unsigned __int64 ullResourceRegistryMisses;
	unsigned __int64 ullResourcePayloadHits;
	unsigned __int64 ullResourcePayloadMisses;
	unsigned __int64 ullResourceLoadOperations;
	unsigned __int64 ullResourceLoadFailures;
	char szLastResourceLoadFailurePath[256];
	char szLastResourceLoadFailureType[64];
	char szLastResourceLoadFailureStage[32];
	char szLastResourceLoadFailureParent[256];
	unsigned __int64 ullResourceClearOperations;

	unsigned __int64 ullResourceUpdateCalls;
	unsigned __int64 ullResourceDeletingEntriesChecked;
	unsigned __int64 ullResourceDeletingExpiredEntries;
	unsigned __int64 ullResourceDeletingClearedResources;
	unsigned __int64 ullResourceDeletingScanTimeMicroseconds;
	unsigned __int64 ullDeletingFastPathSkips;
	unsigned __int64 ullDeletingDeadlineRebuilds;
	unsigned __int64 ullResourceUpdateTimeMicroseconds;
	unsigned __int64 ullResourceUpdateWorstMicroseconds;

	unsigned __int64 ullPackReadTimeMicroseconds;
	unsigned __int64 ullPackReadWorstMicroseconds;
	unsigned __int64 ullGrannyPackReadTimeMicroseconds;
	unsigned __int64 ullGrannyPackReadWorstMicroseconds;

	unsigned __int64 ullGrannyCacheHits;
	unsigned __int64 ullGrannyCacheMisses;
	unsigned __int64 ullGrannyInputBytes;
	unsigned __int64 ullGrannyLoadOperations;
	unsigned __int64 ullGrannyLoadFailures;
	unsigned __int64 ullGrannyReadTimeMicroseconds;
	unsigned __int64 ullGrannyReadWorstMicroseconds;
	unsigned __int64 ullGrannyLoadTimeMicroseconds;
	unsigned __int64 ullGrannyLoadWorstMicroseconds;
	char szSlowestGrannyFile[256];

	DWORD dwPreCachePendingTasks;
	unsigned __int64 ullPreCacheQueuedTasks;
	unsigned __int64 ullPreCacheDuplicatesSkipped;
	unsigned __int64 ullPreCacheBudgetDeferrals;
	unsigned __int64 ullPreCacheForcedProgress;
	unsigned __int64 ullPreCacheExecutedTasks;
	unsigned __int64 ullPreCacheFrameTimeMicroseconds;
	unsigned __int64 ullPreCacheTaskTimeMicroseconds;
	unsigned __int64 ullPreCacheTaskWorstMicroseconds;
	unsigned __int64 ullPreCacheTasksOver1ms;
	unsigned __int64 ullPreCacheTasksOver2ms;
	unsigned __int64 ullPreCacheTasksOver4ms;
	unsigned __int64 ullPreCacheTasksOver8ms;
	unsigned __int64 ullPreCacheTasksOver16ms;
	unsigned __int64 ullRace112ManifestEnqueueTimeMicroseconds;
	unsigned __int64 ullRace112DataLoadCalls;
	unsigned __int64 ullRace112DataLoadTimeMicroseconds;
	unsigned __int64 ullRace112DataLoadWorstMicroseconds;

	unsigned __int64 ullAreaObjectScans;
	unsigned __int64 ullAreaObjectEntriesChecked;
	unsigned __int64 ullAreaObjectScanTimeMicroseconds;
	unsigned __int64 ullAreaObjectScanWorstMicroseconds;
	unsigned __int64 ullAreaObjectInstancesCreated;
	unsigned __int64 ullAreaObjectInstancesDestroyed;
	unsigned __int64 ullAreaObjectCreateTimeMicroseconds;
	unsigned __int64 ullAreaObjectDestroyTimeMicroseconds;

	DWORD dwOfflineShopPendingTasks;
	unsigned __int64 ullOfflineShopExecutedTasks;
	unsigned __int64 ullOfflineShopTaskTimeMicroseconds;
	unsigned __int64 ullOfflineShopTaskWorstMicroseconds;
};
#endif

class CResourceManager : public CSingleton<CResourceManager>
{
	public:
		CResourceManager();
		virtual ~CResourceManager();

		void		LoadStaticCache(const char* c_szFileName);
		void		PreloadResource(const char* c_szFileName);
		void		DestroyDeletingList();
		void		Destroy();

		void		BeginThreadLoading();
		void		EndThreadLoading();

		CResource *	InsertResourcePointer(DWORD dwFileCRC, CResource* pResource);
		CResource *	FindResourcePointer(DWORD dwFileCRC);
		CResource *	GetResourcePointer(const char * c_szFileName);
		CResource *	GetTypeResourcePointer(const char * c_szFileName, int iType=-1);

		bool		isResourcePointerData(DWORD dwFileCRC);

		void		RegisterResourceNewFunctionPointer(const char* c_szFileExt, CResource* (*pResNewFunc)(const char* c_szFileName));
		void		RegisterResourceNewFunctionByTypePointer(int iType, CResource* (*pNewFunc) (const char* c_szFileName));

		void		DumpFileListToTextFile(const char* c_szFileName);
		bool		IsFileExist(const char * c_szFileName);

		void		Update();
		void		ReserveDeletingResource(CResource * pResource);
#if defined(__BL_GR2_FILE_LOAD_IMPROVE__)
		bool		LoadGraphicThing(CGraphicThing* pResource, int iSize, const void* c_pvBuf, const std::string& sFileName);
#endif

#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING)
		static unsigned __int64 GetPerformanceCounter();
		static unsigned __int64 GetPerformanceTimeMicroseconds(unsigned __int64 ullStart, unsigned __int64 ullEnd);

		void		SetPerformanceProfilingEnabled(bool bEnabled);
		bool		IsPerformanceProfilingEnabled() const;
		void		ResetPerformanceStats();
		void		GetPerformanceStats(TResourcePerformanceStats* pStats) const;

		void		RecordResourceRegistryLookup(bool bHit);
		void		RecordResourcePayloadLookup(bool bHit);
		void		RecordResourceLoad();
		void		RecordResourceLoadFailure(const char* c_szFileName, const char* c_szType, const char* c_szStage, const char* c_szParent);
		void		RecordResourceClear();
		void		RecordPackRead(unsigned __int64 ullElapsedMicroseconds);
		void		RecordGrannyPackRead(unsigned __int64 ullElapsedMicroseconds);
		void		RecordGrannyCacheLookup(bool bHit);
		void		RecordGrannyInputBytes(unsigned __int64 ullBytes);
		void		RecordGrannyLoad(unsigned __int64 ullElapsedMicroseconds, const char* c_szFileName, bool bFailed);
		void		RecordGrannyRead(unsigned __int64 ullElapsedMicroseconds);
		void		RecordPreCacheQueued();
		void		RecordPreCacheDuplicate();
		void		RecordPreCacheBudgetDeferral();
		void		RecordPreCacheForcedProgress();
		void		RecordRace112ManifestEnqueue(unsigned __int64 ullElapsedMicroseconds);
		void		RecordRace112DataLoad(unsigned __int64 ullElapsedMicroseconds);
		void		SetPreCacheFrameTime(unsigned __int64 ullElapsedMicroseconds);
		void		RecordPreCacheTask(unsigned __int64 ullElapsedMicroseconds);
		void		SetPreCachePendingTasks(DWORD dwCount);
		void		RecordAreaObjectScan(unsigned __int64 ullElapsedMicroseconds, unsigned __int64 ullEntriesChecked);
		void		RecordAreaObjectCreated(unsigned __int64 ullElapsedMicroseconds);
		void		RecordAreaObjectDestroyed(unsigned __int64 ullElapsedMicroseconds);
		void		RecordOfflineShopTask(unsigned __int64 ullElapsedMicroseconds);
		void		SetOfflineShopPendingTasks(DWORD dwCount);
#endif


	public:
		void		ProcessBackgroundLoading();
		void		PushBackgroundLoadingSet(std::set<std::string> & LoadingSet);

	protected:
		void		__DestroyDeletingResourceMap();
		void		__RebuildDeletingResourceDeadline();
		void		__DestroyResourceMap();
		void		__DestroyCacheMap();

		DWORD		__GetFileCRC(const char * c_szFileName, const char ** c_pszLowerFile = NULL);



	protected:
		typedef std::map<DWORD,	CResource *>									TResourcePointerMap;
		typedef std::map<std::string, CResource* (*)(const char*)>				TResourceNewFunctionPointerMap;
		typedef std::map<int, CResource* (*)(const char*)>						TResourceNewFunctionByTypePointerMap;
		typedef std::map<CResource *, DWORD>									TResourceDeletingMap;
		typedef std::map<DWORD, std::string>									TResourceRequestMap;
		typedef std::map<long, CResource*>										TResourceRefDecreaseWaitingMap;
#if defined(__BL_GR2_FILE_LOAD_IMPROVE__)
		typedef std::map<std::string, granny_file*>								TResourceGrannyCacheMap;
#endif


	protected:
		TResourcePointerMap						m_pCacheMap;
		TResourcePointerMap						m_pResMap;
		TResourceNewFunctionPointerMap			m_pResNewFuncMap;
		TResourceNewFunctionByTypePointerMap	m_pResNewFuncByTypeMap;
		TResourceDeletingMap					m_ResourceDeletingMap;
#ifdef ENABLE_RESOURCE_DELETING_FAST_PATH
		DWORD									m_dwEarliestDeletingResourceTime;
		DWORD								m_dwLastDeletingUpdateTime;
		bool									m_bEarliestDeletingResourceTimeValid;
		bool									m_bHasLastDeletingUpdateTime;
		bool									m_bDeletingDeadlineAmbiguous;
#endif
		TResourceRequestMap						m_RequestMap;
		TResourceRequestMap						m_WaitingMap;
		TResourceRefDecreaseWaitingMap			m_pResRefDecreaseWaitingMap;
#if defined(__BL_GR2_FILE_LOAD_IMPROVE__)
		TResourceGrannyCacheMap					m_pGrannyCacheMap;
#endif

#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING)
		bool										m_bPerformanceProfilingEnabled;
		TResourcePerformanceStats				m_kPerformanceStats;
#endif

		static CFileLoaderThread				ms_loadingThread;
};
//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec
