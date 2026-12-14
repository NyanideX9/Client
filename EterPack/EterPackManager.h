#pragma once

#include <windows.h>
#include <boost/unordered_map.hpp>
#include "../eterBase/Singleton.h"
#include "../eterBase/Stl.h"

#include "EterPack.h"

class CEterPackManager : public CSingleton<CEterPackManager>
{
	public:
#if defined(ENABLE_VFS_RUNTIME)
		enum EVfsSelectedReadResult
		{
			VFS_SELECTED_READ_ERROR = -1,
			VFS_SELECTED_READ_NOT_HANDLED = 0,
			VFS_SELECTED_READ_HANDLED = 1
		};
		typedef int (*TVfsSelectedReadCallback)(CEterPack*, DWORD, TEterPackIndex*, const char*, CMappedFile&, LPCVOID*, void*);
		typedef void (*TVfsSelectedReadCompleteCallback)(CEterPack*, DWORD, TEterPackIndex*, const char*, CMappedFile&, LPCVOID, bool, void*);
		void SetVfsSelectedReadCallback(TVfsSelectedReadCallback pCallback, TVfsSelectedReadCompleteCallback pCompleteCallback, void* pContext);
		CEterPack* GetRegisteredPack(const char* c_szName);
		DWORD GetPackGeneration(CEterPack* pPack);
#endif
		enum EMetadataResolveStatus
		{
			METADATA_RESOLVE_UNSUPPORTED,
			METADATA_RESOLVE_FOUND,
			METADATA_RESOLVE_NOT_FOUND,
			METADATA_RESOLVE_AMBIGUOUS
		};

		enum EMetadataSourceType
		{
			METADATA_SOURCE_NONE,
			METADATA_SOURCE_PACK,
			METADATA_SOURCE_LOOSE_FILE
		};

		enum EMetadataChecksumType
		{
			METADATA_CHECKSUM_NONE,
			METADATA_CHECKSUM_STORED_CRC32,
			METADATA_CHECKSUM_STORED_MD5
		};

		struct SResourceMetadata
		{
			// FOUND describes the highest-priority metadata candidate, not a
			// guarantee that a later Get() will successfully read the payload.
			EMetadataResolveStatus eStatus;
			EMetadataSourceType eSourceType;
			EMetadataChecksumType eChecksumType;
			bool bIsUnambiguous;
			bool bFallbackSourcePossible;
			bool bChecksumVerifiedByGet;
			char szNormalizedPath[MAX_PATH + 1];
			char szPackName[DBNAME_MAX_LEN + 1];
			LONG lIndexId;
			// EIX real_data_size is reserved block capacity, not logical size.
			LONG lReservedDataSize;
			LONG lStoredDataSize;
			LONG lDataPosition;
			DWORD dwIndexFilenameCRC;
			// Pack checksums describe stored bytes, not decompressed file content.
			DWORD dwStoredDataCRC32;
			BYTE abStoredDataMD5[16];
			BYTE byCompressionType;
			DWORD dwLooseSizeLow;
			DWORD dwLooseSizeHigh;
			FILETIME ftLooseLastWrite;
		};

		struct SCache
		{
			BYTE* m_abBufData;
			DWORD m_dwBufSize;
		};
	public:
		enum ESearchModes
		{
			SEARCH_FILE_FIRST,
			SEARCH_PACK_FIRST
		};

		typedef std::list<CEterPack*> TEterPackList;
		typedef boost::unordered_map<std::string, CEterPack*, stringhash> TEterPackMap;

	public:
		CEterPackManager();
		virtual ~CEterPackManager();

		void SetCacheMode();
		void SetRelativePathMode();

		void LoadStaticCache(const char* c_szFileName);
#ifdef ENABLE_FAST_WARP
		bool StoreTransientCache(const char* c_szFileName, BYTE* pData, DWORD dwSize);
		void ClearTransientCache();
#endif

		void SetSearchMode(bool bPackFirst);
		int GetSearchMode();

		//THEMIDA
		bool Get(CMappedFile & rMappedFile, const char * c_szFileName, LPCVOID * pData);
		// Read-only lookup. No payload is mapped or decompressed; copied metadata
		// remains valid after this call. Ambiguous/unsupported results must not be
		// used as proof that a later Get() will select a particular source.
		EMetadataResolveStatus ResolveResourceMetadata(const char * c_szFileName, SResourceMetadata * pMetadata);

		//THEMIDA
		bool GetFromPack(CMappedFile & rMappedFile, const char * c_szFileName, LPCVOID * pData);

		//THEMIDA
		bool GetFromFile(CMappedFile & rMappedFile, const char * c_szFileName, LPCVOID * pData);
		bool isExist(const char * c_szFileName);
		bool isExistInPack(const char * c_szFileName);

		bool RegisterPack(const char * c_szName, const char * c_szDirectory, const BYTE* c_pbIV = NULL);
		void RegisterRootPack(const char * c_szName);
		bool RegisterPackWhenPackMaking(const char * c_szName, const char * c_szDirectory, CEterPack* pPack);

		bool DecryptPackIV(DWORD key);

		const char * GetRootPackFileName();

		//for hybridcrypt
		//THEMIDA
		void WriteHybridCryptPackInfo(const char* pFileName);

		//THEMIDA
		void RetrieveHybridCryptPackKeys( const BYTE* pStream );
		//THEMIDA
		void RetrieveHybridCryptPackSDB( const BYTE* pStream );

	public:
		void ArrangeMemoryMappedPack();

	protected:
		int ConvertFileName(const char * c_szFileName, std::string & rstrFileName);
		bool CompareName(const char * c_szDirectoryName, DWORD iLength, const char * c_szFileName);

		CEterPack* FindPack(const char* c_szPathName);

		SCache* __FindCache(DWORD dwFileNameHash);
		EMetadataResolveStatus __ResolvePackMetadata(const std::string& c_rstNormalizedFileName, SResourceMetadata * pMetadata);
		void	__ClearCacheMap();

	protected:
		bool					m_bTryRelativePath;
		bool					m_isCacheMode;
		int						m_iSearchMode;

		CEterFileDict			m_FileDict;
		CEterPack				m_RootPack;
		TEterPackList			m_PackList;
		TEterPackMap			m_PackMap;
		TEterPackMap			m_DirPackMap;
		boost::unordered_map<CEterPack*, DWORD> m_mapVfsPackGeneration;
		DWORD m_dwVfsNextGeneration;

		boost::unordered_map<DWORD, SCache> m_kMap_dwNameKey_kCache;
#ifdef ENABLE_FAST_WARP
		std::vector<DWORD> m_vecTransientCacheKeys;
#endif

		CRITICAL_SECTION		m_csFinder;
};
//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec
