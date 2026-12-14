#include "StdAfx.h"

#ifdef ENABLE_LOGIN_FLOW_PROFILING

#include <stdarg.h> // LOGIN_BASELINE_T1: va_list dla MarkFmt
#include "LoginFlowProfiler.h"

// [LOGIN_TIMING] T3 BUILD_ID: identyfikator buildu klienta, jednokrotnie przy pierwszym starcie profilera.
#if defined(__has_include)
#if __has_include("build_id.h")
#include "build_id.h"
#endif
#endif
#ifndef BUILD_ID_GIT_COMMIT
#define BUILD_ID_GIT_COMMIT "unknown"
#endif
#ifndef BUILD_ID_GENERATED
#define BUILD_ID_GENERATED "unknown"
#endif
static bool s_bBuildIdLogged = false;

static void __WriteBuildIdOnce()
{
	if (s_bBuildIdLogged)
		return;
	s_bBuildIdLogged = true;

	FILE* fp = fopen("login_flow_perf.log", "a");
	if (!fp)
		return;

	fprintf(fp, "BUILD_ID client: commit=%s generated=%s compiled=%s %s tcp_nodelay=%d login_flow_profiling=1 teleport_telemetry=%d
",
		BUILD_ID_GIT_COMMIT,
		BUILD_ID_GENERATED,
		__DATE__, __TIME__,
#ifdef ENABLE_LOGIN_TCP_NODELAY
		1
#else
		0
#endif
#ifdef TELEMETRIA_TELEPORT
		, 1
#else
		, 0
#endif
		);
	fclose(fp);
}

bool CLoginFlowProfiler::ms_bActive = false;
bool CLoginFlowProfiler::ms_bSelectToGame = false;
int CLoginFlowProfiler::ms_iFirstFrameType = CLoginFlowProfiler::FIRST_FRAME_NONE;
DWORD CLoginFlowProfiler::ms_dwAttemptCount = 0;
DWORD CLoginFlowProfiler::ms_dwSelectToGameAttemptCount = 0;
LONGLONG CLoginFlowProfiler::ms_llFrequency = 0;
LONGLONG CLoginFlowProfiler::ms_llStartCounter = 0;
CLoginFlowProfiler::TEvent CLoginFlowProfiler::ms_aEvent[CLoginFlowProfiler::EVENT_MAX_NUM];
int CLoginFlowProfiler::ms_iEventCount = 0;
CLoginFlowProfiler::TMetric CLoginFlowProfiler::ms_aMetric[CLoginFlowProfiler::METRIC_MAX_NUM];
int CLoginFlowProfiler::ms_iMetricCount = 0;

void CLoginFlowProfiler::__InitializeFrequency()
{
	if (ms_llFrequency)
		return;

	LARGE_INTEGER kFrequency;
	if (QueryPerformanceFrequency(&kFrequency))
		ms_llFrequency = kFrequency.QuadPart;
}

LONGLONG CLoginFlowProfiler::GetCounter()
{
	LARGE_INTEGER kCounter;
	QueryPerformanceCounter(&kCounter);
	return kCounter.QuadPart;
}

double CLoginFlowProfiler::__CounterToMilliseconds(LONGLONG llCounter)
{
	__InitializeFrequency();
	if (!ms_llFrequency)
		return 0.0;

	return double(llCounter) * 1000.0 / double(ms_llFrequency);
}

double CLoginFlowProfiler::GetElapsedMilliseconds(LONGLONG llStartCounter)
{
	return __CounterToMilliseconds(GetCounter() - llStartCounter);
}

void CLoginFlowProfiler::Start()
{
	if (ms_bActive)
		return;

	__InitializeFrequency();
	ms_bActive = true;
	ms_bSelectToGame = false;
	ms_iFirstFrameType = FIRST_FRAME_NONE;
	ms_iEventCount = 0;
	ms_iMetricCount = 0;
	__WriteBuildIdOnce();
	++ms_dwAttemptCount;
	ms_llStartCounter = GetCounter();
	Mark("LOGIN_CLICK_CONNECT");
}

bool CLoginFlowProfiler::StartSelectToGame()
{
	if (ms_bActive)
		return false;

	__InitializeFrequency();
	ms_bActive = true;
	ms_bSelectToGame = true;
	ms_iFirstFrameType = FIRST_FRAME_NONE;
	ms_iEventCount = 0;
	ms_iMetricCount = 0;
	__WriteBuildIdOnce();
	++ms_dwSelectToGameAttemptCount;
	ms_llStartCounter = GetCounter();
	Mark("SELECT_GAME_START_REQUEST");
	return true;
}

void CLoginFlowProfiler::Mark(const char* c_szName)
{
	if (!ms_bActive || !c_szName || !*c_szName || ms_iEventCount >= EVENT_MAX_NUM)
		return;

	TEvent& rkEvent = ms_aEvent[ms_iEventCount++];
	strncpy(rkEvent.szName, c_szName, sizeof(rkEvent.szName) - 1);
	rkEvent.szName[sizeof(rkEvent.szName) - 1] = '\0';
	rkEvent.llCounter = GetCounter();
}

bool CLoginFlowProfiler::IsActive()
{
	return ms_bActive;
}

// LOGIN_BASELINE_T1: marker z formatowanym opisem (liczniki, limity klatek)
void CLoginFlowProfiler::MarkFmt(const char* c_szFormat, ...)
{
	if (!ms_bActive || !c_szFormat)
		return;

	char szBuf[96];

	va_list args;
	va_start(args, c_szFormat);
	_vsnprintf(szBuf, sizeof(szBuf) - 1, c_szFormat, args);
	va_end(args);
	szBuf[sizeof(szBuf) - 1] = '\0';

	Mark(szBuf);
}

void CLoginFlowProfiler::__SetMetric(const char* c_szName, double fValue, BYTE byUnit)
{
	if (!c_szName || !*c_szName)
		return;

	for (int i = 0; i < ms_iMetricCount; ++i)
	{
		if (0 == strcmp(ms_aMetric[i].szName, c_szName))
		{
			ms_aMetric[i].fValue = fValue;
			ms_aMetric[i].byUnit = byUnit;
			return;
		}
	}

	if (ms_iMetricCount >= METRIC_MAX_NUM)
		return;

	TMetric& rkMetric = ms_aMetric[ms_iMetricCount++];
	strncpy(rkMetric.szName, c_szName, sizeof(rkMetric.szName) - 1);
	rkMetric.szName[sizeof(rkMetric.szName) - 1] = '\0';
	rkMetric.fValue = fValue;
	rkMetric.byUnit = byUnit;
}

void CLoginFlowProfiler::SetMetric(const char* c_szName, double fMilliseconds)
{
	__SetMetric(c_szName, fMilliseconds, METRIC_UNIT_MILLISECONDS);
}

void CLoginFlowProfiler::SetCountMetric(const char* c_szName, unsigned __int64 ullValue)
{
	__SetMetric(c_szName, static_cast<double>(ullValue), METRIC_UNIT_COUNT);
}

void CLoginFlowProfiler::SetMicrosecondMetric(const char* c_szName, unsigned __int64 ullValue)
{
	__SetMetric(c_szName, static_cast<double>(ullValue), METRIC_UNIT_MICROSECONDS);
}

void CLoginFlowProfiler::ArmFirstFrame(int iFirstFrameType)
{
	if (!ms_bActive)
		return;

	if (iFirstFrameType != FIRST_FRAME_SELECT_CONTENT &&
		iFirstFrameType != FIRST_FRAME_SELECT_INTERACTIVE &&
		iFirstFrameType != FIRST_FRAME_GAME_INTERACTIVE)
		return;

	ms_iFirstFrameType = iFirstFrameType;
}

void CLoginFlowProfiler::OnFramePresented()
{
	if (!ms_bActive || FIRST_FRAME_NONE == ms_iFirstFrameType)
		return;

	const int iFirstFrameType = ms_iFirstFrameType;
	ms_iFirstFrameType = FIRST_FRAME_NONE;

	if (FIRST_FRAME_SELECT_CONTENT == iFirstFrameType)
	{
		Mark("SELECT_FIRST_CONTENT_PRESENTED");
		return;
	}

	if (FIRST_FRAME_GAME_INTERACTIVE == iFirstFrameType)
	{
		Mark("GAME_FIRST_INTERACTIVE_PRESENTED");
		__WriteReport("SUCCESS");
		return;
	}

	if (ms_bSelectToGame)
	{
		Mark("SELECT_INTERACTIVE_DURING_GAME_TRANSITION");
		return;
	}

	if (__FindEvent("SELECT_FIRST_CONTENT_PRESENTED") < 0)
		Mark("SELECT_FIRST_CONTENT_PRESENTED");

	Mark("SELECT_FIRST_INTERACTIVE_PRESENTED");
	__WriteReport("SUCCESS");
}

void CLoginFlowProfiler::Abort(const char* c_szReason)
{
	if (!ms_bActive)
		return;

	Mark("LOGIN_FLOW_ABORTED");
	__WriteReport(c_szReason && *c_szReason ? c_szReason : "ABORTED");
}

bool CLoginFlowProfiler::IsSelectToGameActive()
{
	return ms_bActive && ms_bSelectToGame;
}

int CLoginFlowProfiler::__FindEvent(const char* c_szName, bool bFindLast)
{
	if (!c_szName)
		return -1;

	if (bFindLast)
	{
		for (int i = ms_iEventCount - 1; i >= 0; --i)
			if (0 == strcmp(ms_aEvent[i].szName, c_szName))
				return i;
	}
	else
	{
		for (int i = 0; i < ms_iEventCount; ++i)
			if (0 == strcmp(ms_aEvent[i].szName, c_szName))
				return i;
	}

	return -1;
}

void CLoginFlowProfiler::__WriteReport(const char* c_szStatus)
{
	struct TSpan
	{
		const char* c_szName;
		const char* c_szBegin;
		const char* c_szEnd;
	};

	static const TSpan c_aSpan[] =
	{
		{ "CLICK_TO_ACCOUNT_CONNECT", "LOGIN_CLICK_CONNECT", "ACCOUNT_CONNECT_BEGIN" },
		{ "ACCOUNT_TCP_CONNECT", "ACCOUNT_CONNECT_BEGIN", "ACCOUNT_CONNECT_SUCCESS" },
		{ "ACCOUNT_HANDSHAKE", "ACCOUNT_HANDSHAKE_BEGIN", "ACCOUNT_HANDSHAKE_END" },
		{ "ACCOUNT_AUTH_WAIT", "ACCOUNT_LOGIN_PACKET_SENT", "ACCOUNT_AUTH_SUCCESS" },
		{ "MAIN_TCP_CONNECT_AND_HANDSHAKE", "MAIN_CONNECT_BEGIN", "MAIN_HANDSHAKE_PHASE" },
		{ "LOGIN_SERVER_WAIT", "MAIN_LOGIN_PACKET_SENT", "LOGIN_SUCCESS_PACKET" },
		{ "PHASE_SELECT_TO_SET_SELECT_END", "PHASE_SELECT_RECEIVED", "SET_SELECT_PHASE_END" },
		{ "PHASE_SELECT_TO_CHARACTER_DATA", "PHASE_SELECT_RECEIVED", "SELECT_CHARACTER_DATA_READY" },
		{ "BUILD_PROCESS_CRC", "BUILD_PROCESS_CRC_BEGIN", "BUILD_PROCESS_CRC_END" },
		{ "DOWNLOAD_MARK_START", "DOWNLOAD_MARK_BEGIN", "DOWNLOAD_MARK_END" },
		{ "PHASE_CURTAIN_FADE_OUT", "CURTAIN_FADE_OUT_BEGIN", "CURTAIN_FADE_OUT_END" },
		{ "SELECT_WINDOW_OPEN", "SELECT_OPEN_BEGIN", "SELECT_OPEN_END" },
		{ "SELECT_LOAD_BOARD_DIALOG", "SELECT_LOAD_BOARD_BEGIN", "SELECT_LOAD_BOARD_END" },
		{ "SELECT_LOAD_QUESTION_DIALOG", "SELECT_LOAD_QUESTION_BEGIN", "SELECT_LOAD_QUESTION_END" },
		{ "SELECT_LOAD_GAME_DATA_INIT", "SELECT_LOAD_GAME_DATA_BEGIN", "SELECT_LOAD_GAME_DATA_END" },
		{ "SELECT_INIT_CHARACTER_BOARD", "SELECT_INIT_BOARD_BEGIN", "SELECT_INIT_BOARD_END" },
		{ "SELECT_REFRESH", "SELECT_REFRESH_BEGIN", "SELECT_REFRESH_END" },
		{ "PHASE_CURTAIN_FADE_IN", "CURTAIN_FADE_IN_BEGIN", "CURTAIN_FADE_IN_END" },
		{ "CLICK_TO_FIRST_CONTENT_FRAME", "LOGIN_CLICK_CONNECT", "SELECT_FIRST_CONTENT_PRESENTED" },
		{ "CLICK_TO_FIRST_INTERACTIVE_FRAME", "LOGIN_CLICK_CONNECT", "SELECT_FIRST_INTERACTIVE_PRESENTED" },
		{ "SELECT_TO_GAME_CONNECT", "SELECT_GAME_START_REQUEST", "SELECT_GAME_CONNECT_BEGIN" },
		{ "SELECT_TO_HANDSHAKE_PHASE", "SELECT_GAME_START_REQUEST", "MAIN_HANDSHAKE_PHASE" },
		{ "GAME_HANDSHAKE", "MAIN_HANDSHAKE_BEGIN", "MAIN_HANDSHAKE_END" },
		{ "SELECT_TO_LOADING_PHASE", "SELECT_GAME_START_REQUEST", "SELECT_GAME_LOADING_PHASE_RECEIVED" },
		{ "LOADING_WINDOW_OPEN", "SELECT_GAME_LOADING_WINDOW_BEGIN", "SELECT_GAME_LOADING_WINDOW_END" },
		{ "SELECT_TO_GAME_PHASE", "SELECT_GAME_START_REQUEST", "SELECT_GAME_GAME_PHASE_RECEIVED" },
		{ "GAME_MODULE_IMPORT", "SELECT_GAME_GAME_MODULE_IMPORT_BEGIN", "SELECT_GAME_GAME_MODULE_IMPORT_END" },
		{ "GAME_WINDOW_CONSTRUCTION", "SELECT_GAME_GAME_WINDOW_CONSTRUCT_BEGIN", "SELECT_GAME_GAME_WINDOW_CONSTRUCT_END" },
		{ "GAME_INTERFACE_CONSTRUCTION", "GAME_INTERFACE_CONSTRUCT_BEGIN", "GAME_INTERFACE_CONSTRUCT_END" },
		{ "GAME_INTERFACE_MAKE", "GAME_INTERFACE_MAKE_BEGIN", "GAME_INTERFACE_MAKE_END" },
		{ "GAME_INTERFACE_SHOW_DEFAULT", "GAME_INTERFACE_SHOW_DEFAULT_BEGIN", "GAME_INTERFACE_SHOW_DEFAULT_END" },
		{ "INTERFACE_MAKE_CORE", "INTERFACE_MAKE_CORE_BEGIN", "INTERFACE_MAKE_CORE_END" },
		{ "INTERFACE_MAKE_WINDOWS", "INTERFACE_MAKE_WINDOWS_BEGIN", "INTERFACE_MAKE_WINDOWS_END" },
		{ "INTERFACE_MAKE_DIALOGS", "INTERFACE_MAKE_DIALOGS_BEGIN", "INTERFACE_MAKE_DIALOGS_END" },
		{ "INTERFACE_MAKE_PRIMARY", "INTERFACE_MAKE_PRIMARY_BEGIN", "INTERFACE_MAKE_PRIMARY_END" },
		{ "INTERFACE_MAKE_OPTIONAL", "INTERFACE_MAKE_OPTIONAL_BEGIN", "INTERFACE_MAKE_OPTIONAL_END" },
		{ "DIALOG_EXCHANGE_TOTAL", "DIALOG_EXCHANGE_BEGIN", "DIALOG_EXCHANGE_END" },
		{ "DIALOG_EXCHANGE_CONSTRUCTOR", "DIALOG_EXCHANGE_BEGIN", "DIALOG_EXCHANGE_CTOR_END" },
		{ "DIALOG_EXCHANGE_LOAD", "DIALOG_EXCHANGE_LOAD_BEGIN", "DIALOG_EXCHANGE_LOAD_END" },
		{ "DIALOG_POINT_RESET_TOTAL", "DIALOG_POINT_RESET_BEGIN", "DIALOG_POINT_RESET_END" },
		{ "DIALOG_POINT_RESET_CONSTRUCTOR", "DIALOG_POINT_RESET_BEGIN", "DIALOG_POINT_RESET_CTOR_END" },
		{ "DIALOG_POINT_RESET_LOAD", "DIALOG_POINT_RESET_LOAD_BEGIN", "DIALOG_POINT_RESET_LOAD_END" },
		{ "DIALOG_SHOP_TOTAL", "DIALOG_SHOP_BEGIN", "DIALOG_SHOP_END" },
		{ "DIALOG_SHOP_CONSTRUCTOR", "DIALOG_SHOP_BEGIN", "DIALOG_SHOP_CTOR_END" },
		{ "DIALOG_SHOP_LOAD", "DIALOG_SHOP_LOAD_BEGIN", "DIALOG_SHOP_LOAD_END" },
		{ "DIALOG_OFFLINE_SHOP", "DIALOG_OFFLINE_SHOP_BEGIN", "DIALOG_OFFLINE_SHOP_END" },
		{ "DIALOG_OFFLINE_BUILDER", "DIALOG_OFFLINE_BUILDER_BEGIN", "DIALOG_OFFLINE_BUILDER_END" },
		{ "DIALOG_RESTART_TOTAL", "DIALOG_RESTART_BEGIN", "DIALOG_RESTART_END" },
		{ "DIALOG_RESTART_CONSTRUCTOR", "DIALOG_RESTART_BEGIN", "DIALOG_RESTART_CTOR_END" },
		{ "DIALOG_RESTART_LOAD", "DIALOG_RESTART_LOAD_BEGIN", "DIALOG_RESTART_LOAD_END" },
		{ "DIALOG_SYSTEM_TOTAL", "DIALOG_SYSTEM_BEGIN", "DIALOG_SYSTEM_END" },
		{ "DIALOG_SYSTEM_CONSTRUCTOR", "DIALOG_SYSTEM_BEGIN", "DIALOG_SYSTEM_CTOR_END" },
		{ "DIALOG_SYSTEM_LOAD", "DIALOG_SYSTEM_LOAD_BEGIN", "DIALOG_SYSTEM_LOAD_END" },
		{ "DIALOG_PASSWORD", "DIALOG_PASSWORD_BEGIN", "DIALOG_PASSWORD_END" },
		{ "DIALOG_TOOLTIPS", "DIALOG_TOOLTIPS_BEGIN", "DIALOG_TOOLTIPS_END" },
		{ "DIALOG_PRIVATE_SHOP_BUILDER", "DIALOG_PRIVATE_SHOP_BUILDER_BEGIN", "DIALOG_PRIVATE_SHOP_BUILDER_END" },
		{ "DIALOG_REFINE", "DIALOG_REFINE_BEGIN", "DIALOG_REFINE_END" },
		{ "DIALOG_PROMO", "DIALOG_PROMO_BEGIN", "DIALOG_PROMO_END" },
		{ "DIALOG_ITEMSHOP", "DIALOG_ITEMSHOP_BEGIN", "DIALOG_ITEMSHOP_END" },
		{ "PRIMARY_CURTAIN", "PRIMARY_CURTAIN_BEGIN", "PRIMARY_CURTAIN_END" },
		{ "PRIMARY_TASKBAR", "PRIMARY_TASKBAR_BEGIN", "PRIMARY_TASKBAR_END" },
		{ "PRIMARY_GAME_BUTTON", "PRIMARY_GAME_BUTTON_BEGIN", "PRIMARY_GAME_BUTTON_END" },
		{ "PRIMARY_BENCHMARK", "PRIMARY_BENCHMARK_BEGIN", "PRIMARY_BENCHMARK_END" },
		{ "OPTIONAL_HELP", "OPTIONAL_HELP_BEGIN", "OPTIONAL_HELP_END" },
		{ "OPTIONAL_TIP_BOARD", "OPTIONAL_TIP_BOARD_BEGIN", "OPTIONAL_TIP_BOARD_END" },
		{ "OPTIONAL_WEB_IMPORT", "OPTIONAL_WEB_IMPORT_BEGIN", "OPTIONAL_WEB_IMPORT_END" },
		{ "OPTIONAL_WEB_CREATE", "OPTIONAL_WEB_CREATE_BEGIN", "OPTIONAL_WEB_CREATE_END" },
		{ "OPTIONAL_CUBE", "OPTIONAL_CUBE_BEGIN", "OPTIONAL_CUBE_END" },
		{ "OPTIONAL_CUBE_RESULT", "OPTIONAL_CUBE_RESULT_BEGIN", "OPTIONAL_CUBE_RESULT_END" },
		{ "OPTIONAL_PLAYER_STATS", "OPTIONAL_PLAYER_STATS_BEGIN", "OPTIONAL_PLAYER_STATS_END" },
		{ "OPTIONAL_CRAFTING", "OPTIONAL_CRAFTING_BEGIN", "OPTIONAL_CRAFTING_END" },
		{ "OPTIONAL_ACCE", "OPTIONAL_ACCE_BEGIN", "OPTIONAL_ACCE_END" },
		{ "LOCATION_SCRIPT_LOAD", "LOCATION_LAYOUT_LOAD_BEGIN", "LOCATION_LAYOUT_LOAD_END" },
		{ "LOCATION_SAVE_DIALOG", "LOCATION_SAVE_DIALOG_BEGIN", "LOCATION_SAVE_DIALOG_END" },
		{ "LOCATION_BIND", "LOCATION_BIND_BEGIN", "LOCATION_BIND_END" },
		{ "LOCATION_REFRESH", "LOCATION_REFRESH_BEGIN", "LOCATION_REFRESH_END" },
		{ "INTERFACE_WIREUP", "INTERFACE_WIREUP_BEGIN", "INTERFACE_WIREUP_END" },
		{ "WINDOW_CHARACTER", "INTERFACE_WINDOW_CHARACTER_BEGIN", "INTERFACE_WINDOW_CHARACTER_END" },
		{ "WINDOW_INVENTORY", "INTERFACE_WINDOW_INVENTORY_BEGIN", "INTERFACE_WINDOW_INVENTORY_END" },
		{ "WINDOW_DRAGON_SOUL", "INTERFACE_WINDOW_DRAGON_SOUL_BEGIN", "INTERFACE_WINDOW_DRAGON_SOUL_END" },
		{ "WINDOW_MINIMAP", "INTERFACE_WINDOW_MINIMAP_BEGIN", "INTERFACE_WINDOW_MINIMAP_END" },
		{ "WINDOW_SAFEBOX", "INTERFACE_WINDOW_SAFEBOX_BEGIN", "INTERFACE_WINDOW_SAFEBOX_END" },
		{ "WINDOW_MALL", "INTERFACE_WINDOW_MALL_BEGIN", "INTERFACE_WINDOW_MALL_END" },
		{ "WINDOW_OFFLINE_ADMIN", "INTERFACE_WINDOW_OFFLINE_ADMIN_BEGIN", "INTERFACE_WINDOW_OFFLINE_ADMIN_END" },
		{ "WINDOW_CHAT_LOG", "INTERFACE_WINDOW_CHAT_LOG_BEGIN", "INTERFACE_WINDOW_CHAT_LOG_END" },
		{ "WINDOW_SKILLBOOK", "INTERFACE_WINDOW_SKILLBOOK_BEGIN", "INTERFACE_WINDOW_SKILLBOOK_END" },
		{ "WINDOW_FORTUNE", "INTERFACE_WINDOW_FORTUNE_BEGIN", "INTERFACE_WINDOW_FORTUNE_END" },
		{ "WINDOW_SWITCHBOT", "INTERFACE_WINDOW_SWITCHBOT_BEGIN", "INTERFACE_WINDOW_SWITCHBOT_END" },
		{ "WINDOW_TRASH", "INTERFACE_WINDOW_TRASH_BEGIN", "INTERFACE_WINDOW_TRASH_END" },
		{ "WINDOW_MOVE_CHANNEL", "INTERFACE_WINDOW_MOVE_CHANNEL_BEGIN", "INTERFACE_WINDOW_MOVE_CHANNEL_END" },
		{ "WINDOW_WON_EXCHANGE", "INTERFACE_WINDOW_WON_EXCHANGE_BEGIN", "INTERFACE_WINDOW_WON_EXCHANGE_END" },
		{ "WINDOW_SAVED_LOCATIONS", "INTERFACE_WINDOW_SAVED_LOCATIONS_BEGIN", "INTERFACE_WINDOW_SAVED_LOCATIONS_END" },
		{ "WINDOW_LOCATION", "INTERFACE_WINDOW_LOCATION_BEGIN", "INTERFACE_WINDOW_LOCATION_END" },
		{ "WINDOW_TELEPORT", "INTERFACE_WINDOW_TELEPORT_BEGIN", "INTERFACE_WINDOW_TELEPORT_END" },
		{ "WINDOW_WEEKLY_RANK", "INTERFACE_WINDOW_WEEKLY_RANK_BEGIN", "INTERFACE_WINDOW_WEEKLY_RANK_END" },
		{ "WINDOW_LOTTERY", "INTERFACE_WINDOW_LOTTERY_BEGIN", "INTERFACE_WINDOW_LOTTERY_END" },
		{ "WINDOW_SOUL_STONE_EXCHANGE", "INTERFACE_WINDOW_SOUL_STONE_EXCHANGE_BEGIN", "INTERFACE_WINDOW_SOUL_STONE_EXCHANGE_END" },
		{ "SELECT_TO_FIRST_GAME_FRAME", "SELECT_GAME_START_REQUEST", "GAME_FIRST_INTERACTIVE_PRESENTED" },
	};

	FILE* fp = fopen("login_flow_perf.log", "a");
	if (!fp)
	{
		ms_bActive = false;
		ms_bSelectToGame = false;
		ms_iFirstFrameType = FIRST_FRAME_NONE;
		return;
	}

	SYSTEMTIME kLocalTime;
	GetLocalTime(&kLocalTime);

	fprintf(fp, "============================================================\n");
	if (ms_bSelectToGame)
	{
		fprintf(fp, "SELECT TO GAME attempt=%u type=%s status=%s time=%04u-%02u-%02u %02u:%02u:%02u.%03u\n",
			ms_dwSelectToGameAttemptCount,
			1 == ms_dwSelectToGameAttemptCount ? "COLD" : "WARM",
			c_szStatus ? c_szStatus : "UNKNOWN",
			kLocalTime.wYear, kLocalTime.wMonth, kLocalTime.wDay,
			kLocalTime.wHour, kLocalTime.wMinute, kLocalTime.wSecond, kLocalTime.wMilliseconds);
	}
	else
	{
		fprintf(fp, "LOGIN FLOW attempt=%u type=%s status=%s time=%04u-%02u-%02u %02u:%02u:%02u.%03u\n",
			ms_dwAttemptCount,
			1 == ms_dwAttemptCount ? "COLD" : "WARM",
			c_szStatus ? c_szStatus : "UNKNOWN",
			kLocalTime.wYear, kLocalTime.wMonth, kLocalTime.wDay,
			kLocalTime.wHour, kLocalTime.wMinute, kLocalTime.wSecond, kLocalTime.wMilliseconds);
	}

	fprintf(fp, "\nEVENTS\n");
	for (int i = 0; i < ms_iEventCount; ++i)
	{
		const double fFromStart = __CounterToMilliseconds(ms_aEvent[i].llCounter - ms_llStartCounter);
		const double fFromPrevious = i > 0
			? __CounterToMilliseconds(ms_aEvent[i].llCounter - ms_aEvent[i - 1].llCounter)
			: fFromStart;
		fprintf(fp, "%8.3f ms  +%8.3f ms  %s\n", fFromStart, fFromPrevious, ms_aEvent[i].szName);
	}

	fprintf(fp, "\nSPANS\n");
	for (int i = 0; i < int(sizeof(c_aSpan) / sizeof(c_aSpan[0])); ++i)
	{
		const int iBegin = __FindEvent(c_aSpan[i].c_szBegin);
		const int iEnd = __FindEvent(c_aSpan[i].c_szEnd, true);
		if (iBegin < 0 || iEnd < iBegin)
			continue;

		fprintf(fp, "%8.3f ms  %s\n",
			__CounterToMilliseconds(ms_aEvent[iEnd].llCounter - ms_aEvent[iBegin].llCounter),
			c_aSpan[i].c_szName);
	}

	if (ms_iMetricCount > 0)
	{
		fprintf(fp, "\nSTARTUP_AND_PRELOAD_METRICS\n");
		for (int i = 0; i < ms_iMetricCount; ++i)
		{
			switch (ms_aMetric[i].byUnit)
			{
				case METRIC_UNIT_COUNT:
					fprintf(fp, "%.0f  %s\n", ms_aMetric[i].fValue, ms_aMetric[i].szName);
					break;
				case METRIC_UNIT_MICROSECONDS:
					fprintf(fp, "%.0f us  %s\n", ms_aMetric[i].fValue, ms_aMetric[i].szName);
					break;
				default:
					fprintf(fp, "%8.3f ms  %s\n", ms_aMetric[i].fValue, ms_aMetric[i].szName);
					break;
			}
		}
	}

	fprintf(fp, "\n");
	fclose(fp);

	ms_bActive = false;
	ms_bSelectToGame = false;
	ms_iFirstFrameType = FIRST_FRAME_NONE;
}

#endif
