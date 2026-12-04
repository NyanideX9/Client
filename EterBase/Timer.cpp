#include "StdAfx.h"
#include "Timer.h"

#ifdef ENABLE_STEPTIMER_FPS
#include "StepTimer.h"
#endif

static LARGE_INTEGER gs_liTickCountPerSec;
static DWORD gs_dwBaseTime=0;
static DWORD gs_dwServerTime=0;
static DWORD gs_dwClientTime=0;
static DWORD gs_dwFrameTime=0;

#pragma comment(lib, "winmm.lib")

BOOL ELTimer_Init()
{
	gs_dwBaseTime = timeGetTime();
	return 1;
}

DWORD ELTimer_GetMSec()
{
	return timeGetTime() - gs_dwBaseTime;
}

#ifdef ENABLE_STEPTIMER_FPS
static DWORD ELTimer_GetStepMSec()
{
	if (DX::StepTimer::InstancePtr())
		return static_cast<DWORD>(DX::StepTimer::instance().GetTotalMillieSeconds());

	return ELTimer_GetMSec();
}
#endif

VOID	ELTimer_SetServerMSec(DWORD dwServerTime)
{
	if (0 != dwServerTime)
	{
		gs_dwServerTime = dwServerTime;
#ifdef ENABLE_STEPTIMER_FPS
		gs_dwClientTime = ELTimer_GetStepMSec();
#else
		gs_dwClientTime = CTimer::instance().GetCurrentMillisecond();
#endif
	}
}

DWORD	ELTimer_GetServerMSec()
{
#ifdef ENABLE_STEPTIMER_FPS
	return ELTimer_GetStepMSec() - gs_dwClientTime + gs_dwServerTime;
#else
	return CTimer::instance().GetCurrentMillisecond() - gs_dwClientTime + gs_dwServerTime;
#endif
}

DWORD	ELTimer_GetFrameMSec()
{
	return gs_dwFrameTime;
}

DWORD	ELTimer_GetServerFrameMSec()
{
	return ELTimer_GetFrameMSec() - gs_dwClientTime + gs_dwServerTime;
}

VOID	ELTimer_SetFrameMSec()
{
#ifdef ENABLE_STEPTIMER_FPS
	gs_dwFrameTime = ELTimer_GetStepMSec();
#else
	gs_dwFrameTime = ELTimer_GetMSec();
#endif
}

CTimer::CTimer()
{
	ELTimer_Init();

	if (this)
	{
		m_dwCurrentTime = 0;
		m_bUseRealTime = true;
		m_index = 0;

		m_dwElapsedTime = 0;

		m_fCurrentTime = 0.0f;
	}
}

CTimer::~CTimer()
{
}

void CTimer::SetBaseTime()
{
#ifdef ENABLE_STEPTIMER_FPS
	if (DX::StepTimer::InstancePtr())
		DX::StepTimer::instance().ResetElapsedTime();
#endif
	m_dwCurrentTime = 0;
}

void CTimer::Advance()
{
#ifdef ENABLE_STEPTIMER_FPS
	if (DX::StepTimer::InstancePtr())
	{
		DX::StepTimer::instance().Tick([]() {});
		m_dwElapsedTime = static_cast<DWORD>(DX::StepTimer::instance().GetElapsedMillieSeconds());
		m_dwCurrentTime = static_cast<DWORD>(DX::StepTimer::instance().GetTotalMillieSeconds());
		m_fCurrentTime = static_cast<float>(DX::StepTimer::instance().GetTotalSeconds());
		gs_dwFrameTime = m_dwCurrentTime;
		return;
	}
#endif

	if (!m_bUseRealTime)
	{
		++m_index;

		if (m_index == 1)
			m_index = -1;

		m_dwCurrentTime += 16 + (m_index & 1);
		m_fCurrentTime = m_dwCurrentTime / 1000.0f;
	}
	else
	{
		DWORD currentTime = ELTimer_GetMSec();

		if (m_dwCurrentTime == 0)
			m_dwCurrentTime = currentTime;

		m_dwElapsedTime = currentTime - m_dwCurrentTime;
		m_dwCurrentTime = currentTime;
	}
}

void CTimer::Adjust(int iTimeGap)
{
	m_dwCurrentTime += iTimeGap;
}

#ifdef ENABLE_STEPTIMER_FPS
void CTimer::SetStep(DWORD dwCurrent, DWORD dwElapsed)
{
	m_dwCurrentTime = dwCurrent;
	m_dwElapsedTime = dwElapsed;
	m_fCurrentTime = dwCurrent / 1000.0f;
	m_bUseRealTime = true;
}
#endif

float CTimer::GetCurrentSecond()
{
#ifdef ENABLE_STEPTIMER_FPS
	if (DX::StepTimer::InstancePtr())
		return static_cast<float>(DX::StepTimer::instance().GetTotalSeconds());
#endif

	if (m_bUseRealTime)
		return ELTimer_GetMSec() / 1000.0f;

	return m_fCurrentTime;
}

DWORD CTimer::GetCurrentMillisecond()
{
#ifdef ENABLE_STEPTIMER_FPS
	if (DX::StepTimer::InstancePtr())
		return static_cast<DWORD>(DX::StepTimer::instance().GetTotalMillieSeconds());
#endif

	if (m_bUseRealTime)
		return ELTimer_GetMSec();

	return m_dwCurrentTime;
}

float CTimer::GetElapsedSecond()
{
#ifdef ENABLE_STEPTIMER_FPS
	if (DX::StepTimer::InstancePtr())
		return static_cast<float>(DX::StepTimer::instance().GetElapsedSeconds());
#endif

	return GetElapsedMilliecond() / 1000.0f;
}

DWORD CTimer::GetElapsedMilliecond()
{
#ifdef ENABLE_STEPTIMER_FPS
	if (DX::StepTimer::InstancePtr())
		return static_cast<DWORD>(DX::StepTimer::instance().GetElapsedMillieSeconds());
#endif

	if (!m_bUseRealTime)
		return 16 + (m_index & 1);

	return m_dwElapsedTime;
}

void CTimer::UseCustomTime()
{
	m_bUseRealTime = false;
}
//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec
