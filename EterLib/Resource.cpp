#include "StdAfx.h"
#include "../eterPack/EterPackManager.h"
#include "../eterBase/CRC32.h"
#include "../eterBase/Timer.h"

#include "Resource.h"
#include "ResourceManager.h"
#include "GrpImageTexture.h"
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
#include "../EterBase/MapLoadingProfiler.h"
#endif
#include <typeinfo>

#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING)
namespace
{
	__declspec(thread) const char* s_c_szResourceLoadCurrentFile = "";

	class CResourceLoadContext
	{
	public:
		CResourceLoadContext(const char* c_szFileName, bool bEnabled) : m_bEnabled(bEnabled), m_c_szParent("")
		{
			if (m_bEnabled)
			{
			m_c_szParent = s_c_szResourceLoadCurrentFile;
			s_c_szResourceLoadCurrentFile = c_szFileName ? c_szFileName : "";
			}
		}

		~CResourceLoadContext()
		{
			if (m_bEnabled)
				s_c_szResourceLoadCurrentFile = m_c_szParent;
		}

		const char* GetParent() const { return m_c_szParent; }

	private:
		bool m_bEnabled;
		const char* m_c_szParent;
	};
}
#endif

bool CResource::ms_bDeleteImmediately = false;

CResource::CResource(const char* c_szFileName) : me_state(STATE_EMPTY)
{
	SetFileName(c_szFileName);
}

CResource::~CResource()
{
}

void CResource::SetDeleteImmediately(bool isSet)
{
	ms_bDeleteImmediately = isSet;
}

void CResource::OnConstruct()
{
	Load();
}

void CResource::OnSelfDestruct()
{
	if (ms_bDeleteImmediately)
		Clear();
	else
		CResourceManager::Instance().ReserveDeletingResource(this);
}

void CResource::Load()
{
	if (me_state != STATE_EMPTY)
	{
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
		if (MapLoadingProfiler::GetCurrentAreaObjectContext())
			MapLoadingProfiler::RecordAreaPayloadLookup(me_state == STATE_EXIST);
#endif
#if defined(ENABLE_LOADING_SCREEN_PROFILING)
		if (CLoadingScreenProfiler::IsLoadingScreenPath(GetFileName()))
			CLoadingScreenProfiler::Record("resource_payload_cache_hit", GetFileName(), 0, 0, 0, 0, 0, IsEmpty() ? 0 : 1, 0, me_state == STATE_EXIST ? 0 : -1, 0);
#endif
#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING)
		if (CResourceManager::InstancePtr() && CResourceManager::Instance().IsPerformanceProfilingEnabled())
			CResourceManager::Instance().RecordResourcePayloadLookup(me_state == STATE_EXIST);
#endif
		return;
	}

#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING)
	const bool bProfilingEnabled = CResourceManager::InstancePtr() && CResourceManager::Instance().IsPerformanceProfilingEnabled();
	const bool bGrannyResource = IsType(StringToType("CGraphicThing"));
	if (bProfilingEnabled)
	{
		CResourceManager::Instance().RecordResourcePayloadLookup(false);
		CResourceManager::Instance().RecordResourceLoad();
	}
#endif

#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
	MapLoadingProfiler::CAreaStageScope kAreaPayloadScope(MapLoadingProfiler::AREA_STAGE_RESOURCE_PAYLOAD_LOAD);
	if (MapLoadingProfiler::GetCurrentAreaObjectContext())
		MapLoadingProfiler::RecordAreaPayloadLookup(false);
#endif
	const char * c_szFileName = GetFileName();
#if defined(ENABLE_LOADING_SCREEN_PROFILING)
	const bool bLoadingScreenResource = CLoadingScreenProfiler::IsLoadingScreenPath(c_szFileName);
	const unsigned __int64 ullLoadingScreenLoadStart = bLoadingScreenResource ? CLoadingScreenProfiler::GetCounter() : 0;
	struct SLoadingScreenLoadScope
	{
		const char* c_szFileName;
		unsigned __int64 ullStart;
		bool bEnabled;
		SLoadingScreenLoadScope(const char* c_szName, unsigned __int64 ullLoadStart, bool bLoadEnabled)
			: c_szFileName(c_szName), ullStart(ullLoadStart), bEnabled(bLoadEnabled)
		{
		}
		~SLoadingScreenLoadScope()
		{
			if (bEnabled)
				CLoadingScreenProfiler::Record("resource_load_total", c_szFileName, 0, 0, 0, 0, 0, -1, 0, 0, CLoadingScreenProfiler::GetElapsedMicroseconds(ullStart, CLoadingScreenProfiler::GetCounter()));
		}
	} kLoadingScreenLoadScope(c_szFileName, ullLoadingScreenLoadStart, bLoadingScreenResource);
#endif
#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING)
	CResourceLoadContext kLoadContext(c_szFileName, bProfilingEnabled);
	const char* c_szResourceType = bGrannyResource ? "CGraphicThing" : "Other";
#endif

	DWORD		dwStart = ELTimer_GetMSec();
	CMappedFile	file;
	LPCVOID		fileData;
#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING)
	unsigned __int64 ullPackReadStart = 0;
	if (bProfilingEnabled)
		ullPackReadStart = CResourceManager::GetPerformanceCounter();
#endif

	//Tracenf("Load %s", c_szFileName);

#if defined(ENABLE_LOADING_SCREEN_PROFILING)
	const unsigned __int64 ullLoadingScreenPackReadStart = bLoadingScreenResource ? CLoadingScreenProfiler::GetCounter() : 0;
#endif
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
	bool bFileLoaded;
	{
		MapLoadingProfiler::CAreaStageScope kAreaPackGetScope(MapLoadingProfiler::AREA_STAGE_RESOURCE_PACK_GET);
		bFileLoaded = CEterPackManager::Instance().Get(file, c_szFileName, &fileData);
		if (bFileLoaded)
			kAreaPackGetScope.SetBytes(static_cast<unsigned __int64>(file.Size()));
	}
	if (bFileLoaded)
		MapLoadingProfiler::RecordAreaPayloadRead(true, static_cast<unsigned __int64>(file.Size()));
#else
	const bool bFileLoaded = CEterPackManager::Instance().Get(file, c_szFileName, &fileData);
#endif
#if defined(ENABLE_LOADING_SCREEN_PROFILING)
	if (bLoadingScreenResource)
		CLoadingScreenProfiler::Record("eterpack_read", c_szFileName, bFileLoaded ? static_cast<unsigned int>(file.Size()) : 0, 0, 0, 0, 0, -1, 0, bFileLoaded ? 0 : -1, CLoadingScreenProfiler::GetElapsedMicroseconds(ullLoadingScreenPackReadStart, CLoadingScreenProfiler::GetCounter()));
#endif

#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING)
	if (bProfilingEnabled)
	{
		const unsigned __int64 ullPackReadTime = CResourceManager::GetPerformanceTimeMicroseconds(ullPackReadStart, CResourceManager::GetPerformanceCounter());
		CResourceManager::Instance().RecordPackRead(ullPackReadTime);
		if (bGrannyResource)
			CResourceManager::Instance().RecordGrannyPackRead(ullPackReadTime);
	}
#endif

	if (bFileLoaded)
	{
		m_dwLoadCostMiliiSecond = ELTimer_GetMSec() - dwStart;
		//Tracef("CResource::Load %s (%d bytes) in %d ms\n", c_szFileName, file.Size(), m_dwLoadCostMiliiSecond);

#if defined(__BL_GR2_FILE_LOAD_IMPROVE__)
		if (IsType(StringToType("CGraphicThing")))
		{
			if (CResourceManager::Instance().LoadGraphicThing(dynamic_cast<CGraphicThing*>(this), file.Size(), fileData, c_szFileName))
			{
				me_state = STATE_EXIST;
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
				MapLoadingProfiler::RecordAreaPayloadResult(true);
#endif
			}
			else
			{
				#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING)
				if (bProfilingEnabled)
					CResourceManager::Instance().RecordResourceLoadFailure(c_szFileName, bGrannyResource ? "CGraphicThing" : typeid(*this).name(), "LoadGraphicThing", kLoadContext.GetParent());
				#endif
				Tracef("CResource::Load Error %s\n", c_szFileName);
				me_state = STATE_ERROR;
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
				MapLoadingProfiler::RecordAreaPayloadResult(false);
#endif
			}

			return;
		}
#endif


		if (OnLoad(file.Size(), fileData))
		{
			me_state = STATE_EXIST;
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
			MapLoadingProfiler::RecordAreaPayloadResult(true);
#endif
		}
		else
		{
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
			MapLoadingProfiler::RecordAreaPayloadResult(false);
#endif
			#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING)
			if (bProfilingEnabled)
				CResourceManager::Instance().RecordResourceLoadFailure(c_szFileName, bGrannyResource ? "CGraphicThing" : typeid(*this).name(), "OnLoad", kLoadContext.GetParent());
			#endif
			Tracef("CResource::Load Error %s\n", c_szFileName);
			me_state = STATE_ERROR;
			return;
		}
	}
	else
	{
		if (OnLoad(0, NULL))
		{
			me_state = STATE_EXIST;
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
			MapLoadingProfiler::RecordAreaPayloadResult(false);
#endif
		}
		else
		{
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
			MapLoadingProfiler::RecordAreaPayloadResult(false);
#endif
			#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING)
			if (bProfilingEnabled)
				CResourceManager::Instance().RecordResourceLoadFailure(c_szFileName, bGrannyResource ? "CGraphicThing" : typeid(*this).name(), "OnLoadEmpty", kLoadContext.GetParent());
			#endif
			Tracef("CResource::Load file not exist %s\n", c_szFileName);
			me_state = STATE_ERROR;
		}
	}
}

void CResource::Reload()
{
	Clear();
	Tracef("CResource::Reload %s\n", GetFileName());

	CMappedFile	file;
	LPCVOID		fileData;

	if (CEterPackManager::Instance().Get(file, GetFileName(), &fileData))
	{
		if (OnLoad(file.Size(), fileData))
		{
			me_state = STATE_EXIST;
		}
		else
		{
			me_state = STATE_ERROR;
			return;
		}
	}
	else
	{
		if (OnLoad(0, NULL))
			me_state = STATE_EXIST;
		else
		{
			me_state = STATE_ERROR;
		}
	}
}

CResource::TType CResource::StringToType(const char* c_szType)
{
	return GetCRC32(c_szType, strlen(c_szType));
}

int CResource::ConvertPathName(const char * c_szPathName, char * pszRetPathName, int retLen)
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

void CResource::SetFileName(const char* c_szFileName)
{
	m_stFileName=c_szFileName;
}

void CResource::Clear()
{
	#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING)
	if (CResourceManager::InstancePtr() && CResourceManager::Instance().IsPerformanceProfilingEnabled())
		CResourceManager::Instance().RecordResourceClear();
	#endif
	OnClear();
	me_state = STATE_EMPTY;
}

bool CResource::IsType(TType type)
{
	return OnIsType(type);
}

CResource::TType CResource::Type()
{
	static TType s_type = StringToType("CResource");
	return s_type;
}

bool CResource::OnIsType(TType type)
{
	if (CResource::Type() == type)
		return true;

	return false;
}

bool CResource::IsData() const
{
	return me_state != STATE_EMPTY;
}

bool CResource::IsEmpty() const
{
	return OnIsEmpty();
}

bool CResource::CreateDeviceObjects()
{
	return true;
}

void CResource::DestroyDeviceObjects()
{
}
//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec
