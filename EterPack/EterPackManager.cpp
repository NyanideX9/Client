#include "StdAfx.h"

#include <io.h>
#include <assert.h>

#include "EterPackManager.h"
#include "EterPackPolicy_CSHybridCrypt.h"

#include "../eterBase/Debug.h"
#include "../eterBase/CRC32.h"

#define PATH_ABSOLUTE_YMIRWORK1	"d:/ymir work/"
#define PATH_ABSOLUTE_YMIRWORK2	"d:\\ymir work\\"

#ifdef __THEMIDA__
#include <ThemidaSDK.h>
#endif

#if defined(LOAD_FROM_D_FIX)
static bool __IsDenyYmirWorkPath(const char* c_szFileName)
{
	if (!c_szFileName || c_szFileName[0] == '\0' || c_szFileName[1] != ':')
		return false;

	if (strnicmp(c_szFileName, PATH_ABSOLUTE_YMIRWORK1, strlen(PATH_ABSOLUTE_YMIRWORK1)) == 0)
		return true;

	if (strnicmp(c_szFileName, PATH_ABSOLUTE_YMIRWORK2, strlen(PATH_ABSOLUTE_YMIRWORK2)) == 0)
		return true;

	return false;
}
#endif

#if defined(ENABLE_VFS_SHADOW_VALIDATION) || defined(ENABLE_VFS_RUNTIME)
static unsigned long g_ulVfsGetFromFileAttempts = 0;
static unsigned long g_ulVfsAccessProbes = 0;
static unsigned long g_ulVfsMetadataProbes = 0;
static unsigned long g_ulVfsDeniedLooseFallbacks = 0;
static unsigned long g_ulVfsCacheHits = 0;
static unsigned long g_ulVfsCacheBypasses = 0;

extern "C" void VfsResetFilesystemProbeCounters()
{
	g_ulVfsGetFromFileAttempts = 0;
	g_ulVfsAccessProbes = 0;
	g_ulVfsMetadataProbes = 0;
	g_ulVfsDeniedLooseFallbacks = 0;
	g_ulVfsCacheHits = 0;
	g_ulVfsCacheBypasses = 0;
}

extern "C" void VfsGetFilesystemProbeCounters(unsigned long* pulGetFromFile, unsigned long* pulAccess,
	unsigned long* pulMetadata, unsigned long* pulDenied, unsigned long* pulCacheHits,
	unsigned long* pulCacheBypasses)
{
	if (pulGetFromFile) *pulGetFromFile = g_ulVfsGetFromFileAttempts;
	if (pulAccess) *pulAccess = g_ulVfsAccessProbes;
	if (pulMetadata) *pulMetadata = g_ulVfsMetadataProbes;
	if (pulDenied) *pulDenied = g_ulVfsDeniedLooseFallbacks;
	if (pulCacheHits) *pulCacheHits = g_ulVfsCacheHits;
	if (pulCacheBypasses) *pulCacheBypasses = g_ulVfsCacheBypasses;
}
#endif

#if defined(ENABLE_VFS_RUNTIME)
static CEterPackManager::TVfsSelectedReadCallback g_pVfsSelectedReadCallback = NULL;
static CEterPackManager::TVfsSelectedReadCompleteCallback g_pVfsSelectedReadCompleteCallback = NULL;
static void* g_pVfsSelectedReadContext = NULL;
static thread_local bool g_bVfsSelectedReadError = false;
static thread_local bool g_bInsideVfsSelectedReadCallback = false;
static volatile LONG64 g_llVfsFinderLockWaitTicks = 0;
static volatile LONG64 g_llVfsFinderLockHoldTicks = 0;

extern "C" void VfsGetFinderLockTicks(LONG64* pWaitTicks, LONG64* pHoldTicks)
{
	if (pWaitTicks) *pWaitTicks = InterlockedCompareExchange64(&g_llVfsFinderLockWaitTicks, 0, 0);
	if (pHoldTicks) *pHoldTicks = InterlockedCompareExchange64(&g_llVfsFinderLockHoldTicks, 0, 0);
}

void CEterPackManager::SetVfsSelectedReadCallback(TVfsSelectedReadCallback pCallback,
	TVfsSelectedReadCompleteCallback pCompleteCallback, void* pContext)
{
	EnterCriticalSection(&m_csFinder);
	g_pVfsSelectedReadCallback = pCallback;
	g_pVfsSelectedReadCompleteCallback = pCompleteCallback;
	g_pVfsSelectedReadContext = pContext;
	LeaveCriticalSection(&m_csFinder);
}
#endif

CEterPack* CEterPackManager::FindPack(const char* c_szPathName)
{
	std::string strFileName;

	if (0 == ConvertFileName(c_szPathName, strFileName))
	{
		return &m_RootPack;
	}
	else
	{
		for (TEterPackMap::iterator itor = m_DirPackMap.begin(); itor != m_DirPackMap.end(); ++itor)
		{
			const std::string & c_rstrName = itor->first;
			CEterPack * pEterPack = itor->second;

			if (CompareName(c_rstrName.c_str(), c_rstrName.length(), strFileName.c_str()))
			{
				return pEterPack;
			}
		}
	}

	return NULL;
}

void CEterPackManager::SetCacheMode()
{
	m_isCacheMode=true;
}

void CEterPackManager::SetRelativePathMode()
{
	m_bTryRelativePath = true;
}

int CEterPackManager::ConvertFileName(const char * c_szFileName, std::string & rstrFileName)
{
	rstrFileName = c_szFileName;
	stl_lowers(rstrFileName);

	int iCount = 0;

	for (DWORD i = 0; i < rstrFileName.length(); ++i)
	{
		if (rstrFileName[i] == '/')
			++iCount;
		else if (rstrFileName[i] == '\\')
		{
			rstrFileName[i] = '/';
			++iCount;
		}
	}

	return iCount;
}

bool CEterPackManager::CompareName(const char * c_szDirectoryName, DWORD /*dwLength*/, const char * c_szFileName)
{
	const char * c_pszSrc = c_szDirectoryName;
	const char * c_pszCmp = c_szFileName;

	while (*c_pszSrc)
	{
		if (*(c_pszSrc++) != *(c_pszCmp++))
			return false;

		if (!*c_pszCmp)
			return false;
	}

	return true;
}

void CEterPackManager::LoadStaticCache(const char* c_szFileName)
{
	if (!m_isCacheMode)
		return;

	std::string strFileName;
	if (0 == ConvertFileName(c_szFileName, strFileName))
	{
		return;
	}

	DWORD dwFileNameHash = GetCRC32(strFileName.c_str(), strFileName.length());

	boost::unordered_map<DWORD, SCache>::iterator f = m_kMap_dwNameKey_kCache.find(dwFileNameHash);
	if (m_kMap_dwNameKey_kCache.end() != f)
		return;

	CMappedFile kMapFile;
	const void* c_pvData;
	if (!Get(kMapFile, c_szFileName, &c_pvData))
		return;

	SCache kNewCache;
	kNewCache.m_dwBufSize = kMapFile.Size();
	kNewCache.m_abBufData = new BYTE[kNewCache.m_dwBufSize];
	memcpy(kNewCache.m_abBufData, c_pvData, kNewCache.m_dwBufSize);
	m_kMap_dwNameKey_kCache.insert(boost::unordered_map<DWORD, SCache>::value_type(dwFileNameHash, kNewCache));
}

#ifdef ENABLE_FAST_WARP
bool CEterPackManager::StoreTransientCache(const char* c_szFileName, BYTE* pData, DWORD dwSize)
{
	if (!c_szFileName || !pData || !dwSize)
	{
		delete [] pData;
		return false;
	}

	std::string strFileName;
	if (0 == ConvertFileName(c_szFileName, strFileName))
	{
		delete [] pData;
		return false;
	}

	const DWORD dwFileNameHash = GetCRC32(strFileName.c_str(), strFileName.length());
	EnterCriticalSection(&m_csFinder);

	if (m_kMap_dwNameKey_kCache.find(dwFileNameHash) != m_kMap_dwNameKey_kCache.end())
	{
		LeaveCriticalSection(&m_csFinder);
		delete [] pData;
		return true;
	}

	SCache kNewCache;
	kNewCache.m_dwBufSize = dwSize;
	kNewCache.m_abBufData = pData;
	m_kMap_dwNameKey_kCache.insert(boost::unordered_map<DWORD, SCache>::value_type(dwFileNameHash, kNewCache));
	m_vecTransientCacheKeys.push_back(dwFileNameHash);

	LeaveCriticalSection(&m_csFinder);
	return true;
}

void CEterPackManager::ClearTransientCache()
{
	EnterCriticalSection(&m_csFinder);

	for (std::vector<DWORD>::const_iterator it = m_vecTransientCacheKeys.begin(); it != m_vecTransientCacheKeys.end(); ++it)
	{
		boost::unordered_map<DWORD, SCache>::iterator cache = m_kMap_dwNameKey_kCache.find(*it);
		if (cache == m_kMap_dwNameKey_kCache.end())
			continue;

		delete [] cache->second.m_abBufData;
		m_kMap_dwNameKey_kCache.erase(cache);
	}

	m_vecTransientCacheKeys.clear();
	LeaveCriticalSection(&m_csFinder);
}
#endif

CEterPackManager::SCache* CEterPackManager::__FindCache(DWORD dwFileNameHash)
{
	boost::unordered_map<DWORD, SCache>::iterator f=m_kMap_dwNameKey_kCache.find(dwFileNameHash);
	if (m_kMap_dwNameKey_kCache.end()==f)
		return NULL;

	return &f->second;
}

void	CEterPackManager::__ClearCacheMap()
{
	boost::unordered_map<DWORD, SCache>::iterator i;

	for (i = m_kMap_dwNameKey_kCache.begin(); i != m_kMap_dwNameKey_kCache.end(); ++i)
		delete [] i->second.m_abBufData;

	m_kMap_dwNameKey_kCache.clear();
}

struct TimeChecker
{
	TimeChecker(const char* name) : name(name)
	{
		baseTime = timeGetTime();
	}
	~TimeChecker()
	{
		printf("load %s (%d)\n", name, timeGetTime() - baseTime);
	}

	const char* name;
	DWORD baseTime;
};

bool CEterPackManager::Get(CMappedFile & rMappedFile, const char * c_szFileName, LPCVOID * pData)
{
	//TimeChecker timeChecker(c_szFileName);
	//Logf(1, "Load %s\n", c_szFileName);
	if (m_iSearchMode == SEARCH_FILE_FIRST)
	{
		if (GetFromFile(rMappedFile, c_szFileName, pData))
		{
			return true;
		}

		return GetFromPack(rMappedFile, c_szFileName, pData);
	}

#if defined(ENABLE_VFS_RUNTIME)
	g_bVfsSelectedReadError = false;
#endif
	if (GetFromPack(rMappedFile, c_szFileName, pData))
	{
		return true;
	}
	#if defined(ENABLE_VFS_RUNTIME)
	if (g_bVfsSelectedReadError)
		return false;
	#endif

#if defined(LOAD_FROM_D_FIX)
	if (__IsDenyYmirWorkPath(c_szFileName))
	{
		#if defined(ENABLE_VFS_SHADOW_VALIDATION) || defined(ENABLE_VFS_RUNTIME)
		++g_ulVfsDeniedLooseFallbacks;
		#endif
		return false;
	}
#endif

	return GetFromFile(rMappedFile, c_szFileName, pData);
}

struct FinderLock
{
	FinderLock(CRITICAL_SECTION& cs, bool trackVfs = false) : p_cs(&cs), b_trackVfs(trackVfs)
	{
		#if defined(ENABLE_VFS_RUNTIME)
		if (b_trackVfs) QueryPerformanceCounter(&qpcBefore);
		#endif
		EnterCriticalSection(p_cs);
		#if defined(ENABLE_VFS_RUNTIME)
		if (b_trackVfs)
		{
			QueryPerformanceCounter(&qpcEntered);
			InterlockedExchangeAdd64(&g_llVfsFinderLockWaitTicks, qpcEntered.QuadPart - qpcBefore.QuadPart);
		}
		#endif
	}

	~FinderLock()
	{
		#if defined(ENABLE_VFS_RUNTIME)
		if (b_trackVfs)
		{
			LARGE_INTEGER now;
			QueryPerformanceCounter(&now);
			InterlockedExchangeAdd64(&g_llVfsFinderLockHoldTicks, now.QuadPart - qpcEntered.QuadPart);
		}
		#endif
		LeaveCriticalSection(p_cs);
	}

	CRITICAL_SECTION* p_cs;
	bool b_trackVfs;
	#if defined(ENABLE_VFS_RUNTIME)
	LARGE_INTEGER qpcBefore;
	LARGE_INTEGER qpcEntered;
	#endif
};

CEterPackManager::EMetadataResolveStatus CEterPackManager::__ResolvePackMetadata(const std::string& c_rstNormalizedFileName, SResourceMetadata * pMetadata)
{
	if (c_rstNormalizedFileName.empty())
		return METADATA_RESOLVE_NOT_FOUND;

	TEterPackIndex * pIndex = NULL;
	CEterPack * pPack = NULL;

	if (c_rstNormalizedFileName.find('/') == std::string::npos)
	{
		const DWORD dwFileNameHash = GetCRC32(c_rstNormalizedFileName.c_str(), c_rstNormalizedFileName.length());
		TDataPositionMap& rkIndexMap = m_RootPack.GetIndexMap();
		TDataPositionMap::iterator it = rkIndexMap.find(dwFileNameHash);

		if (it == rkIndexMap.end())
			return METADATA_RESOLVE_NOT_FOUND;

		pIndex = it->second;
		pPack = &m_RootPack;

		// CEterPack::Get() resolves root entries by CRC only.
		if (!pIndex || strcmp(pIndex->filename, c_rstNormalizedFileName.c_str()) != 0)
			return METADATA_RESOLVE_AMBIGUOUS;
	}
	else
	{
		const DWORD dwFileNameHash = GetCRC32(c_rstNormalizedFileName.c_str(), c_rstNormalizedFileName.length());
		SCache * pCache = __FindCache(dwFileNameHash);

		// GetFromPack() serves this cache before consulting the file dictionary,
		// but the cache key has no source path or pack provenance.
		if (pCache)
			return METADATA_RESOLVE_UNSUPPORTED;

		CEterFileDict::Item * pFileItem = m_FileDict.GetItem(dwFileNameHash, c_rstNormalizedFileName.c_str());
		if (!pFileItem || !pFileItem->pkPack || !pFileItem->pkInfo)
			return METADATA_RESOLVE_NOT_FOUND;

		pIndex = pFileItem->pkInfo;
		pPack = pFileItem->pkPack;
	}

	if (!pIndex || !pPack)
		return METADATA_RESOLVE_UNSUPPORTED;

	pMetadata->eSourceType = METADATA_SOURCE_PACK;
	pMetadata->lIndexId = static_cast<LONG>(pIndex->id);
	pMetadata->lReservedDataSize = static_cast<LONG>(pIndex->real_data_size);
	pMetadata->lStoredDataSize = static_cast<LONG>(pIndex->data_size);
	pMetadata->lDataPosition = static_cast<LONG>(pIndex->data_position);
	pMetadata->dwIndexFilenameCRC = pIndex->filename_crc;
	pMetadata->byCompressionType = static_cast<BYTE>(pIndex->compressed_type);

	const char * c_szPackName = pPack->GetDBName();
	if (!c_szPackName)
		return METADATA_RESOLVE_UNSUPPORTED;
	const char * c_szPackNameEnd = static_cast<const char *>(memchr(c_szPackName, '\0', sizeof(pMetadata->szPackName)));
	if (!c_szPackNameEnd)
		return METADATA_RESOLVE_UNSUPPORTED;
	memcpy(pMetadata->szPackName, c_szPackName, c_szPackNameEnd - c_szPackName + 1);

#ifdef CHECKSUM_CHECK_MD5
	pMetadata->eChecksumType = METADATA_CHECKSUM_STORED_MD5;
	memcpy(pMetadata->abStoredDataMD5, pIndex->MD5Digest, sizeof(pMetadata->abStoredDataMD5));
#else
	pMetadata->eChecksumType = METADATA_CHECKSUM_STORED_CRC32;
	pMetadata->dwStoredDataCRC32 = pIndex->data_crc;
#endif

	// Pack checksums cover stored bytes. Get2 verifies them for SECURITY,
	// PANAMA and ZSTD entries; COMPRESS/NONE/HYBRIDCRYPT are not verified here.
	pMetadata->bChecksumVerifiedByGet =
		(pIndex->compressed_type == COMPRESSED_TYPE_SECURITY ||
		 pIndex->compressed_type == COMPRESSED_TYPE_PANAMA ||
		 pIndex->compressed_type == COMPRESSED_TYPE_ZSTD);

	return METADATA_RESOLVE_FOUND;
}

CEterPackManager::EMetadataResolveStatus CEterPackManager::ResolveResourceMetadata(const char * c_szFileName, SResourceMetadata * pMetadata)
{
	if (!pMetadata)
		return METADATA_RESOLVE_UNSUPPORTED;

	memset(pMetadata, 0, sizeof(*pMetadata));
	pMetadata->eStatus = METADATA_RESOLVE_UNSUPPORTED;

	if (!c_szFileName || !c_szFileName[0])
		return pMetadata->eStatus;
	const int iSearchMode = m_iSearchMode;

	std::string strNormalizedFileName;
	ConvertFileName(c_szFileName, strNormalizedFileName);
	if (strNormalizedFileName.empty() || strNormalizedFileName.length() > MAX_PATH)
		return pMetadata->eStatus;

	memcpy(pMetadata->szNormalizedPath, strNormalizedFileName.c_str(), strNormalizedFileName.length() + 1);

	WIN32_FILE_ATTRIBUTE_DATA fileInfo;
	bool bProbeLooseMetadata = true;
#if defined(LOAD_FROM_D_FIX)
	if (iSearchMode == SEARCH_PACK_FIRST && __IsDenyYmirWorkPath(c_szFileName))
		bProbeLooseMetadata = false;
#endif
	bool bLooseFileExists = false;
	if (bProbeLooseMetadata)
	{
		#if defined(ENABLE_VFS_SHADOW_VALIDATION) || defined(ENABLE_VFS_RUNTIME)
		++g_ulVfsMetadataProbes;
		#endif
		bLooseFileExists = GetFileAttributesExA(c_szFileName, GetFileExInfoStandard, &fileInfo) &&
			(fileInfo.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0;
	}
	if (bLooseFileExists)
	{
		pMetadata->dwLooseSizeLow = fileInfo.nFileSizeLow;
		pMetadata->dwLooseSizeHigh = fileInfo.nFileSizeHigh;
		pMetadata->ftLooseLastWrite = fileInfo.ftLastWriteTime;
	}

	EMetadataResolveStatus ePackStatus;
	{
		FinderLock lock(m_csFinder);
		ePackStatus = __ResolvePackMetadata(strNormalizedFileName, pMetadata);
	}

	bool bLooseFileAllowed = true;
#if defined(LOAD_FROM_D_FIX)
	if (iSearchMode == SEARCH_PACK_FIRST && __IsDenyYmirWorkPath(c_szFileName))
		bLooseFileAllowed = false;
#endif

	if (iSearchMode == SEARCH_FILE_FIRST)
	{
		if (bLooseFileExists)
		{
			pMetadata->eSourceType = METADATA_SOURCE_LOOSE_FILE;
			if (ePackStatus != METADATA_RESOLVE_NOT_FOUND)
			{
				pMetadata->bFallbackSourcePossible = true;
				pMetadata->bIsUnambiguous = false;
				ePackStatus = METADATA_RESOLVE_AMBIGUOUS;
			}
			else
			{
				pMetadata->eSourceType = METADATA_SOURCE_LOOSE_FILE;
				ePackStatus = METADATA_RESOLVE_FOUND;
				pMetadata->bIsUnambiguous = true;
			}
		}
		else if (ePackStatus == METADATA_RESOLVE_FOUND)
		{
			pMetadata->bIsUnambiguous = true;
		}
	}
	else
	{
		if (ePackStatus == METADATA_RESOLVE_FOUND)
		{
			if (bLooseFileExists && bLooseFileAllowed)
			{
				pMetadata->bFallbackSourcePossible = true;
				pMetadata->bIsUnambiguous = false;
				ePackStatus = METADATA_RESOLVE_AMBIGUOUS;
			}
			else
			{
				pMetadata->bIsUnambiguous = true;
			}
		}
		else if (ePackStatus == METADATA_RESOLVE_NOT_FOUND && bLooseFileExists && bLooseFileAllowed)
		{
			pMetadata->eSourceType = METADATA_SOURCE_LOOSE_FILE;
			pMetadata->eChecksumType = METADATA_CHECKSUM_NONE;
			ePackStatus = METADATA_RESOLVE_FOUND;
			pMetadata->bIsUnambiguous = true;
		}
		else if (ePackStatus == METADATA_RESOLVE_NOT_FOUND)
		{
			ePackStatus = METADATA_RESOLVE_NOT_FOUND;
		}
	}

	if (ePackStatus == METADATA_RESOLVE_FOUND && pMetadata->eSourceType == METADATA_SOURCE_LOOSE_FILE)
		pMetadata->eChecksumType = METADATA_CHECKSUM_NONE;
	if (ePackStatus == METADATA_RESOLVE_AMBIGUOUS)
	{
		pMetadata->eSourceType = METADATA_SOURCE_NONE;
		pMetadata->bIsUnambiguous = false;
	}

	pMetadata->eStatus = ePackStatus;
	return ePackStatus;
}

bool CEterPackManager::GetFromPack(CMappedFile & rMappedFile, const char * c_szFileName, LPCVOID * pData)
{
	FinderLock lock(m_csFinder, true);

	static std::string strFileName;

	if (0 == ConvertFileName(c_szFileName, strFileName))
	{
		#if defined(ENABLE_VFS_RUNTIME)
		DWORD dwFileNameHash = GetCRC32(strFileName.c_str(), strFileName.length());
		TDataPositionMap& rkIndexMap = m_RootPack.GetIndexMap();
		TDataPositionMap::iterator itRootIndex = rkIndexMap.find(dwFileNameHash);
		TEterPackIndex* pRootIndex = itRootIndex == rkIndexMap.end() ? NULL : itRootIndex->second;
		if (pRootIndex && g_pVfsSelectedReadCallback && !g_bInsideVfsSelectedReadCallback)
		{
			int iVfsResult = VFS_SELECTED_READ_NOT_HANDLED;
			g_bInsideVfsSelectedReadCallback = true;
			try
			{
				iVfsResult = g_pVfsSelectedReadCallback(&m_RootPack,
					GetPackGeneration(&m_RootPack), pRootIndex, strFileName.c_str(),
					rMappedFile, pData, g_pVfsSelectedReadContext);
			}
			catch (...)
			{
				iVfsResult = VFS_SELECTED_READ_ERROR;
			}
			g_bInsideVfsSelectedReadCallback = false;
			if (iVfsResult == VFS_SELECTED_READ_HANDLED)
				return true;
			if (iVfsResult == VFS_SELECTED_READ_ERROR)
			{
				g_bVfsSelectedReadError = true;
				return false;
			}
		}
		#endif
		bool r = m_RootPack.Get(rMappedFile, strFileName.c_str(), pData);
#if defined(ENABLE_VFS_RUNTIME)
		if (g_pVfsSelectedReadCompleteCallback && !g_bInsideVfsSelectedReadCallback)
		{
			g_bInsideVfsSelectedReadCallback = true;
			try
			{
				g_pVfsSelectedReadCompleteCallback(&m_RootPack,
					GetPackGeneration(&m_RootPack), pRootIndex,
					strFileName.c_str(), rMappedFile, pData ? *pData : NULL, r,
					g_pVfsSelectedReadContext);
			}
			catch (...)
			{
				// Diagnostics must not change the result of the legacy read.
			}
			g_bInsideVfsSelectedReadCallback = false;
		}
#endif
		return r;
	}
	else
	{
		DWORD dwFileNameHash = GetCRC32(strFileName.c_str(), strFileName.length());
		SCache* pkCache = __FindCache(dwFileNameHash);

		#if defined(ENABLE_VFS_RUNTIME)
		if (pkCache)
			++g_ulVfsCacheBypasses;
		#else
		if (pkCache)
		{
			#if defined(ENABLE_VFS_SHADOW_VALIDATION) || defined(ENABLE_VFS_RUNTIME)
			++g_ulVfsCacheHits;
			#endif
			rMappedFile.Link(pkCache->m_dwBufSize, pkCache->m_abBufData);
			#ifdef ENABLE_FAST_WARP
			if (pData)
				*pData = pkCache->m_abBufData;
#endif
			return true;
		}
		#endif

		CEterFileDict::Item* pkFileItem = m_FileDict.GetItem(dwFileNameHash, strFileName.c_str());

		if (pkFileItem)
			if (pkFileItem->pkPack)
			{
				#if defined(ENABLE_VFS_RUNTIME)
				if (g_pVfsSelectedReadCallback && !g_bInsideVfsSelectedReadCallback)
				{
					int iVfsResult = VFS_SELECTED_READ_NOT_HANDLED;
					g_bInsideVfsSelectedReadCallback = true;
					try
					{
						iVfsResult = g_pVfsSelectedReadCallback(pkFileItem->pkPack,
							GetPackGeneration(pkFileItem->pkPack), pkFileItem->pkInfo,
							strFileName.c_str(), rMappedFile, pData, g_pVfsSelectedReadContext);
					}
					catch (...)
					{
						iVfsResult = VFS_SELECTED_READ_ERROR;
					}
					g_bInsideVfsSelectedReadCallback = false;
					if (iVfsResult == VFS_SELECTED_READ_HANDLED)
						return true;
					if (iVfsResult == VFS_SELECTED_READ_ERROR)
					{
						g_bVfsSelectedReadError = true;
						return false;
					}
				}
				#endif
				bool r = pkFileItem->pkPack->Get2(rMappedFile, strFileName.c_str(), pkFileItem->pkInfo, pData);
				#if defined(ENABLE_VFS_RUNTIME)
				if (g_pVfsSelectedReadCompleteCallback && !g_bInsideVfsSelectedReadCallback)
				{
					g_bInsideVfsSelectedReadCallback = true;
					try
					{
						g_pVfsSelectedReadCompleteCallback(pkFileItem->pkPack,
							GetPackGeneration(pkFileItem->pkPack), pkFileItem->pkInfo,
							strFileName.c_str(), rMappedFile, pData ? *pData : NULL, r,
							g_pVfsSelectedReadContext);
					}
					catch (...)
					{
						// Diagnostics must not change the result of the legacy read.
					}
					g_bInsideVfsSelectedReadCallback = false;
				}
				#endif
				//pkFileItem->pkPack->ClearDataMemoryMap();
				return r;
			}
	}
#ifdef _DEBUG
	TraceError("CANNOT_FIND_PACK_FILE [%s]", strFileName.c_str());
#endif

	return false;
}

const time_t g_tCachingInterval = 10;
void CEterPackManager::ArrangeMemoryMappedPack()
{
}

bool CEterPackManager::GetFromFile(CMappedFile & rMappedFile, const char * c_szFileName, LPCVOID * pData)
{
	#if defined(ENABLE_VFS_SHADOW_VALIDATION) || defined(ENABLE_VFS_RUNTIME)
	++g_ulVfsGetFromFileAttempts;
	#endif
	return rMappedFile.Create(c_szFileName, pData, 0, 0) ? true : false;
}

bool CEterPackManager::isExistInPack(const char * c_szFileName)
{
	std::string strFileName;

	if (0 == ConvertFileName(c_szFileName, strFileName))
	{
		return m_RootPack.IsExist(strFileName.c_str());
	}
	else
	{
		DWORD dwFileNameHash = GetCRC32(strFileName.c_str(), strFileName.length());
		CEterFileDict::Item* pkFileItem = m_FileDict.GetItem(dwFileNameHash, strFileName.c_str());

		if (pkFileItem)
			if (pkFileItem->pkPack)
				return pkFileItem->pkPack->IsExist(strFileName.c_str());
	}

	return false;
}

bool CEterPackManager::isExist(const char * c_szFileName)
{
	if (m_iSearchMode == SEARCH_PACK_FIRST)
	{
		if (isExistInPack(c_szFileName))
			return true;

#if defined(LOAD_FROM_D_FIX)
		if (__IsDenyYmirWorkPath(c_szFileName))
		{
			#if defined(ENABLE_VFS_SHADOW_VALIDATION) || defined(ENABLE_VFS_RUNTIME)
			++g_ulVfsDeniedLooseFallbacks;
			#endif
			return false;
		}
#endif

		#if defined(ENABLE_VFS_SHADOW_VALIDATION) || defined(ENABLE_VFS_RUNTIME)
		++g_ulVfsAccessProbes;
		#endif
		return _access(c_szFileName, 0) == 0 ? true : false;
	}

	//if(m_bTryRelativePath) {
	//	if (strnicmp(c_szFileName, PATH_ABSOLUTE_YMIRWORK1, strlen(PATH_ABSOLUTE_YMIRWORK1)) == 0 || strnicmp(c_szFileName, PATH_ABSOLUTE_YMIRWORK2, strlen(PATH_ABSOLUTE_YMIRWORK2)) == 0) {
	//		if(access(c_szFileName+strlen(PATH_ABSOLUTE_YMIRWORK1), 0) == 0)
	//			return true;
	//	}
	//}

	#if defined(ENABLE_VFS_SHADOW_VALIDATION) || defined(ENABLE_VFS_RUNTIME)
	++g_ulVfsAccessProbes;
	#endif
	if (_access(c_szFileName, 0) == 0)
		return true;

	return isExistInPack(c_szFileName);
}

void CEterPackManager::RegisterRootPack(const char * c_szName)
{
	if (!m_RootPack.Create(m_FileDict, c_szName, ""))
	{
		TraceError("%s: Pack file does not exist", c_szName);
		return;
	}

	#if defined(ENABLE_VFS_RUNTIME)
	m_mapVfsPackGeneration[&m_RootPack] = ++m_dwVfsNextGeneration;
	#endif
}

const char * CEterPackManager::GetRootPackFileName()
{
	return m_RootPack.GetDBName();
}

bool CEterPackManager::DecryptPackIV(DWORD dwPanamaKey)
{
	TEterPackMap::iterator itor = m_PackMap.begin();
	while (itor != m_PackMap.end())
	{
		itor->second->DecryptIV(dwPanamaKey);
		itor++;
	}
	return true;
}

bool CEterPackManager::RegisterPackWhenPackMaking(const char * c_szName, const char * c_szDirectory, CEterPack* pPack)
{
	FinderLock lock(m_csFinder);
	m_PackMap.insert(TEterPackMap::value_type(c_szName, pPack));
	m_mapVfsPackGeneration[pPack] = ++m_dwVfsNextGeneration;
	m_PackList.push_front(pPack);

	m_DirPackMap.insert(TEterPackMap::value_type(c_szDirectory, pPack));
	return true;
}

bool CEterPackManager::RegisterPack(const char * c_szName, const char * c_szDirectory, const BYTE* c_pbIV)
{
	FinderLock lock(m_csFinder);
	CEterPack * pEterPack = NULL;
	{
		TEterPackMap::iterator itor = m_PackMap.find(c_szName);

		if (m_PackMap.end() == itor)
		{
			bool bReadOnly = true;

			pEterPack = new CEterPack;
			if (pEterPack->Create(m_FileDict, c_szName, c_szDirectory, bReadOnly, c_pbIV))
			{
				m_PackMap.insert(TEterPackMap::value_type(c_szName, pEterPack));
				m_mapVfsPackGeneration[pEterPack] = ++m_dwVfsNextGeneration;
			}
			else
			{
#ifdef _DEBUG
				Tracef("The eterpack doesn't exist [%s]\n", c_szName);
#endif
				delete pEterPack;
				pEterPack = NULL;
				return false;
			}
		}
		else
		{
			pEterPack = itor->second;
		}
	}

	if (c_szDirectory && c_szDirectory[0] != '*')
	{
		TEterPackMap::iterator itor = m_DirPackMap.find(c_szDirectory);
		if (m_DirPackMap.end() == itor)
		{
			m_PackList.push_front(pEterPack);
			m_DirPackMap.insert(TEterPackMap::value_type(c_szDirectory, pEterPack));
		}
	}

	return true;
}

void CEterPackManager::SetSearchMode(bool bPackFirst)
{
	m_iSearchMode = bPackFirst ? SEARCH_PACK_FIRST : SEARCH_FILE_FIRST;
}

int CEterPackManager::GetSearchMode()
{
	return m_iSearchMode;
}

#if defined(ENABLE_VFS_RUNTIME)
CEterPack* CEterPackManager::GetRegisteredPack(const char* c_szName)
{
	if (!c_szName)
		return NULL;
	FinderLock lock(m_csFinder);
	if (m_RootPack.GetDBName() && strcmp(c_szName, m_RootPack.GetDBName()) == 0)
		return &m_RootPack;
	TEterPackMap::iterator it = m_PackMap.find(c_szName);
	return it == m_PackMap.end() ? NULL : it->second;
}

DWORD CEterPackManager::GetPackGeneration(CEterPack* pPack)
{
	if (!pPack)
		return 0;
	FinderLock lock(m_csFinder);
	boost::unordered_map<CEterPack*, DWORD>::iterator it = m_mapVfsPackGeneration.find(pPack);
	return it == m_mapVfsPackGeneration.end() ? 0 : it->second;
}
#endif

CEterPackManager::CEterPackManager() : m_bTryRelativePath(false), m_iSearchMode(SEARCH_FILE_FIRST), m_isCacheMode(false), m_dwVfsNextGeneration(0)
{
	InitializeCriticalSection(&m_csFinder);
}

CEterPackManager::~CEterPackManager()
{
	#if defined(ENABLE_VFS_RUNTIME)
	EnterCriticalSection(&m_csFinder);
	g_pVfsSelectedReadCallback = NULL;
	g_pVfsSelectedReadCompleteCallback = NULL;
	g_pVfsSelectedReadContext = NULL;
	LeaveCriticalSection(&m_csFinder);
	#endif
	__ClearCacheMap();

	TEterPackMap::iterator i = m_PackMap.begin();
	TEterPackMap::iterator e = m_PackMap.end();
	while (i != e)
	{
		delete i->second;
		i++;
	}
	DeleteCriticalSection(&m_csFinder);
}

void CEterPackManager::RetrieveHybridCryptPackKeys(const BYTE *pStream)
{
	////dump file format
	//total packagecnt (4byte)
	//	for	packagecntpackage
	//		db name hash ( stl.h stringhash )
	//		extension cnt( 4byte)
	//		for	extension cnt
	//			ext hash ( stl.h stringhash )
	//			key-16byte
	//			iv-16byte
	int iMemOffset = 0;

	int		iPackageCnt;
	DWORD	dwPackageNameHash;

	memcpy( &iPackageCnt, pStream + iMemOffset, sizeof(int) );
	iMemOffset += sizeof(iPackageCnt);

	for( int i = 0; i < iPackageCnt; ++i )
	{
		int iRecvedCryptKeySize = 0;
		memcpy( &iRecvedCryptKeySize, pStream + iMemOffset, sizeof(iRecvedCryptKeySize) );
		iRecvedCryptKeySize -= sizeof(dwPackageNameHash);
		iMemOffset += sizeof(iRecvedCryptKeySize);

		memcpy( &dwPackageNameHash, pStream + iMemOffset, sizeof(dwPackageNameHash) );
		iMemOffset += sizeof(dwPackageNameHash);

		TEterPackMap::const_iterator cit;
		for( cit = m_PackMap.begin(); cit != m_PackMap.end(); ++cit )
		{
			std::string noPathName = CFileNameHelper::NoPath(string(cit->first));
			if( dwPackageNameHash == stringhash().GetHash(noPathName) )
			{
				EterPackPolicy_CSHybridCrypt* pCryptPolicy = cit->second->GetPackPolicy_HybridCrypt();
				int iHavedCryptKeySize = pCryptPolicy->ReadCryptKeyInfoFromStream( pStream + iMemOffset );
				if (iRecvedCryptKeySize != iHavedCryptKeySize)
				{
					TraceError("CEterPackManager::RetrieveHybridCryptPackKeys	cryptokey length of file(%s) is not matched. received(%d) != haved(%d)", noPathName.c_str(), iRecvedCryptKeySize, iHavedCryptKeySize);
				}
				break;
			}
		}
		iMemOffset += iRecvedCryptKeySize;
	}
}

void CEterPackManager::RetrieveHybridCryptPackSDB( const BYTE* pStream )
{
	//cnt
	//for cnt
	//DWORD				dwPackageIdentifier;
	//DWORD				dwFileIdentifier;
	//std::vector<BYTE>	vecSDBStream;
	int iReadOffset = 0;
	int iSDBInfoCount = 0;

	memcpy( &iSDBInfoCount, pStream+iReadOffset, sizeof(int) );
	iReadOffset += sizeof(int);

	for( int i = 0; i < iSDBInfoCount; ++i )
	{
		DWORD dwPackgeIdentifier;
		memcpy( &dwPackgeIdentifier, pStream+iReadOffset, sizeof(DWORD) );
		iReadOffset += sizeof(DWORD);

		TEterPackMap::const_iterator cit;
		for( cit = m_PackMap.begin(); cit != m_PackMap.end(); ++cit )
		{
			std::string noPathName = CFileNameHelper::NoPath(string(cit->first));
			if( dwPackgeIdentifier == stringhash().GetHash(noPathName) )
			{
				EterPackPolicy_CSHybridCrypt* pCryptPolicy = cit->second->GetPackPolicy_HybridCrypt();
				iReadOffset += pCryptPolicy->ReadSupplementatyDataBlockFromStream( pStream+iReadOffset );
				break;
			}
		}
	}
}

void CEterPackManager::WriteHybridCryptPackInfo(const char* pFileName)
{
	//NOTE : this file format contains a little bit of redundant data.
	//however it`s better for seperating cryptkey & supplementary data block.

	//dump file format

	//SDB data offset(4)

	// about cryptkey
	//total packagecnt (4byte)
	//	for	packagecnt
	//		db name hash 4byte( stl.h stringhash )
	//		extension cnt( 4byte)
	//		for	extension cnt
	//			ext hash ( stl.h stringhash )
	//			key-16byte
	//			iv-16byte

	//about SDB data
	//total packagecnt (4byte)
	//	for	packagecnt
	//		db name hash 4byte( stl.h stringhash ) +child node size(4byte)
	//		sdb file cnt( 4byte )
	//		for	sdb file cnt
	//			filename hash ( stl.h stringhash )
	//			related map name size(4), relate map name
	//			sdb block size( 1byte )
	//			sdb blocks

	CFileBase keyFile;

	if( !keyFile.Create( pFileName, CFileBase::FILEMODE_WRITE) )
	{
		//TODO : write log
		return;
	}

	int iKeyPackageCount = 0;

	//write later ( SDB Offset & PackageCnt for Key )
	keyFile.SeekCur(2*sizeof(int));

	TEterPackMap::const_iterator cit;
	for( cit = m_PackMap.begin(); cit != m_PackMap.end(); ++cit )
	{
		EterPackPolicy_CSHybridCrypt* pPolicy = cit->second->GetPackPolicy_HybridCrypt();
		if( !pPolicy || !pPolicy->IsContainingCryptKey() )
			continue;

		iKeyPackageCount++;

		std::string noPathName = CFileNameHelper::NoPath(string(cit->first));

		DWORD dwPackNamehash = stringhash().GetHash(noPathName);

		CMakePackLog::GetSingleton().Writef("CEterPackManager::WriteHybridCryptPackInfo PackName : %s, Hash : %x", noPathName.c_str(), dwPackNamehash);
		keyFile.Write( &dwPackNamehash, sizeof(DWORD) );

		pPolicy->WriteCryptKeyToFile( keyFile );
	}

	//Write SDB Data
	int iSDBDataOffset = keyFile.GetPosition();
	int iSDBPackageCnt = 0;

	//Write SDB PackageCnt Later
	keyFile.SeekCur(sizeof(int));
	for( cit = m_PackMap.begin(); cit != m_PackMap.end(); ++cit )
	{
		EterPackPolicy_CSHybridCrypt* pPolicy = cit->second->GetPackPolicy_HybridCrypt();
		if( !pPolicy || !pPolicy->IsContainingSDBFile() )
			continue;

		iSDBPackageCnt++;

		std::string noPathName = CFileNameHelper::NoPath(string(cit->first));

		DWORD dwPackNamehash = stringhash().GetHash(noPathName);
		keyFile.Write( &dwPackNamehash, sizeof(DWORD) );

		int iSDBSizeWriteOffset = keyFile.GetPosition();
		keyFile.SeekCur(sizeof(int));

		pPolicy->WriteSupplementaryDataBlockToFile( keyFile );
		int iSDBSizeAfterWrite = keyFile.GetPosition();

		keyFile.Seek(iSDBSizeWriteOffset);

		int iSDBSize = iSDBSizeAfterWrite-(iSDBSizeWriteOffset+4);
		keyFile.Write( &iSDBSize, sizeof(int) );

		keyFile.Seek(iSDBSizeAfterWrite);
	}

	//write sdb data start offset & package cnt
	keyFile.Seek(0);
	keyFile.Write( &iSDBDataOffset, sizeof(int));
	keyFile.Write( &iKeyPackageCount, sizeof(int));

	keyFile.Seek(iSDBDataOffset);
	keyFile.Write( &iSDBPackageCnt, sizeof(int));

	keyFile.Close();
}
//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec
