#include "StdAfx.h"
#include "../eterPack/EterPackManager.h"

#include "PropertyManager.h"
#include "Property.h"
#include <string.h>
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
#include "../EterBase/MapLoadingProfiler.h"
#endif

#ifdef ENABLE_VFS_SHADOW_VALIDATION
extern "C" void VfsShadowPropertyRecord(DWORD dwOrdinal, const char * c_pszFileName, DWORD dwPropertyCRC, BOOL bCrcReplacement);
#endif

#ifdef ENABLE_PROPERTY_EXTENSION_FILTER
static bool IsNonPropertyExtension(const char* c_szFileName)
{
	if (!c_szFileName)
		return false;

	const char* c_szEnd = static_cast<const char*>(memchr(c_szFileName, '\0', FILENAME_MAX_LEN + 1));
	if (!c_szEnd)
		return false;

	const char* c_szDot = NULL;
	const char* c_szSeparator = NULL;
	for (const char* c_szChar = c_szFileName; c_szChar < c_szEnd; ++c_szChar)
	{
		if ('/' == *c_szChar || '\\' == *c_szChar)
			c_szSeparator = c_szChar;
		else if ('.' == *c_szChar)
			c_szDot = c_szChar;
	}

	if (!c_szDot || (c_szSeparator && c_szDot < c_szSeparator))
		return false;

	return 0 == stricmp(c_szDot, ".dds") ||
		0 == stricmp(c_szDot, ".gr2") ||
		0 == stricmp(c_szDot, ".mdatr") ||
		0 == stricmp(c_szDot, ".scc") ||
		0 == stricmp(c_szDot, ".mse");
}
#endif

#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
static void AddPropertyFingerprintByte(unsigned __int64& ullHash, BYTE byValue)
{
	ullHash ^= byValue;
	ullHash *= 1099511628211ULL;
}

static void AddPropertyFingerprintDWORD(unsigned __int64& ullHash, DWORD dwValue)
{
	for (int i = 0; i < 4; ++i)
		AddPropertyFingerprintByte(ullHash, static_cast<BYTE>((dwValue >> (i * 8)) & 0xFF));
}

static void AddPropertyFingerprintString(unsigned __int64& ullHash, const std::string& c_rstValue)
{
	AddPropertyFingerprintDWORD(ullHash, static_cast<DWORD>(c_rstValue.length()));
	for (std::string::const_iterator it = c_rstValue.begin(); it != c_rstValue.end(); ++it)
		AddPropertyFingerprintByte(ullHash, static_cast<BYTE>(*it));
}
#endif

CPropertyManager::CPropertyManager() : m_isFileMode(true)
{
#ifdef ENABLE_VFS_SHADOW_VALIDATION
	m_dwShadowRegistrationOrdinal = 0;
#endif
}

CPropertyManager::~CPropertyManager()
{
	Clear();
}

bool CPropertyManager::Initialize(const char * c_pszPackFileName)
{
	if (c_pszPackFileName)
	{
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
		{
			MapLoadingProfiler::CScope kPropertyPackOpenScope(MapLoadingProfiler::METRIC_PROPERTY_PACK_OPEN);
			if (!m_pack.Create(m_fileDict, c_pszPackFileName, "", true))
			{
				LogBoxf("Cannot open property pack file (filename %s)", c_pszPackFileName);
				return false;
			}
		}
#else
		if (!m_pack.Create(m_fileDict, c_pszPackFileName, "", true))
		{
			LogBoxf("Cannot open property pack file (filename %s)", c_pszPackFileName);
			return false;
		}
#endif

		m_isFileMode = false;

		TDataPositionMap & indexMap = m_pack.GetIndexMap();

		TDataPositionMap::iterator itor = indexMap.begin();

		typedef std::map<DWORD, TEterPackIndex *> TDataPositionMap;

		int i = 0;
#ifdef ENABLE_VFS_SHADOW_VALIDATION
		m_dwShadowRegistrationOrdinal = 0;
#endif
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
		{
			MapLoadingProfiler::CScope kPropertyRegisterScope(MapLoadingProfiler::METRIC_PROPERTY_REGISTER_SCAN);
#endif

		while (indexMap.end() != itor)
		{
			TEterPackIndex * pIndex = itor->second;
			++itor;
		#ifdef ENABLE_VFS_SHADOW_VALIDATION
			m_dwShadowRegistrationOrdinal = static_cast<DWORD>(i);
			#endif

			if (!stricmp("property/reserve", pIndex->filename))
			{
				LoadReservedCRC(pIndex->filename);
				continue;
			}

#ifdef ENABLE_PROPERTY_EXTENSION_FILTER
			if (IsNonPropertyExtension(pIndex->filename))
			{
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
				MapLoadingProfiler::RecordPropertyFilteredFile();
#endif
				continue;
			}
#endif

			if (!Register(pIndex->filename))
				continue;

			++i;
		}
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
		}
		MapLoadingProfiler::SetPropertyFinalCounts(static_cast<DWORD>(m_PropertyByCRCMap.size()), static_cast<DWORD>(m_ReservedCRCSet.size()));
#endif
	}
	else
	{
		m_isFileMode = true;
	}

	return true;
}

bool CPropertyManager::BuildPack()
{
	if (!m_pack.Create(m_fileDict, "property", ""))
		return false;

	WIN32_FIND_DATA fdata;
	HANDLE hFind = FindFirstFile("property\\*", &fdata);

	if (hFind == INVALID_HANDLE_VALUE)
		return false;

	do
	{
		if (fdata.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
			continue;

		char szSourceFileName[256 + 1];
		_snprintf(szSourceFileName, sizeof(szSourceFileName), "property\\%s", fdata.cFileName);

		m_pack.Put(fdata.cFileName, szSourceFileName,COMPRESSED_TYPE_NONE,"");
	}
	while (FindNextFile(hFind, &fdata));

	FindClose(hFind);
	return true;
}

bool CPropertyManager::LoadReservedCRC(const char * c_pszFileName)
{
	CMappedFile file;
	LPCVOID c_pvData;

	if (!CEterPackManager::Instance().Get(file, c_pszFileName, &c_pvData))
		return false;

	CMemoryTextFileLoader textFileLoader;
	textFileLoader.Bind(file.Size(), c_pvData);

	for (DWORD i = 0; i < textFileLoader.GetLineCount(); ++i)
	{
		const char * pszLine = textFileLoader.GetLineString(i).c_str();

		if (!pszLine || !*pszLine)
			continue;

		ReserveCRC(atoi(pszLine));
	}

	return true;
}

void CPropertyManager::ReserveCRC(DWORD dwCRC)
{
	m_ReservedCRCSet.insert(dwCRC);
}

DWORD CPropertyManager::GetUniqueCRC(const char * c_szSeed)
{
	std::string stTmp = c_szSeed;

	while (1)
	{
		DWORD dwCRC = GetCRC32(stTmp.c_str(), stTmp.length());

		if (m_ReservedCRCSet.find(dwCRC) == m_ReservedCRCSet.end() &&
			m_PropertyByCRCMap.find(dwCRC) == m_PropertyByCRCMap.end())
			return dwCRC;

		char szAdd[2];
		_snprintf(szAdd, sizeof(szAdd), "%d", random() % 10);
		stTmp += szAdd;
	}
}

bool CPropertyManager::Register(const char * c_pszFileName, CProperty ** ppProperty)
{
	CMappedFile file;
	LPCVOID		c_pvData;
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
	const bool bProfileProperty = MapLoadingProfiler::IsActive();
	if (bProfileProperty)
		MapLoadingProfiler::RecordPropertyRegisterAttempt();
	LARGE_INTEGER liStageStart;
	LARGE_INTEGER liStageEnd;
	bool bStageTimerValid = false;
	if (bProfileProperty)
		bStageTimerValid = QueryPerformanceCounter(&liStageStart) != FALSE;
#endif

	const bool bGetResult = CEterPackManager::Instance().Get(file, c_pszFileName, &c_pvData);
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
	unsigned __int64 ullGetTicks = 0;
	if (bStageTimerValid && QueryPerformanceCounter(&liStageEnd) && liStageEnd.QuadPart >= liStageStart.QuadPart)
		ullGetTicks = static_cast<unsigned __int64>(liStageEnd.QuadPart - liStageStart.QuadPart);
	if (!bGetResult)
	{
		MapLoadingProfiler::RecordPropertyGet(false, false, ullGetTicks);
		return false;
	}
	const bool bYprtHeader = file.Size() >= sizeof(DWORD) && 0 == memcmp(c_pvData, "YPRT", sizeof(DWORD));
	MapLoadingProfiler::RecordPropertyGet(bYprtHeader, true, ullGetTicks);
	bStageTimerValid = bProfileProperty && QueryPerformanceCounter(&liStageStart) != FALSE;
#else
	if (!bGetResult)
		return false;
#endif

#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
	CProperty * pProperty;
	bStageTimerValid = bProfileProperty && QueryPerformanceCounter(&liStageStart) != FALSE;
	CProperty * pAllocatedProperty = new CProperty(c_pszFileName);
	if (bStageTimerValid && QueryPerformanceCounter(&liStageEnd) && liStageEnd.QuadPart >= liStageStart.QuadPart)
		MapLoadingProfiler::RecordPropertyObjectAllocation(static_cast<unsigned __int64>(liStageEnd.QuadPart - liStageStart.QuadPart));
	pProperty = pAllocatedProperty;
#else
	CProperty * pProperty = new CProperty(c_pszFileName);
#endif

#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
	bStageTimerValid = bProfileProperty && QueryPerformanceCounter(&liStageStart) != FALSE;
#endif
	const bool bReadResult = pProperty->ReadFromMemory(c_pvData, file.Size(), c_pszFileName);
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
	if (bProfileProperty && bStageTimerValid && QueryPerformanceCounter(&liStageEnd) && liStageEnd.QuadPart >= liStageStart.QuadPart)
		MapLoadingProfiler::RecordPropertyParse(bReadResult, static_cast<unsigned __int64>(liStageEnd.QuadPart - liStageStart.QuadPart));
#endif
	if (!bReadResult)
	{
		delete pProperty;
		return false;
	}

#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
	if (bProfileProperty)
		bStageTimerValid = QueryPerformanceCounter(&liStageStart) != FALSE;
#endif
	DWORD dwCRC = pProperty->GetCRC();

	TPropertyCRCMap::iterator itor = m_PropertyByCRCMap.find(dwCRC);
	const bool bCrcReplacement = m_PropertyByCRCMap.end() != itor;

	if (bCrcReplacement)
	{
		Tracef("Property already registered, replace %s to %s\n",
				itor->second->GetFileName(),
				c_pszFileName);

		delete itor->second;
		itor->second = pProperty;
	}
	else
		m_PropertyByCRCMap.insert(TPropertyCRCMap::value_type(dwCRC, pProperty));

#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
	if (bProfileProperty)
	{
		unsigned __int64 ullCrcTicks = 0;
		if (bStageTimerValid && QueryPerformanceCounter(&liStageEnd) && liStageEnd.QuadPart >= liStageStart.QuadPart)
			ullCrcTicks = static_cast<unsigned __int64>(liStageEnd.QuadPart - liStageStart.QuadPart);
		MapLoadingProfiler::RecordPropertyCRCInsert(ullCrcTicks, bCrcReplacement);
	}
#endif

	if (ppProperty)
		*ppProperty = pProperty;

#ifdef ENABLE_VFS_SHADOW_VALIDATION
	VfsShadowPropertyRecord(m_dwShadowRegistrationOrdinal, c_pszFileName, dwCRC, bCrcReplacement ? TRUE : FALSE);
#endif

	return true;
}

#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
void CPropertyManager::GetDiagnosticFingerprint(unsigned __int64& ullFingerprint, DWORD& dwPropertyCount, DWORD& dwReservedCount) const
{
	ullFingerprint = 14695981039346656037ULL;
	AddPropertyFingerprintString(ullFingerprint, std::string("PROPERTY_STATE_V1"));
	dwPropertyCount = static_cast<DWORD>(m_PropertyByCRCMap.size());
	dwReservedCount = static_cast<DWORD>(m_ReservedCRCSet.size());
	AddPropertyFingerprintDWORD(ullFingerprint, dwPropertyCount);

	for (TPropertyCRCMap::const_iterator itProperty = m_PropertyByCRCMap.begin(); itProperty != m_PropertyByCRCMap.end(); ++itProperty)
	{
		const CProperty* pkProperty = itProperty->second;
		AddPropertyFingerprintDWORD(ullFingerprint, itProperty->first);
		AddPropertyFingerprintDWORD(ullFingerprint, pkProperty->m_dwCRC);
		AddPropertyFingerprintString(ullFingerprint, pkProperty->m_stFileName);
		AddPropertyFingerprintString(ullFingerprint, pkProperty->m_stCRC);
		AddPropertyFingerprintDWORD(ullFingerprint, static_cast<DWORD>(pkProperty->m_stTokenMap.size()));

		for (CTokenVectorMap::const_iterator itToken = pkProperty->m_stTokenMap.begin(); itToken != pkProperty->m_stTokenMap.end(); ++itToken)
		{
			AddPropertyFingerprintString(ullFingerprint, itToken->first);
			AddPropertyFingerprintDWORD(ullFingerprint, static_cast<DWORD>(itToken->second.size()));
			for (CTokenVector::const_iterator itValue = itToken->second.begin(); itValue != itToken->second.end(); ++itValue)
				AddPropertyFingerprintString(ullFingerprint, *itValue);
		}
	}

	AddPropertyFingerprintDWORD(ullFingerprint, dwReservedCount);
	for (TCRCSet::const_iterator itReserved = m_ReservedCRCSet.begin(); itReserved != m_ReservedCRCSet.end(); ++itReserved)
		AddPropertyFingerprintDWORD(ullFingerprint, *itReserved);
}
#endif

bool CPropertyManager::Get(const char * c_pszFileName, CProperty ** ppProperty)
{
	return Register(c_pszFileName, ppProperty);
}

bool CPropertyManager::Get(DWORD dwCRC, CProperty ** ppProperty)
{
	TPropertyCRCMap::iterator itor = m_PropertyByCRCMap.find(dwCRC);

	if (m_PropertyByCRCMap.end() == itor)
		return false;

	*ppProperty = itor->second;
	return true;
}

bool CPropertyManager::Put(const char * c_pszFileName, const char * c_pszSourceFileName)
{
	if (!CopyFile(c_pszSourceFileName, c_pszFileName, FALSE))
		return false;

	if (!m_isFileMode)
	{
		if (!m_pack.Put(c_pszFileName, NULL, COMPRESSED_TYPE_NONE,""))
		{
			assert(!"CPropertyManager::Put cannot write to pack file");
			return false;
		}
	}

	Register(c_pszFileName);
	return true;
}

bool CPropertyManager::Erase(DWORD dwCRC)
{
	TPropertyCRCMap::iterator itor = m_PropertyByCRCMap.find(dwCRC);

	if (m_PropertyByCRCMap.end() == itor)
		return false;

	CProperty * pProperty = itor->second;
	m_PropertyByCRCMap.erase(itor);

	DeleteFile(pProperty->GetFileName());
	ReserveCRC(pProperty->GetCRC());

	if (!m_isFileMode)
		m_pack.Delete(pProperty->GetFileName());

	FILE * fp = fopen("property/reserve", "a+");

	if (!fp)
		LogBox("Cannot open the CRC file 'property/reserve'.");
	else
	{
		char szCRC[64 + 1];
		_snprintf(szCRC, sizeof(szCRC), "%u\r\n", pProperty->GetCRC());

		fputs(szCRC, fp);
		fclose(fp);
	}

	delete pProperty;
	return true;
}

bool CPropertyManager::Erase(const char * c_pszFileName)
{
	CProperty * pProperty = NULL;

	if (Get(c_pszFileName, &pProperty))
		return Erase(pProperty->GetCRC());

	return false;
}

void CPropertyManager::Clear()
{
	stl_wipe_second(m_PropertyByCRCMap);
}
//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec
