#pragma once

#ifdef ENABLE_LOGIN_FLOW_PROFILING

class CLoginFlowProfiler
{
	public:
		enum
		{
			FIRST_FRAME_NONE,
			FIRST_FRAME_SELECT_CONTENT,
			FIRST_FRAME_SELECT_INTERACTIVE,
			FIRST_FRAME_GAME_INTERACTIVE,
			EVENT_MAX_NUM = 192,
			METRIC_MAX_NUM = 48,
		};

		static void Start();
		static bool StartSelectToGame();
		static void Mark(const char* c_szName);
		static void MarkFmt(const char* c_szFormat, ...);
		static void Abort(const char* c_szReason);
		static void ArmFirstFrame(int iFirstFrameType);
		static void OnFramePresented();
		static bool IsSelectToGameActive();
		static bool IsActive();

		static LONGLONG GetCounter();
		static double GetElapsedMilliseconds(LONGLONG llStartCounter);
		static void SetMetric(const char* c_szName, double fMilliseconds);
		static void SetCountMetric(const char* c_szName, unsigned __int64 ullValue);
		static void SetMicrosecondMetric(const char* c_szName, unsigned __int64 ullValue);

	private:
		struct TEvent
		{
			char szName[96];
			LONGLONG llCounter;
		};

		enum
		{
			METRIC_UNIT_MILLISECONDS,
			METRIC_UNIT_COUNT,
			METRIC_UNIT_MICROSECONDS
		};

		struct TMetric
		{
			char szName[96];
			double fValue;
			BYTE byUnit;
		};

		static void __SetMetric(const char* c_szName, double fValue, BYTE byUnit);
		static void __InitializeFrequency();
		static void __WriteReport(const char* c_szStatus);
		static double __CounterToMilliseconds(LONGLONG llCounter);
		static int __FindEvent(const char* c_szName, bool bFindLast = false);

		static bool ms_bActive;
		static bool ms_bSelectToGame;
		static int ms_iFirstFrameType;
		static DWORD ms_dwAttemptCount;
		static DWORD ms_dwSelectToGameAttemptCount;
		static LONGLONG ms_llFrequency;
		static LONGLONG ms_llStartCounter;
		static TEvent ms_aEvent[EVENT_MAX_NUM];
		static int ms_iEventCount;
		static TMetric ms_aMetric[METRIC_MAX_NUM];
		static int ms_iMetricCount;
};

#define LOGIN_FLOW_MARK(name) CLoginFlowProfiler::Mark(name)

#else

#define LOGIN_FLOW_MARK(name) ((void)0)

#endif
