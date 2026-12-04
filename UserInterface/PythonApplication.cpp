#include "StdAfx.h"
#include "../eterBase/Error.h"
#include "../eterlib/Camera.h"
#include "../eterlib/AttributeInstance.h"
#include "../gamelib/AreaTerrain.h"
#include "../EterGrnLib/Material.h"
#include "../CWebBrowser/CWebBrowser.h"
#include "resource.h"
#include "PythonApplication.h"
#include "PythonCharacterManager.h"
#include "../EffectLib/EffectManager.h"
#include "ProcessScanner.h"
#include "CheckLatestFiles.h"
#ifdef TELEMETRIA_TELEPORT
#include "../EterBase/TeleportTiming.h"
#endif

#ifdef ENABLE_SWITCHBOT
#include "PythonSwitchbot.h"
#endif

#ifdef ENABLE_PERFORMANCE_IMPROVEMENTS_NEW
#include "PythonPlayerSettingsModule.h"
#endif

#ifdef ENABLE_LOGIN_FLOW_PROFILING
#include "LoginFlowProfiler.h"
#endif

#ifdef ENABLE_GPU_SKINNING
	#include "../EterGrnLib/ModelShader.h"
#endif

extern void GrannyCreateSharedDeformBuffer();
extern void GrannyDestroySharedDeformBuffer();

float MIN_FOG = 2400.0f;
#ifdef ENABLE_STEPTIMER_FPS
float g_specularSpd = 0.42f;
#else
double g_specularSpd=0.007f;
#endif

#ifdef ENABLE_AREA_OPTIMIZATION
DWORD GetUpdateFPS() { return CPythonApplication::Instance().GetUpdateFPS(); }
#endif

CPythonApplication * CPythonApplication::ms_pInstance;

float c_fDefaultCameraRotateSpeed = 1.5f;
float c_fDefaultCameraPitchSpeed = 1.5f;
float c_fDefaultCameraZoomSpeed = 0.05f;



CPythonApplication::CPythonApplication() :
m_bCursorVisible(TRUE),
m_bLiarCursorOn(false),
m_iCursorMode(CURSOR_MODE_HARDWARE),
m_isWindowed(false),
m_isFrameSkipDisable(false),
#if defined(ENABLE_MOUSE_CURSOR_RESET_FIX)
	m_isMiddleMouseButtonPressed(false),
	m_iSavedCursorBeforeCameraMove(0),
#endif

#ifdef FIX_FREEZE_GAME
	m_future_should_continue_processing(false),
	m_future_acknowledged_stop_request(true),
#endif

m_poMouseHandler(NULL),
m_dwUpdateFPS(0),
m_dwRenderFPS(0),
m_fAveRenderTime(0.0f),
m_dwFaceCount(0),
m_fGlobalTime(0.0f),
m_fGlobalElapsedTime(0.0f),
m_dwLButtonDownTime(0),
m_dwLastIdleTime(0)
#ifdef ENABLE_TEST_BENCHMARK
, m_bTestBenchmarkEnabled(false)
, m_dwTestBenchmarkStartTime(0)
, m_dwTestBenchmarkLastLogTime(0)
, m_pkTestBenchmarkFile(NULL)
#endif
#ifdef ENABLE_FIRST_PERSON_CAMERA
, m_bFirstPersonCameraActive(false)
, m_bFirstPersonCameraBlend(false)
, m_fFirstPersonCameraBlendStartTime(0.0f)
#endif
{
#ifndef _DEBUG
	SetEterExceptionHandler();
#endif

#ifndef ENABLE_STEPTIMER_FPS
	CTimer::Instance().UseCustomTime();
#endif
	m_dwWidth = 800;
	m_dwHeight = 600;

	ms_pInstance = this;
	m_isWindowFullScreenEnable = FALSE;
#ifdef ENABLE_WINDOW_RESIZE
	m_isResizing = false;
#endif

	m_v3CenterPosition = D3DXVECTOR3(0.0f, 0.0f, 0.0f);
	m_dwStartLocalTime = ELTimer_GetMSec();
	m_tServerTime = 0;
	m_tLocalStartTime = 0;

	m_iPort = 0;
#ifdef ENABLE_STEPTIMER_FPS
	m_iFPS = STEPTIMER_FPS_LIMIT;
	DX::StepTimer::instance().SetTargetFPS(m_iFPS);
#else
	m_iFPS = 60;
#endif

	m_isActivateWnd = false;
	m_isMinimizedWnd = true;

	m_fRotationSpeed = 0.0f;
	m_fPitchSpeed = 0.0f;
	m_fZoomSpeed = 0.0f;

	m_fFaceSpd=0.0f;

	m_dwFaceAccCount=0;
	m_dwFaceAccTime=0;

	m_dwFaceSpdSum=0;
	m_dwFaceSpdCount=0;

#ifdef ENABLE_TEST_BENCHMARK
	ZeroMemory(&m_kTestBenchmarkData, sizeof(m_kTestBenchmarkData));
#endif

	m_FlyingManager.SetMapManagerPtr(&m_pyBackground);

	m_iCursorNum = CURSOR_SHAPE_NORMAL;
	m_iContinuousCursorNum = CURSOR_SHAPE_NORMAL;

	m_isSpecialCameraMode = FALSE;
	m_fCameraRotateSpeed = c_fDefaultCameraRotateSpeed;
	m_fCameraPitchSpeed = c_fDefaultCameraPitchSpeed;
	m_fCameraZoomSpeed = c_fDefaultCameraZoomSpeed;

	m_iCameraMode = CAMERA_MODE_NORMAL;
	m_fBlendCameraStartTime = 0.0f;
	m_fBlendCameraBlendTime = 0.0f;

	m_iForceSightRange = -1;

	CCameraManager::Instance().AddCamera(EVENT_CAMERA_NUMBER);
#ifdef ENABLE_STEPTIMER_FPS
	timeBeginPeriod(1);
#endif
}

CPythonApplication::~CPythonApplication()
{
#ifdef ENABLE_TEST_BENCHMARK
	if (m_pkTestBenchmarkFile)
	{
		fclose(m_pkTestBenchmarkFile);
		m_pkTestBenchmarkFile = NULL;
	}
#endif
#ifdef ENABLE_STEPTIMER_FPS
	timeEndPeriod(1);
#endif
}

#ifdef ENABLE_TEST_BENCHMARK
void CPythonApplication::SetTestBenchmarkEnabled(bool bEnabled)
{
	if (m_bTestBenchmarkEnabled == bEnabled)
		return;

	m_bTestBenchmarkEnabled = bEnabled;
	STATEMANAGER.SetTestBenchmarkEnabled(bEnabled);

	if (m_bTestBenchmarkEnabled)
	{
		m_dwTestBenchmarkStartTime = ELTimer_GetMSec();
		m_dwTestBenchmarkLastLogTime = m_dwTestBenchmarkStartTime;
		ZeroMemory(&m_kTestBenchmarkData, sizeof(m_kTestBenchmarkData));
		ZeroMemory(m_adwTestBenchmarkFrameTimes, sizeof(m_adwTestBenchmarkFrameTimes));
		m_dwTestBenchmarkFrameSamples = 0;
		__InitializeTestBenchmarkSystemInfo();

		m_pkTestBenchmarkFile = fopen("benchmark_metin2.txt", "at");
		if (!m_pkTestBenchmarkFile)
		{
			TraceError("TEST_BENCHMARK: cannot open benchmark_metin2.txt");
			return;
		}

		fprintf(m_pkTestBenchmarkFile, "# Metin2 test benchmark; Direct3D 9Ex; sample interval 500 ms\n");
		fprintf(m_pkTestBenchmarkFile, "# gpu=%s;cpu=%s;ram_mb=%u\n", m_kTestBenchmarkData.szGPUName, m_kTestBenchmarkData.szCPUName, m_kTestBenchmarkData.dwSystemMemory);
		fprintf(m_pkTestBenchmarkFile, "elapsed_ms;update_fps;render_fps;one_percent_low_fps;max_fps;frame_ms;worst_frame_ms;update_ms;render_ms;game_update_ms;game_render_ms;draw_calls;draw_calls_total;triangles;texture_binds;texture_binds_total;vertex_buffers;vertex_buffers_total;index_buffers;index_buffers_total;faces;vram_available_bytes\n");
		fflush(m_pkTestBenchmarkFile);
	}
	else if (m_pkTestBenchmarkFile)
	{
		fclose(m_pkTestBenchmarkFile);
		m_pkTestBenchmarkFile = NULL;
	}
}

void CPythonApplication::__UpdateTestBenchmarkLog(DWORD dwCurrentTime)
{
	if (!m_pkTestBenchmarkFile || dwCurrentTime - m_dwTestBenchmarkLastLogTime < 500)
		return;

	m_dwTestBenchmarkLastLogTime = dwCurrentTime;

	DWORD dwDrawCalls;
	DWORD dwTextureBinds;
	DWORD dwVertexBuffers;
	DWORD dwIndexBuffers;
	unsigned __int64 ullDrawCalls;
	unsigned __int64 ullTextureBinds;
	unsigned __int64 ullVertexBuffers;
	unsigned __int64 ullIndexBuffers;
	GetTestBenchmarkCommandCounters(&dwDrawCalls, &ullDrawCalls, &dwTextureBinds, &ullTextureBinds,
		&dwVertexBuffers, &ullVertexBuffers, &dwIndexBuffers, &ullIndexBuffers);

	fprintf(m_pkTestBenchmarkFile, "%u;%u;%u;%u;%u;%u;%u;%u;%u;%u;%u;%u;%I64u;%u;%u;%I64u;%u;%I64u;%u;%I64u;%u;%u\n",
		dwCurrentTime - m_dwTestBenchmarkStartTime,
		m_dwUpdateFPS,
		m_dwRenderFPS,
		m_kTestBenchmarkData.dwOnePercentLowFPS,
		m_kTestBenchmarkData.dwMaxFPS,
		m_kTestBenchmarkData.dwFrameTime,
		m_kTestBenchmarkData.dwWorstFrameTime,
		m_kTestBenchmarkData.dwUpdateTime,
		m_kTestBenchmarkData.dwRenderTime,
		m_kTestBenchmarkData.dwGameUpdateTime,
		m_kTestBenchmarkData.dwGameRenderTime,
		dwDrawCalls,
		ullDrawCalls,
		m_kTestBenchmarkData.dwTriangles,
		dwTextureBinds,
		ullTextureBinds,
		dwVertexBuffers,
		ullVertexBuffers,
		dwIndexBuffers,
		ullIndexBuffers,
		m_kTestBenchmarkData.dwFaceCount,
		m_kTestBenchmarkData.dwTextureMemory);
	fflush(m_pkTestBenchmarkFile);
}

void CPythonApplication::__InitializeTestBenchmarkSystemInfo()
{
	strcpy(m_kTestBenchmarkData.szGPUName, "Unknown");
	strcpy(m_kTestBenchmarkData.szCPUName, "Unknown");
	CGraphicBase::GetAdapterDescription(m_kTestBenchmarkData.szGPUName, sizeof(m_kTestBenchmarkData.szGPUName));

	HKEY hKey;
	if (ERROR_SUCCESS == RegOpenKeyExA(HKEY_LOCAL_MACHINE, "HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", 0, KEY_READ, &hKey))
	{
		DWORD dwType = 0;
		DWORD dwSize = sizeof(m_kTestBenchmarkData.szCPUName);
		if (ERROR_SUCCESS != RegQueryValueExA(hKey, "ProcessorNameString", NULL, &dwType, reinterpret_cast<BYTE*>(m_kTestBenchmarkData.szCPUName), &dwSize) || dwType != REG_SZ)
			strcpy(m_kTestBenchmarkData.szCPUName, "Unknown");
		else
			m_kTestBenchmarkData.szCPUName[sizeof(m_kTestBenchmarkData.szCPUName) - 1] = '\0';

		RegCloseKey(hKey);
	}

	MEMORYSTATUSEX memoryStatus;
	ZeroMemory(&memoryStatus, sizeof(memoryStatus));
	memoryStatus.dwLength = sizeof(memoryStatus);
	if (GlobalMemoryStatusEx(&memoryStatus))
		m_kTestBenchmarkData.dwSystemMemory = static_cast<DWORD>(memoryStatus.ullTotalPhys / (1024 * 1024));
}

DWORD CPythonApplication::__GetTestBenchmarkOnePercentLowFPS() const
{
	if (m_dwTestBenchmarkFrameSamples < 100)
		return 0;

	DWORD dwWorstFrameCount = (m_dwTestBenchmarkFrameSamples + 99) / 100;
	DWORD dwFrameCount = 0;
	for (int i = 1000; i >= 0; --i)
	{
		dwFrameCount += m_adwTestBenchmarkFrameTimes[i];
		if (dwFrameCount >= dwWorstFrameCount)
			return i ? 1000 / i : 0;
	}

	return 0;
}

void CPythonApplication::GetTestBenchmarkCommandCounters(DWORD* pdwDrawCalls, unsigned __int64* pullDrawCalls,
	DWORD* pdwTextureBinds, unsigned __int64* pullTextureBinds,
	DWORD* pdwVertexBuffers, unsigned __int64* pullVertexBuffers,
	DWORD* pdwIndexBuffers, unsigned __int64* pullIndexBuffers) const
{
	*pdwDrawCalls = STATEMANAGER.GetTestBenchmarkDrawCalls();
	*pullDrawCalls = STATEMANAGER.GetTestBenchmarkDrawCallsTotal();
	*pdwTextureBinds = STATEMANAGER.GetTestBenchmarkTextureBinds();
	*pullTextureBinds = STATEMANAGER.GetTestBenchmarkTextureBindsTotal();
	*pdwVertexBuffers = STATEMANAGER.GetTestBenchmarkVertexBuffers();
	*pullVertexBuffers = STATEMANAGER.GetTestBenchmarkVertexBuffersTotal();
	*pdwIndexBuffers = STATEMANAGER.GetTestBenchmarkIndexBuffers();
	*pullIndexBuffers = STATEMANAGER.GetTestBenchmarkIndexBuffersTotal();
}
#endif

void CPythonApplication::GetMousePosition(POINT* ppt)
{
	CMSApplication::GetMousePosition(ppt);
}

void CPythonApplication::SetMinFog(float fMinFog)
{
	MIN_FOG = fMinFog;
}

void CPythonApplication::SetFrameSkip(bool isEnable)
{
	if (isEnable)
		m_isFrameSkipDisable=false;
	else
		m_isFrameSkipDisable=true;
}

void CPythonApplication::NotifyHack(const char* c_szFormat, ...)
{
	char szBuf[1024];

	va_list args;
	va_start(args, c_szFormat);
	_vsnprintf(szBuf, sizeof(szBuf), c_szFormat, args);
	va_end(args);
	m_pyNetworkStream.NotifyHack(szBuf);
}

void CPythonApplication::GetInfo(UINT eInfo, std::string* pstInfo)
{
	switch (eInfo)
	{
	case INFO_ACTOR:
		m_kChrMgr.GetInfo(pstInfo);
		break;
	case INFO_EFFECT:
		m_kEftMgr.GetInfo(pstInfo);
		break;
	case INFO_ITEM:
		m_pyItem.GetInfo(pstInfo);
		break;
	case INFO_TEXTTAIL:
		m_pyTextTail.GetInfo(pstInfo);
		break;
	}
}

#ifdef ABORT_TRACEBACK_UPDATE
void CPythonApplication::Abort()
{
	TraceError("============================================================================================================");
	TraceError("Abort!!!!\n\n");

	PyThreadState* tstate = PyThreadState_GET();
	if (tstate)
	{
		for (PyFrameObject* frame = tstate->frame; frame; frame = frame->f_back)
		{
			PyCodeObject* f_code = frame->f_code;
			if (!f_code || !f_code->co_filename || !f_code->co_name)
				continue;

			const char* filename = PyString_AsString(f_code->co_filename);
			const char* funcname = PyString_AsString(f_code->co_name);
			TraceError("filename=%s, name=%s", filename, funcname);
		}
	}

	PostQuitMessage(0);
}
#else
void CPythonApplication::Abort()
{
	TraceError("============================================================================================================");
	TraceError("Abort!!!!\n\n");

	PostQuitMessage(0);
}
#endif


void CPythonApplication::Exit()
{
	PostQuitMessage(0);
}

bool PERF_CHECKER_RENDER_GAME = false;

#ifdef TELEMETRIA_TELEPORT
static bool TeleportTiming_GetMarkTime(const TeleportTiming::STimeline& c_rTimeline, const char* c_szName, DWORD* pdwTime)
{
	for (std::vector<TeleportTiming::SMark>::const_iterator it = c_rTimeline.vecMarks.begin(); it != c_rTimeline.vecMarks.end(); ++it)
	{
		if (it->stName == c_szName)
		{
			*pdwTime = it->dwTime;
			return true;
		}
	}

	return false;
}

static void TeleportTiming_FormatInterval(char* szBuffer, size_t stBufferSize, DWORD dwStart, DWORD dwEnd, bool bHasStart, bool bHasEnd)
{
	if (!bHasStart || !bHasEnd)
	{
		snprintf(szBuffer, stBufferSize, "-");
		return;
	}

	snprintf(szBuffer, stBufferSize, "%u", dwEnd - dwStart);
}

static void TeleportTiming_Finish()
{
	TeleportTiming::STimeline& rkTimeline = TeleportTiming::Get();
	if (!rkTimeline.bActive || !rkTimeline.bWaitFirstFrame)
		return;

	TeleportTiming::Mark("first_frame");
	rkTimeline.bWaitFirstFrame = false;

	DWORD dwPhaseSelect = 0;
	DWORD dwMainChr = 0;
	DWORD dwMapStart = 0;
	DWORD dwMapEnd = 0;
	DWORD dwGameInit = 0;
	DWORD dwGameInitEnd = 0;
	DWORD dwEnterGame = 0;
	DWORD dwPhaseGame = 0;
	DWORD dwFirstFrame = 0;
	const bool bHasPhaseSelect = TeleportTiming_GetMarkTime(rkTimeline, "phase_select", &dwPhaseSelect);
	const bool bHasMainChr = TeleportTiming_GetMarkTime(rkTimeline, "mainchr", &dwMainChr);
	const bool bHasMapStart = TeleportTiming_GetMarkTime(rkTimeline, "map_start", &dwMapStart);
	const bool bHasMapEnd = TeleportTiming_GetMarkTime(rkTimeline, "map_end", &dwMapEnd);
	const bool bHasGameInit = TeleportTiming_GetMarkTime(rkTimeline, "py_game_init", &dwGameInit);
	const bool bHasGameInitEnd = TeleportTiming_GetMarkTime(rkTimeline, "py_game_init_end", &dwGameInitEnd);
	const bool bHasEnterGame = TeleportTiming_GetMarkTime(rkTimeline, "entergame", &dwEnterGame);
	const bool bHasPhaseGame = TeleportTiming_GetMarkTime(rkTimeline, "phase_game", &dwPhaseGame);
	const bool bHasFirstFrame = TeleportTiming_GetMarkTime(rkTimeline, "first_frame", &dwFirstFrame);

	char szConnect[16];
	char szLoading[16];
	char szMap[16];
	char szInterface[16];
	char szEnter[16];
	char szFirstFrame[16];
	TeleportTiming_FormatInterval(szConnect, sizeof(szConnect), rkTimeline.dwStart, dwPhaseSelect, true, bHasPhaseSelect);
	TeleportTiming_FormatInterval(szLoading, sizeof(szLoading), dwPhaseSelect, dwMainChr, bHasPhaseSelect, bHasMainChr);
	TeleportTiming_FormatInterval(szMap, sizeof(szMap), dwMapStart, dwMapEnd, bHasMapStart, bHasMapEnd);
	TeleportTiming_FormatInterval(szInterface, sizeof(szInterface), dwGameInit, dwGameInitEnd, bHasGameInit, bHasGameInitEnd);
	TeleportTiming_FormatInterval(szEnter, sizeof(szEnter), dwEnterGame, dwPhaseGame, bHasEnterGame, bHasPhaseGame);
	TeleportTiming_FormatInterval(szFirstFrame, sizeof(szFirstFrame), dwPhaseGame, dwFirstFrame, bHasPhaseGame, bHasFirstFrame);

	const DWORD dwTotal = (bHasFirstFrame ? dwFirstFrame : ELTimer_GetMSec()) - rkTimeline.dwStart;
	char szChat[512];
	snprintf(szChat, sizeof(szChat),
		"[TELEPORT] %u ms: polaczenie %s | do ladowania %s | mapa %s (teren %u, obiekty %u) | interfejs %s | wejscie %s | 1. klatka %s",
		dwTotal, szConnect, szLoading, szMap, rkTimeline.dwTerrainMs, rkTimeline.dwAreaMs, szInterface, szEnter, szFirstFrame);

	CPythonChat::Instance().AppendChat(CHAT_TYPE_INFO, szChat);

	FILE* fp = fopen("teleport_timing.txt", "a");
	if (fp)
	{
		time_t tNow = time(NULL);
		struct tm* ptmNow = localtime(&tNow);
		if (ptmNow)
		{
			fprintf(fp, "[%04d-%02d-%02d %02d:%02d:%02d] %s %s -> %s, razem %u ms\n",
				ptmNow->tm_year + 1900, ptmNow->tm_mon + 1, ptmNow->tm_mday,
				ptmNow->tm_hour, ptmNow->tm_min, ptmNow->tm_sec,
				rkTimeline.stKind.c_str(), rkTimeline.stFromMap.c_str(), rkTimeline.stToMap.c_str(), dwTotal);
		}

		DWORD dwPrevious = rkTimeline.dwStart;
		for (std::vector<TeleportTiming::SMark>::const_iterator it = rkTimeline.vecMarks.begin(); it != rkTimeline.vecMarks.end(); ++it)
		{
			fprintf(fp, "%7u ms  (+%5u)  %s\n", it->dwTime - rkTimeline.dwStart, it->dwTime - dwPrevious, it->stName.c_str());
			dwPrevious = it->dwTime;
		}

		fprintf(fp, "mapa: teren %u ms, obiekty %u ms, sektory %u\n", rkTimeline.dwTerrainMs, rkTimeline.dwAreaMs, rkTimeline.dwMapSectorCount);
		fprintf(fp, "%s\n\n", szChat);
		fclose(fp);
	}

	TeleportTiming::End();
}
#endif

void CPythonApplication::RenderGame()
{
#ifdef ENABLE_TEST_BENCHMARK
	DWORD dwBenchmarkRenderStart = 0;
	if (m_bTestBenchmarkEnabled)
		dwBenchmarkRenderStart = ELTimer_GetMSec();
#endif

#ifdef ENABLE_GPU_SKINNING
	// Increment frame ID to invalidate per-frame caching (lighting, matrices)
	CGrannyModelShader::IncrementFrameID();
#endif

	if (!PERF_CHECKER_RENDER_GAME)
	{
		float fAspect=m_kWndMgr.GetAspect();
		float fFarClip=m_pyBackground.GetFarClip();

#if defined(ENABLE_FOV_OPTION)
		m_pyGraphic.SetPerspective(CPythonSystem::Instance().GetFOV(), fAspect, 100.0, fFarClip);
#else
		m_pyGraphic.SetPerspective(30.0f, fAspect, 100.0, fFarClip);
#endif

#ifdef ENABLE_TEST_BENCHMARK
		DWORD dwBenchmarkCullingStart = 0;
		if (m_bTestBenchmarkEnabled)
			dwBenchmarkCullingStart = ELTimer_GetMSec();
#endif
		CCullingManager::Instance().Process();
#ifdef ENABLE_TEST_BENCHMARK
		if (m_bTestBenchmarkEnabled)
			m_kTestBenchmarkData.dwCullingTime += ELTimer_GetMSec() - dwBenchmarkCullingStart;
#endif

		m_kChrMgr.Deform();

		m_pyBackground.RenderCharacterShadowToTexture();

		m_pyGraphic.SetGameRenderState();
		m_pyGraphic.PushState();

		{
			long lx, ly;
			m_kWndMgr.GetMousePosition(lx, ly);
			m_pyGraphic.SetCursorPosition(lx, ly);
		}

#ifdef ENABLE_TEST_BENCHMARK
		DWORD dwBenchmarkWorldStart = 0;
		if (m_bTestBenchmarkEnabled)
			dwBenchmarkWorldStart = ELTimer_GetMSec();
#endif
		m_pyBackground.RenderSky();

		m_pyBackground.RenderBeforeLensFlare();

		m_pyBackground.RenderCloud();

		m_pyBackground.BeginEnvironment();
		m_pyBackground.Render();

		m_pyBackground.SetCharacterDirLight();
#ifdef ENABLE_TEST_BENCHMARK
		if (m_bTestBenchmarkEnabled)
			m_kTestBenchmarkData.dwWorldRenderTime = ELTimer_GetMSec() - dwBenchmarkWorldStart;

		DWORD dwBenchmarkCharacterStart = ELTimer_GetMSec();
#endif
		m_kChrMgr.Render();
#ifdef ENABLE_TEST_BENCHMARK
		if (m_bTestBenchmarkEnabled)
			m_kTestBenchmarkData.dwCharacterRenderTime = ELTimer_GetMSec() - dwBenchmarkCharacterStart;
#endif

		m_pyBackground.SetBackgroundDirLight();
		m_pyBackground.RenderWater();
		m_pyBackground.RenderSnow();
#ifdef ENABLE_TEST_BENCHMARK
		DWORD dwBenchmarkEffectStart = 0;
		if (m_bTestBenchmarkEnabled)
			dwBenchmarkEffectStart = ELTimer_GetMSec();
#endif
		m_pyBackground.RenderEffect();

		m_pyBackground.EndEnvironment();

		m_kEftMgr.Render();
#ifdef ENABLE_TEST_BENCHMARK
		if (m_bTestBenchmarkEnabled)
			m_kTestBenchmarkData.dwEffectRenderTime = ELTimer_GetMSec() - dwBenchmarkEffectStart;

		DWORD dwBenchmarkItemStart = ELTimer_GetMSec();
#endif
		m_pyItem.Render();
#ifdef ENABLE_TEST_BENCHMARK
		if (m_bTestBenchmarkEnabled)
			m_kTestBenchmarkData.dwItemRenderTime = ELTimer_GetMSec() - dwBenchmarkItemStart;
#endif
		m_FlyingManager.Render();

		m_pyBackground.BeginEnvironment();
		m_pyBackground.RenderPCBlocker();
		m_pyBackground.EndEnvironment();

		m_pyBackground.RenderAfterLensFlare();

#ifdef ENABLE_TEST_BENCHMARK
		if (m_bTestBenchmarkEnabled)
			m_kTestBenchmarkData.dwGameRenderTime = ELTimer_GetMSec() - dwBenchmarkRenderStart;
#endif
		#ifdef TELEMETRIA_TELEPORT
		TeleportTiming_Finish();
		#endif


		return;
	}

	DWORD t1=ELTimer_GetMSec();
	m_kChrMgr.Deform();
	DWORD t2=ELTimer_GetMSec();
	DWORD t3=ELTimer_GetMSec();
	m_pyBackground.RenderCharacterShadowToTexture();
	DWORD t4=ELTimer_GetMSec();

	m_pyGraphic.SetGameRenderState();
	m_pyGraphic.PushState();

	float fAspect=m_kWndMgr.GetAspect();
	float fFarClip=m_pyBackground.GetFarClip();

#if defined(ENABLE_FOV_OPTION)
	m_pyGraphic.SetPerspective(CPythonSystem::Instance().GetFOV(), fAspect, 100.0, fFarClip);
#else
	m_pyGraphic.SetPerspective(30.0f, fAspect, 100.0, fFarClip);
#endif

	DWORD t5=ELTimer_GetMSec();

	CCullingManager::Instance().Process();

	DWORD t6=ELTimer_GetMSec();

	{
		long lx, ly;
		m_kWndMgr.GetMousePosition(lx, ly);
		m_pyGraphic.SetCursorPosition(lx, ly);
	}

	m_pyBackground.RenderSky();
	DWORD t7=ELTimer_GetMSec();
	m_pyBackground.RenderBeforeLensFlare();
	DWORD t8=ELTimer_GetMSec();
	m_pyBackground.RenderCloud();
	DWORD t9=ELTimer_GetMSec();
	m_pyBackground.BeginEnvironment();
	m_pyBackground.Render();

	m_pyBackground.SetCharacterDirLight();
	DWORD t10=ELTimer_GetMSec();
	m_kChrMgr.Render();
	DWORD t11=ELTimer_GetMSec();

	m_pyBackground.SetBackgroundDirLight();
	m_pyBackground.RenderWater();
	DWORD t12=ELTimer_GetMSec();
	m_pyBackground.RenderEffect();
	DWORD t13=ELTimer_GetMSec();
	m_pyBackground.EndEnvironment();
	m_kEftMgr.Render();
	DWORD t14=ELTimer_GetMSec();
	m_pyItem.Render();
	DWORD t15=ELTimer_GetMSec();
	m_FlyingManager.Render();
	DWORD t16=ELTimer_GetMSec();
	m_pyBackground.BeginEnvironment();
	m_pyBackground.RenderPCBlocker();
	m_pyBackground.EndEnvironment();
	DWORD t17=ELTimer_GetMSec();
	m_pyBackground.RenderAfterLensFlare();
	DWORD t18=ELTimer_GetMSec();
	DWORD tEnd=ELTimer_GetMSec();


#ifdef TELEMETRIA_TELEPORT
	TeleportTiming_Finish();
#endif

#ifdef ENABLE_TEST_BENCHMARK
	if (m_bTestBenchmarkEnabled)
	{
		m_kTestBenchmarkData.dwGameRenderTime = tEnd - t1;
		m_kTestBenchmarkData.dwCullingTime += t6 - t5;
		m_kTestBenchmarkData.dwWorldRenderTime = t10 - t6;
		m_kTestBenchmarkData.dwCharacterRenderTime = t11 - t10;
		m_kTestBenchmarkData.dwEffectRenderTime = t14 - t13;
		m_kTestBenchmarkData.dwItemRenderTime = t15 - t14;
	}
#endif

	if (GetAsyncKeyState(VK_Z))
		STATEMANAGER.SetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);

	if (tEnd-t1<3)
		return;

	static FILE* fp=fopen("perf_game_render.txt", "w");

	fprintf(fp, "GR.Total %d (Time %d)\n", tEnd-t1, ELTimer_GetMSec());
	fprintf(fp, "GR.DFM %d\n", t2-t1);
	fprintf(fp, "GR.EFT.UP %d\n", t3-t2);
	fprintf(fp, "GR.SHW %d\n", t4-t3);
	fprintf(fp, "GR.STT %d\n", t5-t4);
	fprintf(fp, "GR.CLL %d\n", t6-t5);
	fprintf(fp, "GR.BG.SKY %d\n", t7-t6);
	fprintf(fp, "GR.BG.LEN %d\n", t8-t7);
	fprintf(fp, "GR.BG.CLD %d\n", t9-t8);
	fprintf(fp, "GR.BG.MAIN %d\n", t10-t9);
	fprintf(fp, "GR.CHR %d\n",	t11-t10);
	fprintf(fp, "GR.BG.WTR %d\n", t12-t11);
	fprintf(fp, "GR.BG.EFT %d\n", t13-t12);
	fprintf(fp, "GR.EFT %d\n", t14-t13);
	fprintf(fp, "GR.ITM %d\n", t15-t14);
	fprintf(fp, "GR.FLY %d\n", t16-t15);
	fprintf(fp, "GR.BG.BLK %d\n", t17-t16);
	fprintf(fp, "GR.BG.LEN %d\n", t18-t17);

	fflush(fp);
}

void CPythonApplication::UpdateGame()
{
	DWORD t1=ELTimer_GetMSec();
	POINT ptMouse;
	GetMousePosition(&ptMouse);

	CGraphicTextInstance::Hyperlink_UpdateMousePos(ptMouse.x, ptMouse.y);

	DWORD t2=ELTimer_GetMSec();

	//if (m_isActivateWnd)
	{
		CScreen s;
		float fAspect = UI::CWindowManager::Instance().GetAspect();
		float fFarClip = CPythonBackground::Instance().GetFarClip();

#if defined(ENABLE_FOV_OPTION)
		s.SetPerspective(CPythonSystem::Instance().GetFOV(), fAspect, 100.0f, fFarClip);
#else
		s.SetPerspective(30.0f, fAspect, 100.0f, fFarClip);
#endif
		s.BuildViewFrustum();
	}

	DWORD t3=ELTimer_GetMSec();
	TPixelPosition kPPosMainActor;
	m_pyPlayer.NEW_GetMainActorPosition(&kPPosMainActor);

	DWORD t4=ELTimer_GetMSec();
	m_pyBackground.Update(kPPosMainActor.x, kPPosMainActor.y, kPPosMainActor.z);
#ifdef ENABLE_AREA_OPTIMIZATION
	CPythonNetworkStream::Instance().TryRefreshHeightsAfterWarp();
#endif
	DWORD t5=ELTimer_GetMSec();
	m_GameEventManager.SetCenterPosition(kPPosMainActor.x, kPPosMainActor.y, kPPosMainActor.z);
	m_GameEventManager.Update();

	DWORD t6=ELTimer_GetMSec();
	m_kChrMgr.Update();
	DWORD t7=ELTimer_GetMSec();
#ifdef ENABLE_EFFECT_LIMIT
	CEffectManager::SetMainPlayerPosition(D3DXVECTOR3(kPPosMainActor.x, -kPPosMainActor.y, kPPosMainActor.z));
#endif
	m_kEftMgr.Update(); //@fixme029
	m_kEftMgr.UpdateSound();
	DWORD t8=ELTimer_GetMSec();
	m_FlyingManager.Update();
	DWORD t9=ELTimer_GetMSec();
	m_pyItem.Update(ptMouse);
	DWORD t10=ELTimer_GetMSec();
	m_pyPlayer.Update();
	DWORD t11=ELTimer_GetMSec();

	m_pyPlayer.NEW_GetMainActorPosition(&kPPosMainActor);
	SetCenterPosition(kPPosMainActor.x, kPPosMainActor.y, kPPosMainActor.z);
	DWORD t12=ELTimer_GetMSec();

#ifdef ENABLE_TEST_BENCHMARK
	if (m_bTestBenchmarkEnabled)
	{
		m_kTestBenchmarkData.dwGameUpdateTime = t12 - t1;
		m_kTestBenchmarkData.dwWorldRenderTime = t5 - t4;
		m_kTestBenchmarkData.dwCharacterRenderTime = t7 - t6;
		m_kTestBenchmarkData.dwEffectRenderTime = t8 - t7;
		m_kTestBenchmarkData.dwItemRenderTime = t10 - t9;
		m_kTestBenchmarkData.dwPlayerUpdateTime = t11 - t10;
	}
#endif

	if (PERF_CHECKER_RENDER_GAME)
	{
		if (t12-t1>5)
		{
			static FILE* fp=fopen("perf_game_update.txt", "w");

			fprintf(fp, "GU.Total %d (Time %d)\n", t12-t1, ELTimer_GetMSec());
			fprintf(fp, "GU.GMP %d\n", t2-t1);
			fprintf(fp, "GU.SCR %d\n", t3-t2);
			fprintf(fp, "GU.MPS %d\n", t4-t3);
			fprintf(fp, "GU.BG %d\n", t5-t4);
			fprintf(fp, "GU.GEM %d\n", t6-t5);
			fprintf(fp, "GU.CHR %d\n", t7-t6);
			fprintf(fp, "GU.EFT %d\n", t8-t7);
			fprintf(fp, "GU.FLY %d\n", t9-t8);
			fprintf(fp, "GU.ITM %d\n", t10-t9);
			fprintf(fp, "GU.PLR %d\n", t11-t10);
			fprintf(fp, "GU.POS %d\n", t12-t11);
			fflush(fp);
		}
	}
}

void CPythonApplication::SkipRenderBuffering(DWORD dwSleepMSec)
{
	m_dwBufSleepSkipTime=ELTimer_GetMSec()+dwSleepMSec;
}

bool CPythonApplication::Process()
{
#if defined(CHECK_LATEST_DATA_FILES)
	if (CheckLatestFiles_PollEvent())
		return false;
#endif
	ELTimer_SetFrameMSec();

	// 	m_Profiler.Clear();
	DWORD dwStart = ELTimer_GetMSec();

	///////////////////////////////////////////////////////////////////////////////////////////////////
	static DWORD	s_dwUpdateFrameCount = 0;
	static DWORD	s_dwRenderFrameCount = 0;
	static DWORD	s_dwFaceCount = 0;
	static UINT		s_uiLoad = 0;
	static DWORD	s_dwCheckTime = ELTimer_GetMSec();

	if (ELTimer_GetMSec() - s_dwCheckTime > 1000)
	{
		m_dwUpdateFPS		= s_dwUpdateFrameCount;
		m_dwRenderFPS		= s_dwRenderFrameCount;
		m_dwLoad			= s_uiLoad;

		m_dwFaceCount		= s_dwFaceCount / max(1, s_dwRenderFrameCount);

		s_dwCheckTime		= ELTimer_GetMSec();

		s_uiLoad = s_dwFaceCount = s_dwUpdateFrameCount = s_dwRenderFrameCount = 0;
	}

	// Update Time
	static BOOL s_bFrameSkip = false;
#ifndef ENABLE_STEPTIMER_FPS
	static UINT s_uiNextFrameTime = ELTimer_GetMSec();
#endif

#ifdef __PERFORMANCE_CHECK__
	DWORD dwUpdateTime1=ELTimer_GetMSec();
#endif
#ifdef ENABLE_STEPTIMER_FPS
	DX::StepTimer& rkTimer = DX::StepTimer::instance();
	rkTimer.Tick([]() {});
	CTimer::Instance().SetStep(
		static_cast<DWORD>(rkTimer.GetTotalMillieSeconds()),
		static_cast<DWORD>(rkTimer.GetElapsedMillieSeconds()));

	m_fGlobalElapsedTime = static_cast<float>(rkTimer.GetElapsedSeconds());
	m_fGlobalTime = static_cast<float>(rkTimer.GetTotalSeconds());
#else
	CTimer& rkTimer=CTimer::Instance();
	rkTimer.Advance();

	m_fGlobalTime = rkTimer.GetCurrentSecond();
	m_fGlobalElapsedTime = rkTimer.GetElapsedSecond();
#endif

#ifndef ENABLE_STEPTIMER_FPS
	UINT uiFrameTime = rkTimer.GetElapsedMilliecond();
	s_uiNextFrameTime += uiFrameTime;
#endif

	DWORD updatestart = ELTimer_GetMSec();
#ifdef ENABLE_TEST_BENCHMARK
	DWORD dwBenchmarkNetworkStart = 0;
	if (m_bTestBenchmarkEnabled)
	{
		m_kTestBenchmarkData.dwCullingTime = 0;
		dwBenchmarkNetworkStart = ELTimer_GetMSec();
	}
#endif
#ifdef __PERFORMANCE_CHECK__
	DWORD dwUpdateTime2=ELTimer_GetMSec();
#endif
	// Network I/O
	m_pyNetworkStream.Process();
	//m_pyNetworkDatagram.Process();

	m_kGuildMarkUploader.Process();

	m_kGuildMarkDownloader.Process();
	m_kAccountConnector.Process();
#ifdef ENABLE_TEST_BENCHMARK
	if (m_bTestBenchmarkEnabled)
		m_kTestBenchmarkData.dwNetworkTime = ELTimer_GetMSec() - dwBenchmarkNetworkStart;
#endif

#ifdef __PERFORMANCE_CHECK__
	DWORD dwUpdateTime3=ELTimer_GetMSec();
#endif
	//////////////////////
	// Input Process
	// Keyboard
#ifdef ENABLE_TEST_BENCHMARK
	DWORD dwBenchmarkInputStart = 0;
	if (m_bTestBenchmarkEnabled)
		dwBenchmarkInputStart = ELTimer_GetMSec();
#endif
	UpdateKeyboard();
#ifdef __PERFORMANCE_CHECK__
	DWORD dwUpdateTime4=ELTimer_GetMSec();
#endif
	// Mouse
	POINT Point;
	if (GetCursorPos(&Point))
	{
		ScreenToClient(m_hWnd, &Point);
		OnMouseMove(Point.x, Point.y);
	}
#ifdef ENABLE_TEST_BENCHMARK
	if (m_bTestBenchmarkEnabled)
		m_kTestBenchmarkData.dwInputTime = ELTimer_GetMSec() - dwBenchmarkInputStart;
#endif
	//////////////////////
#ifdef __PERFORMANCE_CHECK__
	DWORD dwUpdateTime5=ELTimer_GetMSec();
#endif
	//if (m_isActivateWnd)
#ifdef ENABLE_TEST_BENCHMARK
	DWORD dwBenchmarkResourceStart = 0;
	if (m_bTestBenchmarkEnabled)
		dwBenchmarkResourceStart = ELTimer_GetMSec();
#endif
	__UpdateCamera();
#ifdef __PERFORMANCE_CHECK__
	DWORD dwUpdateTime6=ELTimer_GetMSec();
#endif
	// Update Game Playing
	CResourceManager::Instance().Update();
#ifdef ENABLE_PERFORMANCE_IMPROVEMENTS_NEW
	// DEV: porcjujemy preload GR2 w głównym wątku, aby nie blokować ekranu logowania ani nie łamać bezpieczeństwa Granny/D3D.
	CPythonPlayerSettingsModule::Instance().UpdatePreCache();
#endif
#ifdef ENABLE_TEST_BENCHMARK
	if (m_bTestBenchmarkEnabled)
		m_kTestBenchmarkData.dwResourceTime = ELTimer_GetMSec() - dwBenchmarkResourceStart;
#endif
#ifdef __PERFORMANCE_CHECK__
	DWORD dwUpdateTime7=ELTimer_GetMSec();
#endif
	OnCameraUpdate();
#ifdef __PERFORMANCE_CHECK__
	DWORD dwUpdateTime8=ELTimer_GetMSec();
#endif
	OnMouseUpdate();
#ifdef __PERFORMANCE_CHECK__
	DWORD dwUpdateTime9=ELTimer_GetMSec();
#endif
#ifdef ENABLE_TEST_BENCHMARK
	DWORD dwBenchmarkUIUpdateStart = 0;
	if (m_bTestBenchmarkEnabled)
		dwBenchmarkUIUpdateStart = ELTimer_GetMSec();
#endif
	OnUIUpdate();
#ifdef ENABLE_TEST_BENCHMARK
	if (m_bTestBenchmarkEnabled)
		m_kTestBenchmarkData.dwUIUpdateTime = ELTimer_GetMSec() - dwBenchmarkUIUpdateStart;
#endif

#ifdef __PERFORMANCE_CHECK__
	DWORD dwUpdateTime10=ELTimer_GetMSec();

	if (dwUpdateTime10-dwUpdateTime1>10)
	{
		static FILE* fp=fopen("perf_app_update.txt", "w");

		fprintf(fp, "AU.Total %d (Time %d)\n", dwUpdateTime9-dwUpdateTime1, ELTimer_GetMSec());
		fprintf(fp, "AU.TU %d\n", dwUpdateTime2-dwUpdateTime1);
		fprintf(fp, "AU.NU %d\n", dwUpdateTime3-dwUpdateTime2);
		fprintf(fp, "AU.KU %d\n", dwUpdateTime4-dwUpdateTime3);
		fprintf(fp, "AU.MP %d\n", dwUpdateTime5-dwUpdateTime4);
		fprintf(fp, "AU.CP %d\n", dwUpdateTime6-dwUpdateTime5);
		fprintf(fp, "AU.RU %d\n", dwUpdateTime7-dwUpdateTime6);
		fprintf(fp, "AU.CU %d\n", dwUpdateTime8-dwUpdateTime7);
		fprintf(fp, "AU.MU %d\n", dwUpdateTime9-dwUpdateTime8);
		fprintf(fp, "AU.UU %d\n", dwUpdateTime10-dwUpdateTime9);
		fprintf(fp, "----------------------------------\n");
		fflush(fp);
	}
#endif

	m_dwCurUpdateTime = ELTimer_GetMSec() - updatestart;

#ifndef ENABLE_STEPTIMER_FPS
	DWORD dwCurrentTime = ELTimer_GetMSec();
	BOOL  bCurrentLateUpdate = FALSE;

	s_bFrameSkip = false;

	if (dwCurrentTime > s_uiNextFrameTime)
	{
		int dt = dwCurrentTime - s_uiNextFrameTime;
		int nAdjustTime = ((float)dt / (float)uiFrameTime) * uiFrameTime;

		if ( dt >= 500 )
		{
			s_uiNextFrameTime += nAdjustTime;
			printf("FrameSkip Adjusting... %d\n",nAdjustTime);
			CTimer::Instance().Adjust(nAdjustTime);
		}
		s_bFrameSkip = true;
		bCurrentLateUpdate = TRUE;
	}

	if (m_isFrameSkipDisable)
		s_bFrameSkip = false;
#else
	s_bFrameSkip = false;
#endif

	if (!s_bFrameSkip)
	{
#ifdef ENABLE_STEPTIMER_FPS
		float fSpecularMove = g_specularSpd * m_fGlobalElapsedTime;
		CGrannyMaterial::TranslateSpecularMatrix(fSpecularMove, fSpecularMove, 0.0f);
#else
		CGrannyMaterial::TranslateSpecularMatrix(g_specularSpd, g_specularSpd, 0.0f);
#endif

		DWORD dwRenderStartTime = ELTimer_GetMSec();

		bool canRender = true;

		if (m_isMinimizedWnd)
		{
			canRender = false;
		}
		else
		{
			if (m_pyGraphic.IsLostDevice())
			{
				CPythonBackground& rkBG = CPythonBackground::Instance();
				rkBG.ReleaseCharacterShadowTexture();

				if (m_pyGraphic.RestoreDevice())
					rkBG.CreateCharacterShadowTexture();
				else
					canRender = false;
			}
		}

		if (!IsActive())
		{
			SkipRenderBuffering(3000);
		}

		if (!canRender)
		{
			SkipRenderBuffering(3000);
		}
		else
		{
			// RestoreLostDevice
#ifdef ENABLE_TEST_BENCHMARK
			DWORD dwBenchmarkCullingStart = 0;
			if (m_bTestBenchmarkEnabled)
				dwBenchmarkCullingStart = ELTimer_GetMSec();
#endif
			CCullingManager::Instance().Update();
#ifdef ENABLE_TEST_BENCHMARK
			if (m_bTestBenchmarkEnabled)
				m_kTestBenchmarkData.dwCullingTime += ELTimer_GetMSec() - dwBenchmarkCullingStart;
			if (m_bTestBenchmarkEnabled)
				STATEMANAGER.ResetTestBenchmarkStats();
#endif
			if (m_pyGraphic.Begin())
			{
				m_pyGraphic.ClearDepthBuffer();

#ifdef _DEBUG
				m_pyGraphic.SetClearColor(0.3f, 0.3f, 0.3f);
				m_pyGraphic.Clear();
#endif

				/////////////////////
				// Interface
				m_pyGraphic.SetInterfaceRenderState();

#ifdef ENABLE_TEST_BENCHMARK
				DWORD dwBenchmarkUIRenderStart = 0;
				if (m_bTestBenchmarkEnabled)
					dwBenchmarkUIRenderStart = ELTimer_GetMSec();
#endif
				OnUIRender();
				OnMouseRender();
#ifdef ENABLE_TEST_BENCHMARK
				if (m_bTestBenchmarkEnabled)
					m_kTestBenchmarkData.dwUIRenderTime = ELTimer_GetMSec() - dwBenchmarkUIRenderStart;
#endif
				/////////////////////

#ifdef ENABLE_GPU_SKINNING
				// Final cleanup for GPU skinning state at end of every frame
				MODELSHADER.FlushRendering();
#endif

				m_pyGraphic.End();

				m_pyGraphic.Show();


#ifdef ENABLE_LOGIN_FLOW_PROFILING
				CLoginFlowProfiler::OnFramePresented();
#endif

				DWORD dwRenderEndTime = ELTimer_GetMSec();

				static DWORD s_dwRenderCheckTime = dwRenderEndTime;
				static DWORD s_dwRenderRangeTime = 0;
				static DWORD s_dwRenderRangeFrame = 0;

				m_dwCurRenderTime = dwRenderEndTime - dwRenderStartTime;
				s_dwRenderRangeTime += m_dwCurRenderTime;
				++s_dwRenderRangeFrame;

				if (dwRenderEndTime-s_dwRenderCheckTime>1000)
				{
					m_fAveRenderTime=float(double(s_dwRenderRangeTime)/double(s_dwRenderRangeFrame));

					s_dwRenderCheckTime=ELTimer_GetMSec();
					s_dwRenderRangeTime=0;
					s_dwRenderRangeFrame=0;
				}

				DWORD dwCurFaceCount=m_pyGraphic.GetFaceCount();
				m_pyGraphic.ResetFaceCount();
				s_dwFaceCount += dwCurFaceCount;

#ifdef ENABLE_TEST_BENCHMARK
				if (m_bTestBenchmarkEnabled)
				{
					m_kTestBenchmarkData.dwDrawCalls = STATEMANAGER.GetTestBenchmarkDrawCalls();
					m_kTestBenchmarkData.dwTriangles = STATEMANAGER.GetTestBenchmarkTriangles();
					m_kTestBenchmarkData.dwTextureBinds = STATEMANAGER.GetTestBenchmarkTextureBinds();
					m_kTestBenchmarkData.dwFaceCount = dwCurFaceCount;
					m_kTestBenchmarkData.dwTextureMemory = CGraphicBase::GetAvailableTextureMemory();
				}
#endif

				if (dwCurFaceCount > 5000)
				{
					if (dwRenderEndTime > m_dwBufSleepSkipTime)
					{
						static float s_fBufRenderTime = 0.0f;

						float fCurRenderTime = m_dwCurRenderTime;

						if (fCurRenderTime > s_fBufRenderTime)
						{
							float fRatio = fMAX(0.5f, (fCurRenderTime - s_fBufRenderTime) / 30.0f);
							s_fBufRenderTime = (s_fBufRenderTime * (100.0f - fRatio) + (fCurRenderTime + 5) * fRatio) / 100.0f;
						}
						else
						{
							float fRatio = 0.5f;
							s_fBufRenderTime = (s_fBufRenderTime * (100.0f - fRatio) + fCurRenderTime * fRatio) / 100.0f;
						}

						if (s_fBufRenderTime > 100.0f)
							s_fBufRenderTime = 100.0f;

						DWORD dwBufRenderTime = s_fBufRenderTime;

						if (m_isWindowed)
						{
							if (dwBufRenderTime>58)
								dwBufRenderTime=64;
							else if (dwBufRenderTime>42)
								dwBufRenderTime=48;
							else if (dwBufRenderTime>26)
								dwBufRenderTime=32;
							else if (dwBufRenderTime>10)
								dwBufRenderTime=16;
							else
								dwBufRenderTime=8;
						}

						m_fAveRenderTime=s_fBufRenderTime;
					}

					m_dwFaceAccCount += dwCurFaceCount;
					m_dwFaceAccTime += m_dwCurRenderTime;

					m_fFaceSpd=(m_dwFaceAccCount/m_dwFaceAccTime);

					if (-1 == m_iForceSightRange)
					{
						static float s_fAveRenderTime = 16.0f;
						float fRatio=0.3f;
						s_fAveRenderTime=(s_fAveRenderTime*(100.0f-fRatio)+max(16.0f, m_dwCurRenderTime)*fRatio)/100.0f;

						float fFar=25600.0f;
						float fNear=MIN_FOG;
						double dbAvePow=double(1000.0f/s_fAveRenderTime);
						double dbMaxPow=60.0;
						float fDistance=max(fNear+(fFar-fNear)*(dbAvePow)/dbMaxPow, fNear);
						m_pyBackground.SetViewDistanceSet(0, fDistance);
					}
					else
					{
						m_pyBackground.SetViewDistanceSet(0, float(m_iForceSightRange));
					}
				}
				else
				{
					m_pyBackground.SetViewDistanceSet(0, 25600.0f);
				}

				++s_dwRenderFrameCount;
			}
		}
	}

#ifdef ENABLE_STEPTIMER_FPS
	DX::StepTimer::instance().WaitForNextFrame();
#else
	int rest = s_uiNextFrameTime - ELTimer_GetMSec();

	if (rest > 0 && !bCurrentLateUpdate )
	{
		s_uiLoad -= rest;
		Sleep(rest);
	}
#endif

	++s_dwUpdateFrameCount;

	s_uiLoad += ELTimer_GetMSec() - dwStart;
#ifdef ENABLE_TEST_BENCHMARK
	if (m_bTestBenchmarkEnabled)
	{
		DWORD dwBenchmarkEndTime = ELTimer_GetMSec();
		m_kTestBenchmarkData.dwFrameTime = dwBenchmarkEndTime - dwStart;
		m_kTestBenchmarkData.dwUpdateTime = m_dwCurUpdateTime;
		m_kTestBenchmarkData.dwRenderTime = m_dwCurRenderTime;

		if (m_kTestBenchmarkData.dwFrameTime > m_kTestBenchmarkData.dwWorstFrameTime)
			m_kTestBenchmarkData.dwWorstFrameTime = m_kTestBenchmarkData.dwFrameTime;

		DWORD dwFrameTimeIndex = MIN(1000, m_kTestBenchmarkData.dwFrameTime);
		++m_adwTestBenchmarkFrameTimes[dwFrameTimeIndex];
		++m_dwTestBenchmarkFrameSamples;
		m_kTestBenchmarkData.dwOnePercentLowFPS = __GetTestBenchmarkOnePercentLowFPS();

		if (m_dwRenderFPS > m_kTestBenchmarkData.dwMaxFPS)
			m_kTestBenchmarkData.dwMaxFPS = m_dwRenderFPS;

		__UpdateTestBenchmarkLog(dwBenchmarkEndTime);
	}
#endif
	//m_Profiler.ProfileByScreen();
	return true;
}

void CPythonApplication::UpdateClientRect()
{
	RECT rcApp;
	GetClientRect(&rcApp);
	OnSizeChange(rcApp.right - rcApp.left, rcApp.bottom - rcApp.top);
}

void CPythonApplication::SetMouseHandler(PyObject* poMouseHandler)
{
	m_poMouseHandler = poMouseHandler;
}

int CPythonApplication::CheckDeviceState()
{
#ifndef DIRECTX9EX
	CGraphicDevice::EDeviceState e_deviceState = m_grpDevice.GetDeviceState();

	switch (e_deviceState)
	{
	case CGraphicDevice::DEVICESTATE_NULL:
		return DEVICE_STATE_FALSE;

	case CGraphicDevice::DEVICESTATE_BROKEN:
		return DEVICE_STATE_SKIP;

	case CGraphicDevice::DEVICESTATE_NEEDS_RESET:
#ifdef ENABLE_GPU_SKINNING
		CGrannyModelShader::Instance().OnLostDevice();
#endif
		if (!m_grpDevice.Reset())
			return DEVICE_STATE_SKIP;

#ifdef ENABLE_GPU_SKINNING
		CGrannyModelShader::Instance().OnResetDevice();
#endif

		break;
	}
#endif
	return DEVICE_STATE_OK;
}

#ifdef ENABLE_WINDOW_RESIZE
void CPythonApplication::ChangeDeviceSize(int width, int height)
{
	m_grpDevice.SetNewSize(width, height);
}
#endif

#if defined(__BL_GPU__)
bool CPythonApplication::CreateDevice(int width, int height, int Windowed, int bit /* = 32*/, int frequency /* = 0*/, const std::string& gpu)
#else
bool CPythonApplication::CreateDevice(int width, int height, int Windowed, int bit /* = 32*/, int frequency /* = 0*/)
#endif
{
	int iRet;

	m_grpDevice.InitBackBufferCount(2);
	m_grpDevice.RegisterWarningString(CGraphicDevice::CREATE_BAD_DRIVER, ApplicationStringTable_GetStringz(IDS_WARN_BAD_DRIVER, "WARN_BAD_DRIVER"));
	m_grpDevice.RegisterWarningString(CGraphicDevice::CREATE_NO_TNL, ApplicationStringTable_GetStringz(IDS_WARN_NO_TNL, "WARN_NO_TNL"));

	iRet = m_grpDevice.Create(GetWindowHandle(), width, height, Windowed ? true : false, bit, frequency
#ifdef ENABLE_ANTIALIASING_8X
		, m_pySystem.GetAntialiasing()
#endif
#if defined(__BL_GPU__)
		, gpu
#endif
);

	switch (iRet)
	{
	case CGraphicDevice::CREATE_OK:
		return true;

	case CGraphicDevice::CREATE_REFRESHRATE:
		return true;

	case CGraphicDevice::CREATE_ENUM:
	case CGraphicDevice::CREATE_DETECT:
		SET_EXCEPTION(CREATE_NO_APPROPRIATE_DEVICE);
		TraceError("CreateDevice: Enum & Detect failed");
		return false;

	case CGraphicDevice::CREATE_NO_DIRECTX:
		SET_EXCEPTION(CREATE_NO_DIRECTX);
		TraceError("CreateDevice: DirectX 8.1 or greater required to run game");
		return false;

	case CGraphicDevice::CREATE_DEVICE:
		SET_EXCEPTION(CREATE_DEVICE);
		TraceError("CreateDevice: GraphicDevice create failed");
		return false;

	case CGraphicDevice::CREATE_FORMAT:
		SET_EXCEPTION(CREATE_FORMAT);
		TraceError("CreateDevice: Change the screen format");
		return false;

	case CGraphicDevice::CREATE_GET_DEVICE_CAPS:
		PyErr_SetString(PyExc_RuntimeError, "GetDevCaps failed");
		TraceError("CreateDevice: GetDevCaps failed");
		return false;

	case CGraphicDevice::CREATE_GET_DEVICE_CAPS2:
		PyErr_SetString(PyExc_RuntimeError, "GetDevCaps2 failed");
		TraceError("CreateDevice: GetDevCaps2 failed");
		return false;

	default:
		if (iRet & CGraphicDevice::CREATE_OK)
		{
			if (iRet & CGraphicDevice::CREATE_NO_TNL)
			{
				CGrannyLODController::SetMinLODMode(true);
				//LogBox(ApplicationStringTable_GetStringz(IDS_WARN_NO_TNL), NULL, GetWindowHandle());
			}
			return true;
		}

		SET_EXCEPTION(UNKNOWN_ERROR);
		TraceError("CreateDevice: Unknown Error!");
		return false;
	}
}

#ifdef FIX_FREEZE_GAME
void CPythonApplication::BeginFutureLoop()
{
	m_future_acknowledged_stop_request = false;
	m_future_should_continue_processing = true;

	auto lmbd = [&]() {
		while (m_future_should_continue_processing)
		{
			if (!Process())
				break;

			m_dwLastIdleTime = ELTimer_GetMSec();
		}

		m_future_acknowledged_stop_request = true;
	};

	m_future = std::async(std::launch::async, lmbd);
}

void CPythonApplication::EndFutureLoop()
{
	m_future_should_continue_processing = false;
	m_future.wait();
}

void CPythonApplication::Loop()
{
	while (1)
	{
		if (IsMessage())
		{
			if (!MessageProcess())
			{
				m_future_should_continue_processing = false;
				break;
			}
		}
		else if (m_future_acknowledged_stop_request)
		{
			if (!Process())
				break;

			m_dwLastIdleTime = ELTimer_GetMSec();
		}
	}
}
#else
void CPythonApplication::Loop()
{
	while (1)
	{
		if (IsMessage())
		{
			if (!MessageProcess())
				break;
		}
		else
		{
			if (!Process())
				break;

			m_dwLastIdleTime=ELTimer_GetMSec();
		}
	}
}
#endif



#define ENABLE_LOAD_ITEM_LIST_FROM_ROOT
#define ENABLE_LOAD_ITEM_SCALE_FROM_ROOT
#define ENABLE_LOAD_SKILL_TABLE_FROM_ROOT
bool LoadLocaleData(const char* localePath)
{
	CPythonNonPlayer&	rkNPCMgr	= CPythonNonPlayer::Instance();
	CItemManager&		rkItemMgr	= CItemManager::Instance();
	CPythonSkill&		rkSkillMgr	= CPythonSkill::Instance();
	CPythonNetworkStream& rkNetStream = CPythonNetworkStream::Instance();

	char szItemList[256];
	char szItemProto[256];
	char szItemDesc[256];
	char szMobProto[256];
	char szSkillDescFileName[256];
	char szSkillTableFileName[256];
	char szInsultList[256];
#ifdef __BL_TELEPORT__
	char szTeleportList[256];
#endif
#ifdef ENABLE_PERFORMANCE_IMPROVEMENTS_NEW
	char szGuildBuilding[256];
#endif

#ifdef ENABLE_LOAD_ITEM_LIST_FROM_ROOT
	snprintf(szItemList,	sizeof(szItemList) ,	"item_list.txt");
#else
	snprintf(szItemList,	sizeof(szItemList) ,	"%s/item_list.txt",	localePath);
#endif
	snprintf(szItemProto,	sizeof(szItemProto),	"%s/item_proto",	localePath);
	snprintf(szItemDesc,	sizeof(szItemDesc),	"%s/itemdesc.txt",	localePath);
	snprintf(szMobProto,	sizeof(szMobProto),	"%s/mob_proto",		localePath);
	snprintf(szSkillDescFileName, sizeof(szSkillDescFileName),	"%s/SkillDesc.txt", localePath);
	#ifdef ENABLE_LOAD_SKILL_TABLE_FROM_ROOT
	snprintf(szSkillTableFileName, sizeof(szSkillTableFileName),	"SkillTable.txt");
	#else
	snprintf(szSkillTableFileName, sizeof(szSkillTableFileName),	"%s/SkillTable.txt", localePath);
	#endif
	snprintf(szInsultList,	sizeof(szInsultList),	"%s/insult.txt", localePath);
#ifdef __BL_TELEPORT__
	snprintf(szTeleportList, sizeof(szTeleportList), "%s/teleport_list.txt", localePath);
#endif
#ifdef ENABLE_PERFORMANCE_IMPROVEMENTS_NEW
	snprintf(szGuildBuilding, sizeof(szGuildBuilding), "%s/guildbuildinglist.txt", localePath);
#endif

	rkNPCMgr.Destroy();
	rkItemMgr.Destroy();
	rkSkillMgr.Destroy();

	if (!rkItemMgr.LoadItemList(szItemList))
	{
		TraceError("LoadLocaleData - LoadItemList(%s) Error", szItemList);
	}

	if (!rkItemMgr.LoadItemTable(szItemProto))
	{
		TraceError("LoadLocaleData - LoadItemProto(%s) Error", szItemProto);
		return false;
	}

	if (!rkItemMgr.LoadItemDesc(szItemDesc))
	{
		Tracenf("LoadLocaleData - LoadItemDesc(%s) Error", szItemDesc);
	}

	if (!rkNPCMgr.LoadNonPlayerData(szMobProto))
	{
		TraceError("LoadLocaleData - LoadMobProto(%s) Error", szMobProto);
		return false;
	}

	if (!rkSkillMgr.RegisterSkillDesc(szSkillDescFileName))
	{
		TraceError("LoadLocaleData - RegisterSkillDesc(%s) Error", szSkillDescFileName); //@warme670
		return false;
	}

	if (!rkSkillMgr.RegisterSkillTable(szSkillTableFileName))
	{
		TraceError("LoadLocaleData - RegisterSkillTable(%s) Error", szSkillTableFileName); //@warme670
		return false;
	}

	if (!rkNetStream.LoadInsultList(szInsultList))
	{
		Tracenf("CPythonApplication - CPythonNetworkStream::LoadInsultList(%s)", szInsultList);
	}

#ifdef __BL_TELEPORT__
	if (!rkNetStream.LoadTeleportList(szTeleportList))
	{
		Tracenf("CPythonApplication - CPythonNetworkStream::LoadTeleportList(%s)", szTeleportList);
	}
#endif

#ifdef ENABLE_PERFORMANCE_IMPROVEMENTS_NEW
	if (!CPythonPlayerSettingsModule::Instance().RegisterGuildBuildingList(szGuildBuilding))
	{
		TraceError("LoadLocaleData - RegisterGuildBuildingList(%s) Error", szGuildBuilding);
		return false;
	}
#endif

#ifdef ENABLE_ACCE_COSTUME_SYSTEM
	char szItemScale[256]{};
	#ifdef ENABLE_LOAD_ITEM_SCALE_FROM_ROOT
	snprintf(szItemScale, sizeof(szItemScale), "item_scale.txt");
	#else
	snprintf(szItemScale, sizeof(szItemScale), "%s/item_scale.txt", localePath);
	#endif

	if (!rkItemMgr.LoadItemScale(szItemScale))
	{
		Tracenf("LoadLocaleData: error while loading %s.", szItemScale);
		return false;
	}
#endif

	return true;
}

unsigned __GetWindowMode(bool windowed, bool borderless)
{
	#ifdef ENABLE_BORDERLESS_WINDOW
	if (windowed && borderless)
		return WS_POPUP;
	#endif

	if (windowed)
#ifdef ENABLE_WINDOW_RESIZE
		return WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_THICKFRAME;
#else
		return WS_OVERLAPPED | WS_CAPTION |   WS_SYSMENU | WS_MINIMIZEBOX;
#endif

	return WS_POPUP;
}

bool CPythonApplication::Create(PyObject * poSelf, const char * c_szName, int width, int height, int Windowed)
{
	Windowed = CPythonSystem::Instance().IsWindowed() ? 1 : 0;

	bool bAnotherWindow = false;

	if (FindWindow(NULL, c_szName))
		bAnotherWindow = true;

	m_dwWidth = width;
	m_dwHeight = height;

	// Window
	UINT WindowMode = __GetWindowMode(Windowed ? true : false, m_pySystem.GetBorderlessWindow());

	if (!CMSWindow::Create(c_szName, 4, 0, WindowMode, ::LoadIcon( GetInstance(), MAKEINTRESOURCE( IDI_METIN2 ) ), IDC_CURSOR_NORMAL))
	{
		TraceError("CMSWindow::Create failed");
		SET_EXCEPTION(CREATE_WINDOW);
		return false;
	}

	if (m_pySystem.IsUseDefaultIME())
		CPythonIME::Instance().UseDefaultIME();

	#ifdef ENABLE_DISCORD_RPC
	m_pyNetworkStream.Discord_Start();
	#endif

	if (!m_pySystem.IsWindowed())
	{
		m_isWindowed = false;
		m_isWindowFullScreenEnable = TRUE;
		__SetFullScreenWindow(GetWindowHandle(), width, height, m_pySystem.GetBPP());

		Windowed = true;
	}
	else
	{
		AdjustSize(m_pySystem.GetWidth(), m_pySystem.GetHeight());

		if (Windowed)
		{
			m_isWindowed = true;
			if (m_pySystem.GetBorderlessWindow())
			{
				SetPosition((GetScreenWidth() - m_pySystem.GetWidth()) / 2, (GetScreenHeight() - m_pySystem.GetHeight()) / 2);
			}
			else
			{
			// @fixme031 BEGIN
			RECT rc{};
			GetClientRect(&rc);
			const auto windowWidth = rc.right - rc.left;
			const auto windowHeight = (rc.bottom - rc.top);
			RECT rc2{};
			GetWindowRect(&rc2);
			const auto windowWidth2 = rc2.right - rc2.left;
			const auto windowHeight2 = (rc2.bottom - rc2.top);
			const auto windowWidthDiff = windowWidth2 - windowWidth;
			const auto windowHeightDiff = windowHeight2 - windowHeight;
			const auto dropshadowSize = (windowWidthDiff / 2 != 0) ? (windowWidthDiff / 2 - 1) : 0;
			constexpr auto taskbarSize = 73;
			constexpr auto titlebarSize = 10;
			if (bAnotherWindow)
				CMSApplication::SetPosition(GetScreenWidth() - windowWidth - dropshadowSize, GetScreenHeight() - windowHeight - taskbarSize);
			else
				SetPosition(-dropshadowSize, (m_pySystem.GetHeight() >= 1000) ? -titlebarSize : 0);
			// @fixme031 END
			}
		}
		else
		{
			m_isWindowed = false;
			SetPosition(0, 0);
		}
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////////
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////////

	// Cursor
	if (!CreateCursors())
	{
		TraceError("CMSWindow::Cursors Create Error");
		SET_EXCEPTION("CREATE_CURSOR");
		return false;
	}

	if (!m_pySystem.IsNoSoundCard())
	{
		// Sound
		if (!m_SoundManager.Create())
		{
			// LogBox(ApplicationStringTable_GetStringz(IDS_WARN_NO_SOUND_DEVICE));
		}
	}

	extern bool GRAPHICS_CAPS_SOFTWARE_TILING;

	if (!m_pySystem.IsAutoTiling())
		GRAPHICS_CAPS_SOFTWARE_TILING = m_pySystem.IsSoftwareTiling();

	// Device
#if defined(__BL_GPU__)
	if (!CreateDevice(m_pySystem.GetWidth(), m_pySystem.GetHeight(), Windowed, m_pySystem.GetBPP(), m_pySystem.GetFrequency(), m_pySystem.GetGPU()))
#else
	if (!CreateDevice(m_pySystem.GetWidth(), m_pySystem.GetHeight(), Windowed, m_pySystem.GetBPP(), m_pySystem.GetFrequency()))
#endif
		return false;

	GrannyCreateSharedDeformBuffer();

#ifdef ENABLE_GPU_SKINNING
	if (!CGrannyModelShader::Instance().Initialize())
	{
		TraceError("Failed to initialize GPU Skinning shader - falling back to CPU skinning");
	}

#endif

	if (m_pySystem.IsAutoTiling())
	{
		if (m_grpDevice.IsFastTNL())
			m_pyBackground.ReserveSoftwareTilingEnable(false);
		else
			m_pyBackground.ReserveSoftwareTilingEnable(true);
	}
	else
		m_pyBackground.ReserveSoftwareTilingEnable(m_pySystem.IsSoftwareTiling());

	SetVisibleMode(true);

	if (m_isWindowFullScreenEnable)
		SetWindowPos(GetWindowHandle(), HWND_TOP, 0, 0, width, height, SWP_SHOWWINDOW);

	if (!InitializeKeyboard(GetWindowHandle()))
		return false;

	m_pySystem.GetDisplaySettings();

	// Mouse
	if (m_pySystem.IsSoftwareCursor())
		SetCursorMode(CURSOR_MODE_SOFTWARE);
	else
		SetCursorMode(CURSOR_MODE_HARDWARE);

	// Network
	if (!m_netDevice.Create())
	{
		//PyErr_SetString(PyExc_RuntimeError, "NetDevice::Create failed");
		TraceError("NetDevice::Create failed");
		SET_EXCEPTION("CREATE_NETWORK");
		return false;
	}

	if (!m_grpDevice.IsFastTNL())
		CGrannyLODController::SetMinLODMode(true);

	m_pyItem.Create();

	// Other Modules
	DefaultFont_Startup();

	CPythonIME::Instance().Create(GetWindowHandle());
	CPythonIME::Instance().SetText("", 0);
	CPythonTextTail::Instance().Initialize();

	// Light Manager
	m_LightManager.Initialize();

	CGraphicImageInstance::CreateSystem(32);

	STICKYKEYS sStickKeys;
	memset(&sStickKeys, 0, sizeof(sStickKeys));
	sStickKeys.cbSize = sizeof(sStickKeys);
	SystemParametersInfo( SPI_GETSTICKYKEYS, sizeof(sStickKeys), &sStickKeys, 0 );
	m_dwStickyKeysFlag = sStickKeys.dwFlags;

	sStickKeys.dwFlags &= ~(SKF_AVAILABLE|SKF_HOTKEYACTIVE);
	SystemParametersInfo( SPI_SETSTICKYKEYS, sizeof(sStickKeys), &sStickKeys, 0 );

	// SphereMap
	CGrannyMaterial::CreateSphereMap(0, "d:/ymir work/special/spheremap.jpg");
	CGrannyMaterial::CreateSphereMap(1, "d:/ymir work/special/spheremap01.jpg");
	return true;
}

#ifdef ENABLE_BORDERLESS_WINDOW
void CPythonApplication::SetBorderlessWindow(bool bEnable)
{
	HWND hWnd = GetWindowHandle();
	if (!hWnd)
		return;

	if (!m_isWindowed || m_isWindowFullScreenEnable)
	{
		ChangeDisplaySettings(NULL, 0);
		m_isWindowed = true;
		m_isWindowFullScreenEnable = FALSE;
	}

	DWORD style = __GetWindowMode(true, bEnable);
	SetWindowLong(hWnd, GWL_STYLE, style);

	const int width = m_pySystem.GetWidth();
	const int height = m_pySystem.GetHeight();
	const int x = (GetScreenWidth() - width) / 2;
	const int y = (GetScreenHeight() - height) / 2;

	SetWindowPos(hWnd, HWND_TOP, x, y, width, height, SWP_FRAMECHANGED | SWP_SHOWWINDOW);
	UpdateClientRect();
}
#endif

void CPythonApplication::SetGlobalCenterPosition(LONG x, LONG y)
{
	CPythonBackground& rkBG=CPythonBackground::Instance();
	rkBG.GlobalPositionToLocalPosition(x, y);

	float z = CPythonBackground::Instance().GetHeight(x, y);

	CPythonApplication::Instance().SetCenterPosition(x, y, z);
}

void CPythonApplication::SetCenterPosition(float fx, float fy, float fz)
{
	m_v3CenterPosition.x = +fx;
	m_v3CenterPosition.y = -fy;
	m_v3CenterPosition.z = +fz;
}

void CPythonApplication::GetCenterPosition(TPixelPosition * pPixelPosition)
{
	pPixelPosition->x = +m_v3CenterPosition.x;
	pPixelPosition->y = -m_v3CenterPosition.y;
	pPixelPosition->z = +m_v3CenterPosition.z;
}

void CPythonApplication::SetServerTime(time_t tTime)
{
	m_dwStartLocalTime	= ELTimer_GetMSec();
	m_tServerTime		= tTime;
	m_tLocalStartTime	= time(0);
}

time_t CPythonApplication::GetServerTime()
{
	return (ELTimer_GetMSec() - m_dwStartLocalTime) + m_tServerTime;
}

time_t CPythonApplication::GetServerTimeStamp()
{
	return (time(0) - m_tLocalStartTime) + m_tServerTime;
}

float CPythonApplication::GetGlobalTime()
{
	return m_fGlobalTime;
}

float CPythonApplication::GetGlobalElapsedTime()
{
	return m_fGlobalElapsedTime;
}

void CPythonApplication::SetFPS(int iFPS)
{
#ifdef ENABLE_STEPTIMER_FPS
	if (iFPS <= 0 || iFPS > STEPTIMER_FPS_LIMIT)
		iFPS = STEPTIMER_FPS_LIMIT;
#endif
	m_iFPS = iFPS;
#ifdef ENABLE_STEPTIMER_FPS
	DX::StepTimer::instance().SetTargetFPS(static_cast<uint32_t>(m_iFPS));
#endif
}

int CPythonApplication::GetWidth()
{
	return m_dwWidth;
}

int CPythonApplication::GetHeight()
{
	return m_dwHeight;
}

void CPythonApplication::SetConnectData(const char * c_szIP, int iPort)
{
	m_strIP = c_szIP;
	m_iPort = iPort;
}

void CPythonApplication::GetConnectData(std::string & rstIP, int & riPort)
{
	rstIP	= m_strIP;
	riPort	= m_iPort;
}

void CPythonApplication::EnableSpecialCameraMode()
{
	m_isSpecialCameraMode = TRUE;
}

void CPythonApplication::SetCameraSpeed(int iPercentage)
{
	m_fCameraRotateSpeed = c_fDefaultCameraRotateSpeed * float(iPercentage) / 100.0f;
	m_fCameraPitchSpeed = c_fDefaultCameraPitchSpeed * float(iPercentage) / 100.0f;
	m_fCameraZoomSpeed = c_fDefaultCameraZoomSpeed * float(iPercentage) / 100.0f;
}

void CPythonApplication::SetForceSightRange(int iRange)
{
	m_iForceSightRange = iRange;
}

void CPythonApplication::Clear()
{
	m_pySystem.Clear();
}

void CPythonApplication::Destroy()
{
#ifdef ENABLE_TEST_BENCHMARK
	SetTestBenchmarkEnabled(false);
#endif
	WebBrowser_Destroy();

	// SphereMap
	CGrannyMaterial::DestroySphereMap();

	m_kWndMgr.Destroy();

	CPythonSystem::Instance().SaveConfig();

	m_pySystem.SaveInterfaceStatus();

	m_pyEventManager.Destroy();
	m_FlyingManager.Destroy();

	m_pyMiniMap.Destroy();


	m_pyChat.Destroy();
	m_kChrMgr.Destroy();
	m_pyTextTail.Destroy();
	m_RaceManager.Destroy();

	m_pyItem.Destroy();
	m_kItemMgr.Destroy();

	m_pyBackground.Destroy();

	m_kEftMgr.Destroy();
	m_LightManager.Destroy();

	// DEFAULT_FONT
	DefaultFont_Cleanup();
	// END_OF_DEFAULT_FONT

#ifdef ENABLE_GPU_SKINNING
	CGrannyModelShader::Instance().Destroy();
#endif

	GrannyDestroySharedDeformBuffer();

	m_pyGraphic.Destroy();
	//m_pyNetworkDatagram.Destroy();

	#ifdef ENABLE_DISCORD_RPC
	m_pyNetworkStream.Discord_Close();
	#endif

	m_pyRes.Destroy();

	// Collision instances are owned by graphic things and must outlive m_pyRes.Destroy().
	DestroyCollisionInstanceSystem();

	m_kGuildMarkDownloader.Disconnect();

	m_SoundManager.Destroy();
	m_grpDevice.Destroy();

	//CSpeedTreeForestDirectX8::Instance().Clear();

	CAttributeInstance::DestroySystem();
	CTextFileLoader::DestroySystem();
	DestroyCursors();

	CMSApplication::Destroy();

	STICKYKEYS sStickKeys;
	memset(&sStickKeys, 0, sizeof(sStickKeys));
	sStickKeys.cbSize = sizeof(sStickKeys);
	sStickKeys.dwFlags = m_dwStickyKeysFlag;
	SystemParametersInfo( SPI_SETSTICKYKEYS, sizeof(sStickKeys), &sStickKeys, 0 );
}
//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec
