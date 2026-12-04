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
		static void Abort(const char* c_szReason);
		static void ArmFirstFrame(int iFirstFrameType);
		static void OnFramePresented();
		static bool IsSelectToGameActive();

		static LONGLONG GetCounter();
		static double GetElapsedMilliseconds(LONGLONG llStartCounter);
		static void SetMetric(const char* c_szName, double fMilliseconds);

	private:
		struct TEvent
		{
			char szName[96];
			LONGLONG llCounter;
		};

		struct TMetric
		{
			char szName[96];
			double fMilliseconds;
		};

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
