#include "StdAfx.h"
#include "../eterbase/Debug.h"
#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING)
#include <windows.h>
#endif
#include "Thing.h"
#include "ThingInstance.h"

#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING)
namespace
{
	bool gs_bThingPerformanceProfilingEnabled = false;
	CGraphicThing::TPerformanceStats gs_kThingPerformanceStats;

	unsigned __int64 GetThingPerformanceCounter()
	{
		static LARGE_INTEGER s_liFrequency = { 0 };
		LARGE_INTEGER liCounter;

		if (!s_liFrequency.QuadPart)
			QueryPerformanceFrequency(&s_liFrequency);

		if (!s_liFrequency.QuadPart || !QueryPerformanceCounter(&liCounter))
			return 0;

		return static_cast<unsigned __int64>(liCounter.QuadPart);
	}

	unsigned __int64 GetThingPerformanceTimeMicroseconds(unsigned __int64 ullStart, unsigned __int64 ullEnd)
	{
		static LARGE_INTEGER s_liFrequency = { 0 };

		if (!s_liFrequency.QuadPart)
			QueryPerformanceFrequency(&s_liFrequency);

		if (!s_liFrequency.QuadPart || ullEnd < ullStart)
			return 0;

		return static_cast<unsigned __int64>((static_cast<double>(ullEnd - ullStart) * 1000000.0) / static_cast<double>(s_liFrequency.QuadPart));
	}

	void RecordThingLoadModels(unsigned __int64 ullElapsedMicroseconds, bool bFailed)
	{
		++gs_kThingPerformanceStats.ullLoadModelsCalls;
		gs_kThingPerformanceStats.ullLoadModelsTimeMicroseconds += ullElapsedMicroseconds;
		if (ullElapsedMicroseconds > gs_kThingPerformanceStats.ullLoadModelsWorstMicroseconds)
			gs_kThingPerformanceStats.ullLoadModelsWorstMicroseconds = ullElapsedMicroseconds;
		if (bFailed)
			++gs_kThingPerformanceStats.ullLoadModelsFailures;
	}

	void RecordThingLoadMotions(unsigned __int64 ullElapsedMicroseconds, bool bFailed)
	{
		++gs_kThingPerformanceStats.ullLoadMotionsCalls;
		gs_kThingPerformanceStats.ullLoadMotionsTimeMicroseconds += ullElapsedMicroseconds;
		if (ullElapsedMicroseconds > gs_kThingPerformanceStats.ullLoadMotionsWorstMicroseconds)
			gs_kThingPerformanceStats.ullLoadMotionsWorstMicroseconds = ullElapsedMicroseconds;
		if (bFailed)
			++gs_kThingPerformanceStats.ullLoadMotionsFailures;
	}
}

void CGraphicThing::SetPerformanceProfilingEnabled(bool bEnabled)
{
	gs_bThingPerformanceProfilingEnabled = bEnabled;
}

void CGraphicThing::ResetPerformanceStats()
{
	ZeroMemory(&gs_kThingPerformanceStats, sizeof(gs_kThingPerformanceStats));
}

const CGraphicThing::TPerformanceStats& CGraphicThing::GetPerformanceStats()
{
	return gs_kThingPerformanceStats;
}
#endif

CGraphicThing::CGraphicThing(const char* c_szFileName) : CResource(c_szFileName)
{
	Initialize();
}

CGraphicThing::~CGraphicThing()
{
	//OnClear();
	Clear();
}

void CGraphicThing::Initialize()
{
	m_pgrnFile = NULL;
	m_pgrnFileInfo = NULL;
	m_pgrnAni = NULL;
	m_models = NULL;
	m_motions = NULL;
#ifdef natek_fix34
	m_texturePathVector.clear();
#endif
#if defined(__BL_GR2_FILE_LOAD_IMPROVE__)
	m_bIsCached = false;
#endif
}

void CGraphicThing::OnClear()
{
	if (m_motions)
		delete [] m_motions;

	if (m_models)
		delete [] m_models;

#if defined(__BL_GR2_FILE_LOAD_IMPROVE__)
	if (m_pgrnFile && !m_bIsCached)
#else
	if (m_pgrnFile)
#endif
		GrannyFreeFile(m_pgrnFile);

	Initialize();
}

CGraphicThing::TType CGraphicThing::Type()
{
	static TType s_type = StringToType("CGraphicThing");
	return s_type;
}

bool CGraphicThing::OnIsEmpty() const
{
	return m_pgrnFile ? false : true;
}

bool CGraphicThing::OnIsType(TType type)
{
	if (CGraphicThing::Type() == type)
		return true;

	return CResource::OnIsType(type);
}

bool CGraphicThing::CreateDeviceObjects()
{
	if (!m_pgrnFileInfo)
		return true;

	for (int m = 0; m < m_pgrnFileInfo->ModelCount; ++m)
	{
		CGrannyModel & rModel = m_models[m];
		rModel.CreateDeviceObjects();
	}

	return true;
}

void CGraphicThing::DestroyDeviceObjects()
{
	if (!m_pgrnFileInfo)
		return;

	for (int m = 0; m < m_pgrnFileInfo->ModelCount; ++m)
	{
		CGrannyModel & rModel = m_models[m];
		rModel.DestroyDeviceObjects();
	}
}

bool CGraphicThing::CheckModelIndex(int iModel) const
{
	if (!m_pgrnFileInfo)
	{
		Tracef("m_pgrnFileInfo == NULL: %s\n", GetFileName());
		return false;
	}

	assert(m_pgrnFileInfo != NULL);

	if (iModel < 0)
		return false;

	if (iModel >= m_pgrnFileInfo->ModelCount)
		return false;

	return true;
}

bool CGraphicThing::CheckMotionIndex(int iMotion) const
{
	// Temporary
	if (!m_pgrnFileInfo)
		return false;
	// Temporary

	assert(m_pgrnFileInfo != NULL);

	if (iMotion < 0)
		return false;

	if (iMotion >= m_pgrnFileInfo->AnimationCount)
		return false;

	return true;
}

CGrannyModel * CGraphicThing::GetModelPointer(int iModel)
{
	assert(CheckModelIndex(iModel));
	assert(m_models != NULL);
	return m_models + iModel;
}

CGrannyMotion * CGraphicThing::GetMotionPointer(int iMotion)
{
	assert(CheckMotionIndex(iMotion));

	if (iMotion >= m_pgrnFileInfo->AnimationCount)
		return NULL;

	assert(m_motions != NULL);
	return (m_motions + iMotion);
}

int CGraphicThing::GetModelCount() const
{
	if (!m_pgrnFileInfo)
		return 0;

	return (m_pgrnFileInfo->ModelCount);
}

int CGraphicThing::GetMotionCount() const
{
	if (!m_pgrnFileInfo)
		return 0;

	return (m_pgrnFileInfo->AnimationCount);
}

#ifdef natek_fix34
	int CGraphicThing::GetTextureCount() const
	{
		return m_texturePathVector.size();
	}

	const char* CGraphicThing::GetTexturePath(int iTexture) const
	{
		if (iTexture < 0)
			return "";

		if (iTexture >= GetTextureCount())
			return "";

		return m_texturePathVector[iTexture].c_str();
	}
#endif


bool CGraphicThing::OnLoad(int iSize, const void * c_pvBuf)
{
	if (!c_pvBuf)
		return false;

	m_pgrnFile = GrannyReadEntireFileFromMemory(iSize, (void *) c_pvBuf);

	if (!m_pgrnFile)
		return false;

    m_pgrnFileInfo = GrannyGetFileInfo(m_pgrnFile);

	if (!m_pgrnFileInfo)
	{
		// DEV: czyścimy nieprawidłowy GR2 od razu, aby zasób w stanie błędu nie trzymał pamięci Granny.
		OnClear();
		return false;
	}

	if (m_pgrnFileInfo->ModelCount > 0 && !LoadModels())
	{
		// DEV: nie oznaczamy częściowo wczytanego modelu jako poprawnego zasobu.
		OnClear();
		return false;
	}

	if (m_pgrnFileInfo->AnimationCount > 0 && !LoadMotions())
	{
		// DEV: nie pozostawiamy modeli bez wymaganych, uszkodzonych motionów.
		OnClear();
		return false;
	}

	return true;
}

// SUPPORT_LOCAL_TEXTURE
static std::string gs_modelLocalPath;

const std::string& GetModelLocalPath()
{
	return gs_modelLocalPath;
}
// END_OF_SUPPORT_LOCAL_TEXTURE

bool CGraphicThing::LoadModels()
{
#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING)
	unsigned __int64 ullStart = 0;
	if (gs_bThingPerformanceProfilingEnabled)
		ullStart = GetThingPerformanceCounter();
#endif

	assert(m_pgrnFile != NULL);
	assert(m_models == NULL);

	if (m_pgrnFileInfo->ModelCount <= 0 || !m_pgrnFileInfo->Models)
	{
		// Brak modeli jest prawidłowy dla pliku zawierającego wyłącznie animacje.
		#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING)
		if (gs_bThingPerformanceProfilingEnabled)
			RecordThingLoadModels(GetThingPerformanceTimeMicroseconds(ullStart, GetThingPerformanceCounter()), m_pgrnFileInfo->ModelCount > 0 && !m_pgrnFileInfo->Models);
		#endif
		return false;
	}

	// SUPPORT_LOCAL_TEXTURE
	const std::string& fileName = GetFileNameString();

	//char localPath[256] = "";
	if (fileName.length() > 2 && fileName[1] != ':')
	{
		int sepPos = fileName.rfind('\\');
		gs_modelLocalPath.assign(fileName, 0, sepPos+1);
	}
	// END_OF_SUPPORT_LOCAL_TEXTURE

	int modelCount = m_pgrnFileInfo->ModelCount;

	m_models = new CGrannyModel[modelCount];

	for (int m = 0; m < modelCount; ++m)
	{
		CGrannyModel & rModel = m_models[m];
		granny_model * pgrnModel = m_pgrnFileInfo->Models[m];

		if (!rModel.CreateFromGrannyModelPointer(pgrnModel))
		{
			#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING)
			if (gs_bThingPerformanceProfilingEnabled)
				RecordThingLoadModels(GetThingPerformanceTimeMicroseconds(ullStart, GetThingPerformanceCounter()), true);
			#endif
			return false;
		}
	}

#ifdef natek_fix34
	m_texturePathVector.clear();

	if (m_pgrnFileInfo && m_pgrnFileInfo->TextureCount > 0)
	{
		for (int i = 0; i < m_pgrnFileInfo->TextureCount; ++i)
		{
			if (m_pgrnFileInfo->Textures[i] && m_pgrnFileInfo->Textures[i]->FromFileName)
				m_texturePathVector.push_back(m_pgrnFileInfo->Textures[i]->FromFileName);
			else
				m_texturePathVector.push_back("");
		}
	}
#endif

#if defined(__BL_GR2_FILE_LOAD_IMPROVE__)
	if (m_bIsCached)
	{
		#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING)
		if (gs_bThingPerformanceProfilingEnabled)
			RecordThingLoadModels(GetThingPerformanceTimeMicroseconds(ullStart, GetThingPerformanceCounter()), false);
		#endif
		return true;
	}
#endif
	GrannyFreeFileSection(m_pgrnFile, GrannyStandardRigidVertexSection);
	GrannyFreeFileSection(m_pgrnFile, GrannyStandardRigidIndexSection);
	GrannyFreeFileSection(m_pgrnFile, GrannyStandardDeformableIndexSection);
	GrannyFreeFileSection(m_pgrnFile, GrannyStandardTextureSection);
	#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING)
	if (gs_bThingPerformanceProfilingEnabled)
		RecordThingLoadModels(GetThingPerformanceTimeMicroseconds(ullStart, GetThingPerformanceCounter()), false);
	#endif
	return true;
}

bool CGraphicThing::LoadMotions()
{
#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING)
	unsigned __int64 ullStart = 0;
	if (gs_bThingPerformanceProfilingEnabled)
		ullStart = GetThingPerformanceCounter();
#endif

	assert(m_pgrnFile != NULL);
	assert(m_motions == NULL);

	if (m_pgrnFileInfo->AnimationCount <= 0 || !m_pgrnFileInfo->Animations)
	{
		// Brak animacji jest prawidłowy dla pliku zawierającego wyłącznie modele.
		#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING)
		if (gs_bThingPerformanceProfilingEnabled)
			RecordThingLoadMotions(GetThingPerformanceTimeMicroseconds(ullStart, GetThingPerformanceCounter()), m_pgrnFileInfo->AnimationCount > 0 && !m_pgrnFileInfo->Animations);
		#endif
		return false;
	}

	int motionCount = m_pgrnFileInfo->AnimationCount;

	m_motions = new CGrannyMotion[motionCount];

	for (int m = 0; m < motionCount; ++m)
		if (!m_motions[m].BindGrannyAnimation(m_pgrnFileInfo->Animations[m]))
		{
			#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING)
			if (gs_bThingPerformanceProfilingEnabled)
				RecordThingLoadMotions(GetThingPerformanceTimeMicroseconds(ullStart, GetThingPerformanceCounter()), true);
			#endif
			return false;
		}

	#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING)
	if (gs_bThingPerformanceProfilingEnabled)
		RecordThingLoadMotions(GetThingPerformanceTimeMicroseconds(ullStart, GetThingPerformanceCounter()), false);
	#endif
	return true;
}



#if defined(__BL_GR2_FILE_LOAD_IMPROVE__)
bool CGraphicThing::LoadNew(granny_file* file, bool cached)
{
	if (!file)
		return false;
	
	m_pgrnFile = file;
	m_pgrnFileInfo = GrannyGetFileInfo(file);
	m_bIsCached = cached;

	if (!m_pgrnFileInfo)
	{
		OnClear();
		return false;
	}

	if (m_pgrnFileInfo->ModelCount > 0 && !LoadModels())
	{
		OnClear();
		return false;
	}

	if (m_pgrnFileInfo->AnimationCount > 0 && !LoadMotions())
	{
		OnClear();
		return false;
	}

	return true;
}
#endif
