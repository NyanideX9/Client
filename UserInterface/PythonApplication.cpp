#include "StdAfx.h"
#include "../eterBase/Error.h"
#include "../eterlib/Camera.h"
#include "../eterlib/AttributeInstance.h"
#include "../gamelib/AreaTerrain.h"
#include "../EterGrnLib/Material.h"
#include "../CWebBrowser/CWebBrowser.h"
#include "resource.h"
#include "PythonApplication.h"
#include "../SpeedTreeLib/SpeedTreeForestDirectX8.h"
#include "PythonCharacterManager.h"
#include "../EterLib/ResourceManager.h"
#include "../EterGrnLib/Thing.h"
#include "../EffectLib/EffectManager.h"
#include "ProcessScanner.h"
#include "CheckLatestFiles.h"
#ifdef TELEMETRIA_TELEPORT
#include "../EterBase/TeleportTiming.h"
#endif
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
#include "../EterBase/MapLoadingProfiler.h"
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

#ifdef ENABLE_RESOURCE_PERFORMANCE_PROFILING
#include <psapi.h>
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

#if defined(ENABLE_TEST_BENCHMARK) && defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING)
namespace
{
	unsigned __int64 GetTestBenchmarkCounter()
	{
		static LARGE_INTEGER s_liFrequency = { 0 };
		LARGE_INTEGER liCounter;

		if (!s_liFrequency.QuadPart)
			QueryPerformanceFrequency(&s_liFrequency);

		if (s_liFrequency.QuadPart && QueryPerformanceCounter(&liCounter))
			return static_cast<unsigned __int64>(liCounter.QuadPart);

		return static_cast<unsigned __int64>(ELTimer_GetMSec()) * 1000;
	}

	unsigned __int64 GetTestBenchmarkTimeMicroseconds(unsigned __int64 ullStart, unsigned __int64 ullEnd)
	{
		static LARGE_INTEGER s_liFrequency = { 0 };

		if (!s_liFrequency.QuadPart)
			QueryPerformanceFrequency(&s_liFrequency);

		if (!s_liFrequency.QuadPart || ullEnd < ullStart)
			return ullEnd >= ullStart ? ullEnd - ullStart : 0;

		return static_cast<unsigned __int64>((static_cast<double>(ullEnd - ullStart) * 1000000.0) / static_cast<double>(s_liFrequency.QuadPart));
	}

	typedef BOOL (WINAPI* TGetProcessMemoryInfo)(HANDLE, PPROCESS_MEMORY_COUNTERS, DWORD);

	TGetProcessMemoryInfo GetProcessMemoryInfoFunction()
	{
		static TGetProcessMemoryInfo s_pGetProcessMemoryInfo = NULL;
		static bool s_bResolved = false;

		if (s_bResolved)
			return s_pGetProcessMemoryInfo;

		s_bResolved = true;
		HMODULE hKernel32 = GetModuleHandleA("kernel32.dll");
		if (hKernel32)
			s_pGetProcessMemoryInfo = reinterpret_cast<TGetProcessMemoryInfo>(GetProcAddress(hKernel32, "K32GetProcessMemoryInfo"));

		if (!s_pGetProcessMemoryInfo)
		{
			HMODULE hPsapi = LoadLibraryA("psapi.dll");
			if (hPsapi)
				s_pGetProcessMemoryInfo = reinterpret_cast<TGetProcessMemoryInfo>(GetProcAddress(hPsapi, "GetProcessMemoryInfo"));
		}

		return s_pGetProcessMemoryInfo;
	}
}
#endif



#if defined(ENABLE_ADAPTIVE_PROGRESSIVE_LOADING) && defined(ENABLE_STEPTIMER_FPS)
static unsigned __int64 GetAdaptivePreCacheMicroseconds(const LARGE_INTEGER& rkStart, const LARGE_INTEGER& rkEnd, const LARGE_INTEGER& rkFrequency)
{
	if (rkFrequency.QuadPart <= 0 || rkEnd.QuadPart < rkStart.QuadPart)
		return 0;
	return (static_cast<unsigned __int64>(rkEnd.QuadPart - rkStart.QuadPart) * 1000000ULL) / static_cast<unsigned __int64>(rkFrequency.QuadPart);
}
#endif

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
	, m_dwTestBenchmarkGameRenderDrawCalls(0)
#ifdef ENABLE_RESOURCE_PERFORMANCE_PROFILING
, m_dwTestBenchmarkLastMemoryTime(0)
, m_dwTestBenchmarkLastAddressSpaceScanTime(0)
#endif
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

	if (!bEnabled && m_bTestBenchmarkEnabled)
		__UpdateTestBenchmarkLog(ELTimer_GetMSec(), true);

	m_bTestBenchmarkEnabled = bEnabled;
	STATEMANAGER.SetTestBenchmarkEnabled(bEnabled);

#ifdef ENABLE_RESOURCE_PERFORMANCE_PROFILING
	if (CResourceManager::InstancePtr())
	{
		CResourceManager::Instance().SetPerformanceProfilingEnabled(bEnabled);
		if (bEnabled)
			CResourceManager::Instance().ResetPerformanceStats();
	}
	CGraphicThing::SetPerformanceProfilingEnabled(bEnabled);
	if (bEnabled)
		CGraphicThing::ResetPerformanceStats();
#endif
	m_pyNetworkStream.SetCipherPerformanceProfilingEnabled(bEnabled);
	if (bEnabled)
		m_pyNetworkStream.ResetCipherPerformanceStats();

	if (m_bTestBenchmarkEnabled)
	{
		m_dwTestBenchmarkStartTime = ELTimer_GetMSec();
		m_dwTestBenchmarkLastLogTime = m_dwTestBenchmarkStartTime;
		m_dwTestBenchmarkGameRenderDrawCalls = 0;
#ifdef ENABLE_RESOURCE_PERFORMANCE_PROFILING
		m_dwTestBenchmarkLastMemoryTime = m_dwTestBenchmarkStartTime;
		m_dwTestBenchmarkLastAddressSpaceScanTime = m_dwTestBenchmarkStartTime;
#endif
		ZeroMemory(&m_kTestBenchmarkData, sizeof(m_kTestBenchmarkData));
#ifdef ENABLE_RESOURCE_PERFORMANCE_PROFILING
		ZeroMemory(m_aullTestBenchmarkFrameTimes, sizeof(m_aullTestBenchmarkFrameTimes));
		m_ullTestBenchmarkFrameSamples = 0;
		m_ullTestBenchmarkPreviousFrameEndCounter = 0;
		m_ullTestBenchmarkFrameTimeMicroseconds = 0;
#else
		ZeroMemory(m_adwTestBenchmarkFrameTimes, sizeof(m_adwTestBenchmarkFrameTimes));
		m_dwTestBenchmarkFrameSamples = 0;
#endif
		__InitializeTestBenchmarkSystemInfo();

		m_pkTestBenchmarkFile = fopen("benchmark_metin2.txt", "at");
		if (!m_pkTestBenchmarkFile)
		{
			TraceError("TEST_BENCHMARK: cannot open benchmark_metin2.txt");
			return;
		}

		SYSTEMTIME kSessionTime;
		GetLocalTime(&kSessionTime);
		fprintf(m_pkTestBenchmarkFile, "# Metin2 test benchmark; Direct3D 9Ex; sample interval 500 ms\n");
		fprintf(m_pkTestBenchmarkFile, "# session_start=%04u-%02u-%02u %02u:%02u:%02u.%03u\n",
			kSessionTime.wYear, kSessionTime.wMonth, kSessionTime.wDay,
			kSessionTime.wHour, kSessionTime.wMinute, kSessionTime.wSecond, kSessionTime.wMilliseconds);
		fprintf(m_pkTestBenchmarkFile, "# gpu=%s;cpu=%s;ram_mb=%u\n", m_kTestBenchmarkData.szGPUName, m_kTestBenchmarkData.szCPUName, m_kTestBenchmarkData.dwSystemMemory);
		fprintf(m_pkTestBenchmarkFile, "elapsed_ms;update_fps;render_fps;one_percent_low_fps;max_fps;frame_ms;worst_frame_ms;update_ms;render_ms;game_update_ms;game_render_ms;draw_calls;draw_calls_total;triangles;texture_binds;texture_binds_total;vertex_buffers;vertex_buffers_total;index_buffers;index_buffers_total;faces;vram_available_bytes;shadow_draw_calls;world_draw_calls;character_draw_calls;effect_draw_calls;ui_draw_calls;other_draw_calls\n");
#ifdef ENABLE_RESOURCE_PERFORMANCE_PROFILING
		fprintf(m_pkTestBenchmarkFile, "frame_ext;elapsed_ms;average_fps;average_frame_us;p50_frame_us;p95_frame_us;p99_frame_us;worst_frame_us;p99_9_frame_us;fps_from_p99;fps_from_p99_9;one_percent_low_avg_fps;zero_point_one_percent_low_avg_fps;one_percent_low_fps;zero_point_one_percent_low_fps;frames_over_8ms;frames_over_16ms;frames_over_33ms;frames_over_50ms;frames_over_100ms;wait_us;cpu_frame_us;update_us;render_us;resource_us;report_write_us;memory_sample_us;frame_samples;character_alive_count;character_frustum_culled_count;character_sort_input_count;character_rendered_count;character_sort_us;character_frustum_test_us;character_render_list_total_us\n");
		fprintf(m_pkTestBenchmarkFile, "memory;elapsed_ms;working_set_bytes;peak_working_set_bytes;private_bytes;peak_private_bytes_sampled;virtual_address_space_bytes;peak_virtual_address_space_bytes_sampled;largest_free_address_block_bytes;memory_sample_us;address_space_scan_us\n");
#endif
		fprintf(m_pkTestBenchmarkFile, "cipher;elapsed_ms;encrypt_bytes;decrypt_bytes;encrypt_us;decrypt_us\n");
		fflush(m_pkTestBenchmarkFile);
	}
	else if (m_pkTestBenchmarkFile)
	{
		fclose(m_pkTestBenchmarkFile);
		m_pkTestBenchmarkFile = NULL;
	}
}

void CPythonApplication::__UpdateTestBenchmarkLog(DWORD dwCurrentTime, bool bForce)
{
	if (!m_pkTestBenchmarkFile || (!bForce && dwCurrentTime - m_dwTestBenchmarkLastLogTime < 500))
		return;

	m_dwTestBenchmarkLastLogTime = dwCurrentTime;
#ifdef ENABLE_RESOURCE_PERFORMANCE_PROFILING
	const unsigned __int64 ullReportWriteStart = GetTestBenchmarkCounter();
#endif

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

	fprintf(m_pkTestBenchmarkFile, "%u;%u;%u;%u;%u;%u;%u;%u;%u;%u;%u;%u;%I64u;%u;%u;%I64u;%u;%I64u;%u;%I64u;%u;%u;%u;%u;%u;%u;%u;%u\n",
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
		m_kTestBenchmarkData.dwTextureMemory,
		m_kTestBenchmarkData.dwShadowDrawCalls,
		m_kTestBenchmarkData.dwWorldDrawCalls,
		m_kTestBenchmarkData.dwCharacterDrawCalls,
		m_kTestBenchmarkData.dwEffectDrawCalls,
		m_kTestBenchmarkData.dwUIDrawCalls,
		m_kTestBenchmarkData.dwOtherDrawCalls);

#ifdef ENABLE_RESOURCE_PERFORMANCE_PROFILING
	__UpdateTestBenchmarkMemory(dwCurrentTime);

	fprintf(m_pkTestBenchmarkFile, "frame_ext;%u;%u;%u;%u;%u;%u;%u;%u;%u;%u;%u;%u;%u;%u;%I64u;%I64u;%I64u;%I64u;%I64u;%u;%u;%u;%u;%u;%u;%u;%I64u;%u;%u;%u;%u;%u;%u;%u\n",
		dwCurrentTime - m_dwTestBenchmarkStartTime,
		m_kTestBenchmarkData.dwAverageFPS,
		m_kTestBenchmarkData.dwAverageFrameTimeMicroseconds,
		m_kTestBenchmarkData.dwP50FrameTimeMicroseconds,
		m_kTestBenchmarkData.dwP95FrameTimeMicroseconds,
		m_kTestBenchmarkData.dwP99FrameTimeMicroseconds,
		m_kTestBenchmarkData.dwWorstFrameTimeMicroseconds,
		m_kTestBenchmarkData.dwP99PointNineFrameTimeMicroseconds,
		m_kTestBenchmarkData.dwFPSFromP99,
		m_kTestBenchmarkData.dwFPSFromP99PointNine,
		m_kTestBenchmarkData.dwOnePercentLowAverageFPS,
		m_kTestBenchmarkData.dwZeroPointOnePercentLowAverageFPS,
		m_kTestBenchmarkData.dwOnePercentLowFPS,
		m_kTestBenchmarkData.dwZeroPointOnePercentLowFPS,
		m_kTestBenchmarkData.ullFramesOver8Milliseconds,
		m_kTestBenchmarkData.ullFramesOver16Milliseconds,
		m_kTestBenchmarkData.ullFramesOver33Milliseconds,
		m_kTestBenchmarkData.ullFramesOver50Milliseconds,
		m_kTestBenchmarkData.ullFramesOver100Milliseconds,
		m_kTestBenchmarkData.dwWaitTimeMicroseconds,
		m_kTestBenchmarkData.dwCPUFrameTimeMicroseconds,
		m_kTestBenchmarkData.dwUpdateTimeMicroseconds,
		m_kTestBenchmarkData.dwRenderTimeMicroseconds,
		m_kTestBenchmarkData.dwResourceTimeMicroseconds,
		m_kTestBenchmarkData.dwReportWriteTimeMicroseconds,
		m_kTestBenchmarkData.dwMemorySampleTimeMicroseconds,
		m_kTestBenchmarkData.ullFrameSamples,
		m_kTestBenchmarkData.dwCharacterAliveCount,
		m_kTestBenchmarkData.dwCharacterFrustumCulledCount,
		m_kTestBenchmarkData.dwCharacterSortInputCount,
		m_kTestBenchmarkData.dwCharacterRenderedCount,
		m_kTestBenchmarkData.dwCharacterSortTimeMicroseconds,
		m_kTestBenchmarkData.dwCharacterFrustumTestTimeMicroseconds,
		m_kTestBenchmarkData.dwCharacterRenderListTotalTimeMicroseconds);

	fprintf(m_pkTestBenchmarkFile, "memory;%u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%u;%u\n",
		dwCurrentTime - m_dwTestBenchmarkStartTime,
		m_kTestBenchmarkData.ullWorkingSetBytes,
		m_kTestBenchmarkData.ullPeakWorkingSetBytes,
		m_kTestBenchmarkData.ullPrivateBytes,
		m_kTestBenchmarkData.ullPeakPrivateBytes,
		m_kTestBenchmarkData.ullVirtualAddressSpaceBytes,
		m_kTestBenchmarkData.ullPeakVirtualAddressSpaceBytes,
		m_kTestBenchmarkData.ullLargestFreeAddressBlockBytes,
		m_kTestBenchmarkData.dwMemorySampleTimeMicroseconds,
		m_kTestBenchmarkData.dwAddressSpaceScanTimeMicroseconds);

	TResourcePerformanceStats kResourceStats;
	CResourceManager::Instance().GetPerformanceStats(&kResourceStats);
	const CGraphicThing::TPerformanceStats& c_rkThingStats = CGraphicThing::GetPerformanceStats();
fprintf(m_pkTestBenchmarkFile, "resource;%u;%u;%u;%u;%u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%s;%u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%I64u;%s;%s;%s;%s\n",
		dwCurrentTime - m_dwTestBenchmarkStartTime,
		kResourceStats.dwResourceRegistryEntries,
		kResourceStats.dwResourceCacheEntries,
		kResourceStats.dwGrannyCacheEntries,
		kResourceStats.dwResourceDeletingEntries,
		kResourceStats.ullResourceRegistryHits,
		kResourceStats.ullResourceRegistryMisses,
		kResourceStats.ullResourcePayloadHits,
		kResourceStats.ullResourcePayloadMisses,
		kResourceStats.ullResourceLoadOperations,
		kResourceStats.ullResourceLoadFailures,
		kResourceStats.ullResourceClearOperations,
		kResourceStats.ullResourceUpdateCalls,
		kResourceStats.ullResourceDeletingEntriesChecked,
		kResourceStats.ullResourceDeletingExpiredEntries,
		kResourceStats.ullResourceDeletingClearedResources,
		kResourceStats.ullResourceDeletingScanTimeMicroseconds,
		kResourceStats.ullResourceUpdateTimeMicroseconds,
		kResourceStats.ullResourceUpdateWorstMicroseconds,
		kResourceStats.ullPackReadTimeMicroseconds,
		kResourceStats.ullPackReadWorstMicroseconds,
		kResourceStats.ullGrannyPackReadTimeMicroseconds,
		kResourceStats.ullGrannyPackReadWorstMicroseconds,
		kResourceStats.ullGrannyCacheHits,
		kResourceStats.ullGrannyCacheMisses,
		kResourceStats.ullGrannyInputBytes,
		kResourceStats.ullGrannyLoadOperations,
		kResourceStats.ullGrannyLoadFailures,
		kResourceStats.ullGrannyReadTimeMicroseconds,
		kResourceStats.ullGrannyReadWorstMicroseconds,
		kResourceStats.ullGrannyLoadTimeMicroseconds,
		kResourceStats.ullGrannyLoadWorstMicroseconds,
		kResourceStats.szSlowestGrannyFile,
		kResourceStats.dwPreCachePendingTasks,
		kResourceStats.ullPreCacheQueuedTasks,
		kResourceStats.ullPreCacheExecutedTasks,
		kResourceStats.ullPreCacheFrameTimeMicroseconds,
		kResourceStats.ullPreCacheTaskTimeMicroseconds,
		kResourceStats.ullPreCacheTaskWorstMicroseconds,
		kResourceStats.ullPreCacheTasksOver1ms,
		kResourceStats.ullPreCacheTasksOver2ms,
		kResourceStats.ullPreCacheTasksOver4ms,
		kResourceStats.ullPreCacheTasksOver8ms,
		kResourceStats.ullPreCacheTasksOver16ms,
		kResourceStats.ullAreaObjectScans,
		kResourceStats.ullAreaObjectEntriesChecked,
		kResourceStats.ullAreaObjectScanTimeMicroseconds,
		kResourceStats.ullAreaObjectScanWorstMicroseconds,
		kResourceStats.ullAreaObjectInstancesCreated,
		kResourceStats.ullAreaObjectInstancesDestroyed,
		kResourceStats.ullAreaObjectCreateTimeMicroseconds,
		kResourceStats.ullAreaObjectDestroyTimeMicroseconds,
		kResourceStats.dwOfflineShopPendingTasks,
		kResourceStats.ullOfflineShopExecutedTasks,
		kResourceStats.ullOfflineShopTaskTimeMicroseconds,
		kResourceStats.ullOfflineShopTaskWorstMicroseconds,
		c_rkThingStats.ullLoadModelsCalls,
		c_rkThingStats.ullLoadModelsFailures,
		c_rkThingStats.ullLoadModelsTimeMicroseconds,
		c_rkThingStats.ullLoadModelsWorstMicroseconds,
		c_rkThingStats.ullLoadMotionsCalls,
		c_rkThingStats.ullLoadMotionsFailures,
		c_rkThingStats.ullLoadMotionsTimeMicroseconds,
		c_rkThingStats.ullLoadMotionsWorstMicroseconds,
		kResourceStats.ullDeletingFastPathSkips,
		kResourceStats.ullDeletingDeadlineRebuilds,
		kResourceStats.ullRace112ManifestEnqueueTimeMicroseconds,
		kResourceStats.ullRace112DataLoadCalls,
		kResourceStats.ullRace112DataLoadTimeMicroseconds,
		kResourceStats.ullRace112DataLoadWorstMicroseconds,
		kResourceStats.ullPreCacheDuplicatesSkipped,
		kResourceStats.ullPreCacheBudgetDeferrals,
		kResourceStats.ullPreCacheForcedProgress,
		kResourceStats.szLastResourceLoadFailurePath,
		kResourceStats.szLastResourceLoadFailureType,
		kResourceStats.szLastResourceLoadFailureStage,
		kResourceStats.szLastResourceLoadFailureParent);

	CNetworkStream::TCipherPerformanceStats kCipherStats;
	m_pyNetworkStream.GetCipherPerformanceStats(&kCipherStats);
	fprintf(m_pkTestBenchmarkFile, "cipher;%u;%I64u;%I64u;%I64u;%I64u\n",
		dwCurrentTime - m_dwTestBenchmarkStartTime,
		kCipherStats.ullEncryptBytes,
		kCipherStats.ullDecryptBytes,
		kCipherStats.ullEncryptTimeMicroseconds,
		kCipherStats.ullDecryptTimeMicroseconds);
#endif
	fflush(m_pkTestBenchmarkFile);
#ifdef ENABLE_RESOURCE_PERFORMANCE_PROFILING
	const unsigned __int64 ullReportWriteTime = GetTestBenchmarkTimeMicroseconds(ullReportWriteStart, GetTestBenchmarkCounter());
	m_kTestBenchmarkData.dwReportWriteTimeMicroseconds = ullReportWriteTime > 0xffffffffULL ? 0xffffffffUL : static_cast<DWORD>(ullReportWriteTime);
#endif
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

#ifdef ENABLE_RESOURCE_PERFORMANCE_PROFILING
DWORD CPythonApplication::__GetTestBenchmarkFramePercentile(DWORD dwPercentileNumerator, DWORD dwPercentileDenominator) const
{
	// Histogram buckets are 100 microseconds and use the nearest-rank percentile.
	// The last bucket contains every frame at or above 1000 ms.
	if (!m_ullTestBenchmarkFrameSamples || !dwPercentileNumerator || !dwPercentileDenominator)
		return 0;

	const unsigned __int64 ullTarget = (m_ullTestBenchmarkFrameSamples * dwPercentileNumerator + dwPercentileDenominator - 1) / dwPercentileDenominator;
	unsigned __int64 ullFrameCount = 0;
	for (DWORD i = 0; i <= 10000; ++i)
	{
		ullFrameCount += m_aullTestBenchmarkFrameTimes[i];
		if (ullFrameCount >= ullTarget)
			return i * 100;
	}

	return 0;
}

unsigned __int64 CPythonApplication::__GetTestBenchmarkTailAverageFrameTimeMicroseconds(DWORD dwPercentileNumerator, DWORD dwPercentileDenominator) const
{
	// This is an aggregate approximation: each bucket contributes its representative value.
	// The 10000th bucket represents every frame at or above 1000 ms.
	if (!m_ullTestBenchmarkFrameSamples || m_ullTestBenchmarkFrameSamples < dwPercentileDenominator || !dwPercentileNumerator || !dwPercentileDenominator)
		return 0;

	const unsigned __int64 ullTailSamples = (m_ullTestBenchmarkFrameSamples * dwPercentileNumerator + dwPercentileDenominator - 1) / dwPercentileDenominator;
	if (!ullTailSamples)
		return 0;

	unsigned __int64 ullRemainingSamples = ullTailSamples;
	unsigned __int64 ullTotalFrameTimeMicroseconds = 0;
	for (int i = 10000; i >= 0 && ullRemainingSamples; --i)
	{
		const unsigned __int64 ullBucketSamples = m_aullTestBenchmarkFrameTimes[i];
		const unsigned __int64 ullSamplesFromBucket = ullBucketSamples < ullRemainingSamples ? ullBucketSamples : ullRemainingSamples;
		const unsigned __int64 ullBucketTimeMicroseconds = static_cast<unsigned __int64>(i) * 100;
		if (ullSamplesFromBucket && ullBucketTimeMicroseconds > (~static_cast<unsigned __int64>(0) - ullTotalFrameTimeMicroseconds) / ullSamplesFromBucket)
			return 0xffffffffULL;

		ullTotalFrameTimeMicroseconds += ullSamplesFromBucket * ullBucketTimeMicroseconds;
		ullRemainingSamples -= ullSamplesFromBucket;
	}

	return ullRemainingSamples ? 0 : ullTotalFrameTimeMicroseconds / ullTailSamples;
}

DWORD CPythonApplication::__GetTestBenchmarkLowFPS(DWORD dwPercentileNumerator, DWORD dwPercentileDenominator) const
{
	// 1% low is the reciprocal of P99 frametime; 0.1% low uses P99.9.
	// Do not report a value until the requested percentile has enough samples.
	if (m_ullTestBenchmarkFrameSamples < dwPercentileDenominator)
		return 0;

	const DWORD dwWorstFrameTimeMicroseconds = __GetTestBenchmarkFramePercentile(dwPercentileDenominator - dwPercentileNumerator, dwPercentileDenominator);
	return dwWorstFrameTimeMicroseconds ? 1000000 / dwWorstFrameTimeMicroseconds : 0;
}

void CPythonApplication::__UpdateTestBenchmarkMemory(DWORD dwCurrentTime)
{
	const bool bMemorySampleDue = dwCurrentTime - m_dwTestBenchmarkLastMemoryTime >= 2000;
	const bool bAddressSpaceScanDue = dwCurrentTime - m_dwTestBenchmarkLastAddressSpaceScanTime >= 30000;
	if (!bMemorySampleDue && !bAddressSpaceScanDue)
		return;

	if (bMemorySampleDue)
	{
		m_dwTestBenchmarkLastMemoryTime = dwCurrentTime;
		const unsigned __int64 ullMemorySampleStart = GetTestBenchmarkCounter();

		TGetProcessMemoryInfo pGetProcessMemoryInfo = GetProcessMemoryInfoFunction();
		if (pGetProcessMemoryInfo)
		{
			PROCESS_MEMORY_COUNTERS_EX kMemoryCounters;
			ZeroMemory(&kMemoryCounters, sizeof(kMemoryCounters));
			if (pGetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PPROCESS_MEMORY_COUNTERS>(&kMemoryCounters), sizeof(kMemoryCounters)))
			{
				m_kTestBenchmarkData.ullWorkingSetBytes = static_cast<unsigned __int64>(kMemoryCounters.WorkingSetSize);
				m_kTestBenchmarkData.ullPeakWorkingSetBytes = static_cast<unsigned __int64>(kMemoryCounters.PeakWorkingSetSize);
				m_kTestBenchmarkData.ullPrivateBytes = static_cast<unsigned __int64>(kMemoryCounters.PrivateUsage);
				// PROCESS_MEMORY_COUNTERS_EX has no peak PrivateUsage field; keep the maximum sampled value.
				if (m_kTestBenchmarkData.ullPrivateBytes > m_kTestBenchmarkData.ullPeakPrivateBytes)
					m_kTestBenchmarkData.ullPeakPrivateBytes = m_kTestBenchmarkData.ullPrivateBytes;
			}
		}

		const unsigned __int64 ullMemorySampleTime = GetTestBenchmarkTimeMicroseconds(ullMemorySampleStart, GetTestBenchmarkCounter());
		m_kTestBenchmarkData.dwMemorySampleTimeMicroseconds = ullMemorySampleTime > 0xffffffffULL ? 0xffffffffUL : static_cast<DWORD>(ullMemorySampleTime);
	}

	if (bAddressSpaceScanDue)
	{
		m_dwTestBenchmarkLastAddressSpaceScanTime = dwCurrentTime;
		const unsigned __int64 ullAddressSpaceScanStart = GetTestBenchmarkCounter();
		SYSTEM_INFO kSystemInfo;
		GetSystemInfo(&kSystemInfo);
		unsigned char* pAddress = static_cast<unsigned char*>(kSystemInfo.lpMinimumApplicationAddress);
		unsigned char* pMaximumAddress = static_cast<unsigned char*>(kSystemInfo.lpMaximumApplicationAddress);
		unsigned __int64 ullVirtualAddressSpaceBytes = 0;
		unsigned __int64 ullLargestFreeAddressBlockBytes = 0;

		while (pAddress < pMaximumAddress)
		{
			MEMORY_BASIC_INFORMATION kMemoryInformation;
			ZeroMemory(&kMemoryInformation, sizeof(kMemoryInformation));
			if (!VirtualQuery(pAddress, &kMemoryInformation, sizeof(kMemoryInformation)))
				break;
			if (!kMemoryInformation.RegionSize)
				break;

			const unsigned __int64 ullRegionSize = static_cast<unsigned __int64>(kMemoryInformation.RegionSize);
			if (kMemoryInformation.State != MEM_FREE)
				ullVirtualAddressSpaceBytes += ullRegionSize;
			else if (ullRegionSize > ullLargestFreeAddressBlockBytes)
				ullLargestFreeAddressBlockBytes = ullRegionSize;

			unsigned char* pNextAddress = pAddress + kMemoryInformation.RegionSize;
			if (pNextAddress <= pAddress)
				break;
			pAddress = pNextAddress;
		}

		m_kTestBenchmarkData.ullVirtualAddressSpaceBytes = ullVirtualAddressSpaceBytes;
		if (ullVirtualAddressSpaceBytes > m_kTestBenchmarkData.ullPeakVirtualAddressSpaceBytes)
			m_kTestBenchmarkData.ullPeakVirtualAddressSpaceBytes = ullVirtualAddressSpaceBytes;
		m_kTestBenchmarkData.ullLargestFreeAddressBlockBytes = ullLargestFreeAddressBlockBytes;
		const unsigned __int64 ullAddressSpaceScanTime = GetTestBenchmarkTimeMicroseconds(ullAddressSpaceScanStart, GetTestBenchmarkCounter());
		m_kTestBenchmarkData.dwAddressSpaceScanTimeMicroseconds = ullAddressSpaceScanTime > 0xffffffffULL ? 0xffffffffUL : static_cast<DWORD>(ullAddressSpaceScanTime);
	}
}

#else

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
#endif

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
	DWORD dwBenchmarkDrawCallsAfterShadow = 0;
	DWORD dwBenchmarkDrawCallsAfterWorld = 0;
	DWORD dwBenchmarkDrawCallsAfterCharacter = 0;
	DWORD dwBenchmarkDrawCallsAfterWater = 0;
	DWORD dwBenchmarkDrawCallsAfterEffect = 0;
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
#ifdef ENABLE_TEST_BENCHMARK
		if (m_bTestBenchmarkEnabled)
		{
			dwBenchmarkDrawCallsAfterShadow = STATEMANAGER.GetTestBenchmarkDrawCalls();
			m_kTestBenchmarkData.dwShadowDrawCalls = dwBenchmarkDrawCallsAfterShadow;
		}
#endif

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
		{
			dwBenchmarkDrawCallsAfterWorld = STATEMANAGER.GetTestBenchmarkDrawCalls();
			m_kTestBenchmarkData.dwWorldDrawCalls = dwBenchmarkDrawCallsAfterWorld - dwBenchmarkDrawCallsAfterShadow;
			m_kTestBenchmarkData.dwWorldRenderTime = ELTimer_GetMSec() - dwBenchmarkWorldStart;
		}

		DWORD dwBenchmarkCharacterStart = ELTimer_GetMSec();
#endif
		m_kChrMgr.Render();
#ifdef ENABLE_TEST_BENCHMARK
		if (m_bTestBenchmarkEnabled)
		{
			dwBenchmarkDrawCallsAfterCharacter = STATEMANAGER.GetTestBenchmarkDrawCalls();
			m_kTestBenchmarkData.dwCharacterDrawCalls = dwBenchmarkDrawCallsAfterCharacter - dwBenchmarkDrawCallsAfterWorld;
			m_kTestBenchmarkData.dwCharacterRenderTime = ELTimer_GetMSec() - dwBenchmarkCharacterStart;
#ifdef ENABLE_RESOURCE_PERFORMANCE_PROFILING
			m_kTestBenchmarkData.dwCharacterAliveCount = CPythonCharacterManager::GetBenchmarkAliveCount();
			m_kTestBenchmarkData.dwCharacterFrustumCulledCount = CPythonCharacterManager::GetBenchmarkFrustumCulledCount();
			m_kTestBenchmarkData.dwCharacterSortInputCount = CPythonCharacterManager::GetBenchmarkSortInputCount();
			m_kTestBenchmarkData.dwCharacterRenderedCount = CPythonCharacterManager::GetBenchmarkRenderedCount();
			m_kTestBenchmarkData.dwCharacterSortTimeMicroseconds = CPythonCharacterManager::GetBenchmarkSortTimeMicroseconds();
			m_kTestBenchmarkData.dwCharacterFrustumTestTimeMicroseconds = CPythonCharacterManager::GetBenchmarkFrustumTestTimeMicroseconds();
			m_kTestBenchmarkData.dwCharacterRenderListTotalTimeMicroseconds = CPythonCharacterManager::GetBenchmarkRenderListTotalTimeMicroseconds();
#endif
		}
#endif

		m_pyBackground.SetBackgroundDirLight();
		m_pyBackground.RenderWater();
		m_pyBackground.RenderSnow();
#ifdef ENABLE_TEST_BENCHMARK
		if (m_bTestBenchmarkEnabled)
		{
			dwBenchmarkDrawCallsAfterWater = STATEMANAGER.GetTestBenchmarkDrawCalls();
			m_kTestBenchmarkData.dwWorldDrawCalls += dwBenchmarkDrawCallsAfterWater - dwBenchmarkDrawCallsAfterCharacter;
		}
#endif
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
		{
			dwBenchmarkDrawCallsAfterEffect = STATEMANAGER.GetTestBenchmarkDrawCalls();
			m_kTestBenchmarkData.dwEffectDrawCalls = dwBenchmarkDrawCallsAfterEffect - dwBenchmarkDrawCallsAfterWater;
			m_kTestBenchmarkData.dwEffectRenderTime = ELTimer_GetMSec() - dwBenchmarkEffectStart;
		}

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
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
		MapLoadingProfiler::Mark("game_scene_render_complete");
#endif

#ifdef ENABLE_TEST_BENCHMARK
		if (m_bTestBenchmarkEnabled)
			m_kTestBenchmarkData.dwGameRenderTime = ELTimer_GetMSec() - dwBenchmarkRenderStart;
#endif
		#ifdef TELEMETRIA_TELEPORT
		TeleportTiming_Finish();
		#endif

#ifdef ENABLE_TEST_BENCHMARK
		if (m_bTestBenchmarkEnabled)
			m_dwTestBenchmarkGameRenderDrawCalls = STATEMANAGER.GetTestBenchmarkDrawCalls();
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
#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING) && defined(ENABLE_TEST_BENCHMARK)
		if (m_bTestBenchmarkEnabled)
		{
			m_kTestBenchmarkData.dwCharacterAliveCount = CPythonCharacterManager::GetBenchmarkAliveCount();
			m_kTestBenchmarkData.dwCharacterFrustumCulledCount = CPythonCharacterManager::GetBenchmarkFrustumCulledCount();
			m_kTestBenchmarkData.dwCharacterSortInputCount = CPythonCharacterManager::GetBenchmarkSortInputCount();
			m_kTestBenchmarkData.dwCharacterRenderedCount = CPythonCharacterManager::GetBenchmarkRenderedCount();
			m_kTestBenchmarkData.dwCharacterSortTimeMicroseconds = CPythonCharacterManager::GetBenchmarkSortTimeMicroseconds();
			m_kTestBenchmarkData.dwCharacterFrustumTestTimeMicroseconds = CPythonCharacterManager::GetBenchmarkFrustumTestTimeMicroseconds();
			m_kTestBenchmarkData.dwCharacterRenderListTotalTimeMicroseconds = CPythonCharacterManager::GetBenchmarkRenderListTotalTimeMicroseconds();
		}
#endif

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
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
	MapLoadingProfiler::Mark("game_scene_render_complete");
#endif
	DWORD t18=ELTimer_GetMSec();
	DWORD tEnd=ELTimer_GetMSec();

#ifdef ENABLE_TEST_BENCHMARK
	if (m_bTestBenchmarkEnabled)
		m_dwTestBenchmarkGameRenderDrawCalls = STATEMANAGER.GetTestBenchmarkDrawCalls();
#endif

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
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
	MapLoadingProfiler::CScope kAppProcessScope(MapLoadingProfiler::METRIC_APP_PROCESS_WAIT, MapLoadingProfiler::IsWaitingForLoadingUpdate());
#endif
#if defined(CHECK_LATEST_DATA_FILES)
	if (CheckLatestFiles_PollEvent())
		return false;
#endif
	ELTimer_SetFrameMSec();
#if defined(ENABLE_ADAPTIVE_PROGRESSIVE_LOADING) && defined(ENABLE_STEPTIMER_FPS)
	static LARGE_INTEGER s_liPreCacheFrequency = { 0 };
	static unsigned __int64 s_ullPreCachePreviousTailUs = 0;
	static unsigned __int64 s_ullPreCachePreviousTaskUs = 2000;
	static DWORD s_dwPreCacheHeadObservedAt = 0;
	static bool s_bPreCacheTailValid = false;
	static bool s_bPreCacheHeadObserved = false;
	LARGE_INTEGER liPreCacheFrameStart = { 0 };
	LARGE_INTEGER liPreCacheAfterTask = { 0 };
	bool bPreCacheMeasure = false;
	bool bPreCacheRendered = false;
	if (CPythonPlayerSettingsModule::Instance().HasPendingPreCache() && m_pyNetworkStream.IsGamePhase())
	{
		if (!s_liPreCacheFrequency.QuadPart)
			QueryPerformanceFrequency(&s_liPreCacheFrequency);
		bPreCacheMeasure = s_liPreCacheFrequency.QuadPart > 0 && QueryPerformanceCounter(&liPreCacheFrameStart);
	}
#endif

	// 	m_Profiler.Clear();
	DWORD dwStart = ELTimer_GetMSec();
#ifdef ENABLE_TEST_BENCHMARK
	#ifdef ENABLE_RESOURCE_PERFORMANCE_PROFILING
	unsigned __int64 ullBenchmarkFrameStart = 0;
	if (m_bTestBenchmarkEnabled)
		ullBenchmarkFrameStart = GetTestBenchmarkCounter();
	#endif
	if (m_bTestBenchmarkEnabled)
	{
	#ifdef ENABLE_RESOURCE_PERFORMANCE_PROFILING
		m_kTestBenchmarkData.dwWaitTimeMicroseconds = 0;
		m_kTestBenchmarkData.dwRenderTimeMicroseconds = 0;
	#endif
	}
#endif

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
#ifdef ENABLE_RESOURCE_PERFORMANCE_PROFILING
	unsigned __int64 ullBenchmarkUpdateStart = 0;
	if (m_bTestBenchmarkEnabled)
		ullBenchmarkUpdateStart = GetTestBenchmarkCounter();
#endif
#endif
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
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
	{
		MapLoadingProfiler::CScope kNetworkProcessScope(MapLoadingProfiler::METRIC_NETWORK_PROCESS, MapLoadingProfiler::IsWaitingForLoadingUpdate());
		m_pyNetworkStream.Process();
	}
#else
	m_pyNetworkStream.Process();
#endif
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
#ifdef ENABLE_RESOURCE_PERFORMANCE_PROFILING
	unsigned __int64 ullBenchmarkResourceStart = 0;
#endif
	if (m_bTestBenchmarkEnabled)
	{
		dwBenchmarkResourceStart = ELTimer_GetMSec();
#ifdef ENABLE_RESOURCE_PERFORMANCE_PROFILING
		ullBenchmarkResourceStart = GetTestBenchmarkCounter();
#endif
	}
#endif
	__UpdateCamera();
#ifdef __PERFORMANCE_CHECK__
	DWORD dwUpdateTime6=ELTimer_GetMSec();
#endif
	// Update Game Playing
	CResourceManager::Instance().Update();
#ifdef ENABLE_PERFORMANCE_IMPROVEMENTS_NEW
	// DEV: porcjujemy preload GR2 w głównym wątku, aby nie blokować ekranu logowania ani nie łamać bezpieczeństwa Granny/D3D.
#if defined(ENABLE_ADAPTIVE_PROGRESSIVE_LOADING) && defined(ENABLE_STEPTIMER_FPS)
	CPythonPlayerSettingsModule& rkPreCache = CPythonPlayerSettingsModule::Instance();
	if (bPreCacheMeasure && rkPreCache.HasPendingPreCache() && m_pyNetworkStream.IsGamePhase())
	{
		LARGE_INTEGER liDecision;
		if (QueryPerformanceCounter(&liDecision))
		{
			const DWORD dwNow = ELTimer_GetMSec();
			if (!s_bPreCacheHeadObserved)
			{
				s_dwPreCacheHeadObservedAt = dwNow;
				s_bPreCacheHeadObserved = true;
			}
			const unsigned __int64 ullSpentUs = GetAdaptivePreCacheMicroseconds(liPreCacheFrameStart, liDecision, s_liPreCacheFrequency);
			// Active wall time excludes the FPS limiter; the previous tail includes Render and Present.
			// The previous task is an estimate, never a guarantee for the next GR2.
			const unsigned __int64 ullEstimatedUs = ullSpentUs + (s_bPreCacheTailValid ? s_ullPreCachePreviousTailUs : 0) + s_ullPreCachePreviousTaskUs + 750;
			const bool bOverBudget = ullEstimatedUs >= 1000000ULL / STEPTIMER_FPS_LIMIT;
			// Let exactly one queued task through after bounded observed waiting time.
			const bool bForceProgress = bOverBudget && DWORD(dwNow - s_dwPreCacheHeadObservedAt) >= 250;
			const bool bExecuteTask = !bOverBudget || bForceProgress;
			rkPreCache.UpdatePreCache(bExecuteTask);
#if defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING)
			if (bOverBudget && CResourceManager::Instance().IsPerformanceProfilingEnabled())
			{
				if (bForceProgress)
					CResourceManager::Instance().RecordPreCacheForcedProgress();
				else
					CResourceManager::Instance().RecordPreCacheBudgetDeferral();
			}
#endif
			if (QueryPerformanceCounter(&liPreCacheAfterTask))
			{
				if (bExecuteTask)
					s_ullPreCachePreviousTaskUs = GetAdaptivePreCacheMicroseconds(liDecision, liPreCacheAfterTask, s_liPreCacheFrequency);
			}
			if (bExecuteTask)
			{
				s_bPreCacheHeadObserved = rkPreCache.HasPendingPreCache();
				s_dwPreCacheHeadObservedAt = dwNow;
				if (!s_bPreCacheHeadObserved)
					s_bPreCacheTailValid = false;
			}
		}
		else
			rkPreCache.UpdatePreCache();
	}
	else
	{
		rkPreCache.UpdatePreCache();
		if (!rkPreCache.HasPendingPreCache() || !m_pyNetworkStream.IsGamePhase())
		{
			s_bPreCacheHeadObserved = false;
			s_bPreCacheTailValid = false;
			s_ullPreCachePreviousTaskUs = 2000;
		}
	}
#else
	CPythonPlayerSettingsModule::Instance().UpdatePreCache();
#endif
#endif
#ifdef ENABLE_TEST_BENCHMARK
	if (m_bTestBenchmarkEnabled)
	{
		m_kTestBenchmarkData.dwResourceTime = ELTimer_GetMSec() - dwBenchmarkResourceStart;
#ifdef ENABLE_RESOURCE_PERFORMANCE_PROFILING
		if (ullBenchmarkResourceStart)
			m_kTestBenchmarkData.dwResourceTimeMicroseconds = static_cast<DWORD>(GetTestBenchmarkTimeMicroseconds(ullBenchmarkResourceStart, GetTestBenchmarkCounter()));
#endif
	}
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
#if defined(ENABLE_TEST_BENCHMARK) && defined(ENABLE_RESOURCE_PERFORMANCE_PROFILING)
	if (m_bTestBenchmarkEnabled && ullBenchmarkUpdateStart)
	{
		m_kTestBenchmarkData.dwUpdateTimeMicroseconds = static_cast<DWORD>(GetTestBenchmarkTimeMicroseconds(ullBenchmarkUpdateStart, GetTestBenchmarkCounter()));
	}
#endif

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

#ifdef ENABLE_TEST_BENCHMARK
#ifdef ENABLE_RESOURCE_PERFORMANCE_PROFILING
	unsigned __int64 ullBenchmarkRenderStart = 0;
#endif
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
#ifdef ENABLE_TEST_BENCHMARK
#ifdef ENABLE_RESOURCE_PERFORMANCE_PROFILING
		if (m_bTestBenchmarkEnabled)
			ullBenchmarkRenderStart = GetTestBenchmarkCounter();
#endif
#endif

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
			if (m_bTestBenchmarkEnabled)
			{
				m_kTestBenchmarkData.dwShadowDrawCalls = 0;
				m_kTestBenchmarkData.dwWorldDrawCalls = 0;
				m_kTestBenchmarkData.dwCharacterDrawCalls = 0;
				m_kTestBenchmarkData.dwEffectDrawCalls = 0;
				m_kTestBenchmarkData.dwUIDrawCalls = 0;
				m_kTestBenchmarkData.dwOtherDrawCalls = 0;
#ifdef ENABLE_RESOURCE_PERFORMANCE_PROFILING
				m_kTestBenchmarkData.dwCharacterAliveCount = 0;
				m_kTestBenchmarkData.dwCharacterFrustumCulledCount = 0;
				m_kTestBenchmarkData.dwCharacterSortInputCount = 0;
				m_kTestBenchmarkData.dwCharacterRenderedCount = 0;
				m_kTestBenchmarkData.dwCharacterSortTimeMicroseconds = 0;
				m_kTestBenchmarkData.dwCharacterFrustumTestTimeMicroseconds = 0;
				m_kTestBenchmarkData.dwCharacterRenderListTotalTimeMicroseconds = 0;
#endif
			}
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
				{
					const DWORD dwTotalDrawCalls = STATEMANAGER.GetTestBenchmarkDrawCalls();
					m_kTestBenchmarkData.dwUIDrawCalls = dwTotalDrawCalls >= m_dwTestBenchmarkGameRenderDrawCalls
						? dwTotalDrawCalls - m_dwTestBenchmarkGameRenderDrawCalls
						: 0;
					const DWORD dwClassifiedDrawCalls = m_kTestBenchmarkData.dwShadowDrawCalls +
						m_kTestBenchmarkData.dwWorldDrawCalls +
						m_kTestBenchmarkData.dwCharacterDrawCalls +
						m_kTestBenchmarkData.dwEffectDrawCalls +
						m_kTestBenchmarkData.dwUIDrawCalls;
					m_kTestBenchmarkData.dwOtherDrawCalls = dwTotalDrawCalls >= dwClassifiedDrawCalls
						? dwTotalDrawCalls - dwClassifiedDrawCalls
						: 0;
					m_kTestBenchmarkData.dwUIRenderTime = ELTimer_GetMSec() - dwBenchmarkUIRenderStart;
				}
#endif
				/////////////////////

#ifdef ENABLE_GPU_SKINNING
				// Final cleanup for GPU skinning state at end of every frame
				MODELSHADER.FlushRendering();
#endif

				m_pyGraphic.End();

				m_pyGraphic.Show();
#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
			MapLoadingProfiler::OnFramePresented();
#endif
#if defined(ENABLE_ADAPTIVE_PROGRESSIVE_LOADING) && defined(ENABLE_STEPTIMER_FPS)
				bPreCacheRendered = true;
#endif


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

#ifdef ENABLE_TEST_BENCHMARK
#ifdef ENABLE_RESOURCE_PERFORMANCE_PROFILING
	if (m_bTestBenchmarkEnabled && ullBenchmarkRenderStart)
		m_kTestBenchmarkData.dwRenderTimeMicroseconds = static_cast<DWORD>(GetTestBenchmarkTimeMicroseconds(ullBenchmarkRenderStart, GetTestBenchmarkCounter()));
#endif
#endif

#if defined(ENABLE_ADAPTIVE_PROGRESSIVE_LOADING) && defined(ENABLE_STEPTIMER_FPS)
	if (bPreCacheMeasure && CPythonPlayerSettingsModule::Instance().HasPendingPreCache())
	{
		LARGE_INTEGER liPreCacheActiveEnd;
		if (bPreCacheRendered && liPreCacheAfterTask.QuadPart && QueryPerformanceCounter(&liPreCacheActiveEnd))
		{
			s_ullPreCachePreviousTailUs = GetAdaptivePreCacheMicroseconds(liPreCacheAfterTask, liPreCacheActiveEnd, s_liPreCacheFrequency);
			s_bPreCacheTailValid = true;
		}
		else
			s_bPreCacheTailValid = false;
	}
	else if (bPreCacheMeasure)
		s_bPreCacheTailValid = false;
#endif
	#ifdef ENABLE_STEPTIMER_FPS
	#ifdef ENABLE_TEST_BENCHMARK
#ifdef ENABLE_RESOURCE_PERFORMANCE_PROFILING
	unsigned __int64 ullBenchmarkWaitStart = 0;
	if (m_bTestBenchmarkEnabled)
		ullBenchmarkWaitStart = GetTestBenchmarkCounter();
	#endif
	#endif
	DX::StepTimer::instance().WaitForNextFrame();
#else
	#ifdef ENABLE_TEST_BENCHMARK
#ifdef ENABLE_RESOURCE_PERFORMANCE_PROFILING
	unsigned __int64 ullBenchmarkWaitStart = 0;
	if (m_bTestBenchmarkEnabled)
		ullBenchmarkWaitStart = GetTestBenchmarkCounter();
	#endif
	#endif
	int rest = s_uiNextFrameTime - ELTimer_GetMSec();

	if (rest > 0 && !bCurrentLateUpdate )
	{
		s_uiLoad -= rest;
		Sleep(rest);
	}
#endif
	#ifdef ENABLE_TEST_BENCHMARK
#ifdef ENABLE_RESOURCE_PERFORMANCE_PROFILING
	if (m_bTestBenchmarkEnabled && ullBenchmarkWaitStart)
		m_kTestBenchmarkData.dwWaitTimeMicroseconds = static_cast<DWORD>(GetTestBenchmarkTimeMicroseconds(ullBenchmarkWaitStart, GetTestBenchmarkCounter()));
	#endif
	#endif

	++s_dwUpdateFrameCount;

	s_uiLoad += ELTimer_GetMSec() - dwStart;
#ifdef ENABLE_TEST_BENCHMARK
#ifdef ENABLE_RESOURCE_PERFORMANCE_PROFILING
	if (m_bTestBenchmarkEnabled)
	{
		const unsigned __int64 ullBenchmarkFrameEnd = GetTestBenchmarkCounter();
		if (!ullBenchmarkFrameStart)
		{
			// Benchmark was enabled after this frame had already started.
			// Establish the first valid reference point without recording a fake QPC interval from zero.
			m_ullTestBenchmarkPreviousFrameEndCounter = ullBenchmarkFrameEnd;
		}
		else
		{
		const unsigned __int64 ullProcessFrameTimeMicroseconds = GetTestBenchmarkTimeMicroseconds(ullBenchmarkFrameStart, ullBenchmarkFrameEnd);
		const unsigned __int64 ullFrameTimeMicroseconds = m_ullTestBenchmarkPreviousFrameEndCounter
			? GetTestBenchmarkTimeMicroseconds(m_ullTestBenchmarkPreviousFrameEndCounter, ullBenchmarkFrameEnd)
			: ullProcessFrameTimeMicroseconds;
		m_ullTestBenchmarkPreviousFrameEndCounter = ullBenchmarkFrameEnd;
		DWORD dwBenchmarkEndTime = ELTimer_GetMSec();
		m_kTestBenchmarkData.dwFrameTime = dwBenchmarkEndTime - dwStart;
		m_kTestBenchmarkData.dwUpdateTime = m_dwCurUpdateTime;
		m_kTestBenchmarkData.dwRenderTime = m_dwCurRenderTime;
		m_kTestBenchmarkData.dwCPUFrameTimeMicroseconds = static_cast<DWORD>(ullProcessFrameTimeMicroseconds > m_kTestBenchmarkData.dwWaitTimeMicroseconds ? ullProcessFrameTimeMicroseconds - m_kTestBenchmarkData.dwWaitTimeMicroseconds : 0);
		m_ullTestBenchmarkFrameTimeMicroseconds += ullFrameTimeMicroseconds;

		if (m_kTestBenchmarkData.dwFrameTime > m_kTestBenchmarkData.dwWorstFrameTime)
			m_kTestBenchmarkData.dwWorstFrameTime = m_kTestBenchmarkData.dwFrameTime;

		const unsigned __int64 ullFrameTimeIndex = (ullFrameTimeMicroseconds + 50) / 100;
		DWORD dwFrameTimeIndex = static_cast<DWORD>(ullFrameTimeIndex > 10000 ? 10000 : ullFrameTimeIndex);
		++m_aullTestBenchmarkFrameTimes[dwFrameTimeIndex];
		++m_ullTestBenchmarkFrameSamples;
		m_kTestBenchmarkData.ullFrameSamples = m_ullTestBenchmarkFrameSamples;
		m_kTestBenchmarkData.dwAverageFrameTimeMicroseconds = static_cast<DWORD>(m_ullTestBenchmarkFrameTimeMicroseconds / m_ullTestBenchmarkFrameSamples);
		m_kTestBenchmarkData.dwAverageFPS = static_cast<DWORD>((m_ullTestBenchmarkFrameSamples * 1000000) / (m_ullTestBenchmarkFrameTimeMicroseconds ? m_ullTestBenchmarkFrameTimeMicroseconds : 1));
		m_kTestBenchmarkData.dwP50FrameTimeMicroseconds = __GetTestBenchmarkFramePercentile(50, 100);
		m_kTestBenchmarkData.dwP95FrameTimeMicroseconds = __GetTestBenchmarkFramePercentile(95, 100);
		m_kTestBenchmarkData.dwP99FrameTimeMicroseconds = __GetTestBenchmarkFramePercentile(99, 100);
		m_kTestBenchmarkData.dwP99PointNineFrameTimeMicroseconds = __GetTestBenchmarkFramePercentile(999, 1000);
		m_kTestBenchmarkData.dwFPSFromP99 = m_kTestBenchmarkData.dwP99FrameTimeMicroseconds ? 1000000 / m_kTestBenchmarkData.dwP99FrameTimeMicroseconds : 0;
		m_kTestBenchmarkData.dwFPSFromP99PointNine = m_kTestBenchmarkData.dwP99PointNineFrameTimeMicroseconds ? 1000000 / m_kTestBenchmarkData.dwP99PointNineFrameTimeMicroseconds : 0;
		const unsigned __int64 ullOnePercentAverageFrameTime = __GetTestBenchmarkTailAverageFrameTimeMicroseconds(1, 100);
		const unsigned __int64 ullZeroPointOnePercentAverageFrameTime = __GetTestBenchmarkTailAverageFrameTimeMicroseconds(1, 1000);
		m_kTestBenchmarkData.dwOnePercentLowAverageFPS = ullOnePercentAverageFrameTime ? static_cast<DWORD>(1000000 / ullOnePercentAverageFrameTime) : 0;
		m_kTestBenchmarkData.dwZeroPointOnePercentLowAverageFPS = ullZeroPointOnePercentAverageFrameTime ? static_cast<DWORD>(1000000 / ullZeroPointOnePercentAverageFrameTime) : 0;
		if (ullFrameTimeMicroseconds > m_kTestBenchmarkData.dwWorstFrameTimeMicroseconds)
			m_kTestBenchmarkData.dwWorstFrameTimeMicroseconds = ullFrameTimeMicroseconds > 0xffffffffULL ? 0xffffffffUL : static_cast<DWORD>(ullFrameTimeMicroseconds);
		m_kTestBenchmarkData.dwOnePercentLowFPS = __GetTestBenchmarkLowFPS(1, 100);
		m_kTestBenchmarkData.dwZeroPointOnePercentLowFPS = __GetTestBenchmarkLowFPS(1, 1000);
		if (ullFrameTimeMicroseconds > 8333)
			++m_kTestBenchmarkData.ullFramesOver8Milliseconds;
		if (ullFrameTimeMicroseconds > 16667)
			++m_kTestBenchmarkData.ullFramesOver16Milliseconds;
		if (ullFrameTimeMicroseconds > 33333)
			++m_kTestBenchmarkData.ullFramesOver33Milliseconds;
		if (ullFrameTimeMicroseconds > 50000)
			++m_kTestBenchmarkData.ullFramesOver50Milliseconds;
		if (ullFrameTimeMicroseconds > 100000)
			++m_kTestBenchmarkData.ullFramesOver100Milliseconds;

		if (m_dwRenderFPS > m_kTestBenchmarkData.dwMaxFPS)
			m_kTestBenchmarkData.dwMaxFPS = m_dwRenderFPS;

		__UpdateTestBenchmarkLog(dwBenchmarkEndTime);
		}
	}
#else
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
#ifdef ENABLE_SPEEDTREE_PERSISTENT_CACHE
	CSpeedTreeForestDirectX8::Instance().Clear();
#endif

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
