#include "StdAfx.h"
#include "FrameController.h"

void CFrameController::Update(float fElapsedTime)
{
#ifdef ENABLE_EFFECT_UPDATE_OPTIMIZATION
	if (!m_isActive)
		return;

	if (fElapsedTime <= 0.0f)
		return;

	if (m_fFrameTime <= 0.0f || m_dwMaxFrame == 0)
	{
		m_iLoopCount = 1;
		m_dwcurFrame = 0;
		m_fLastFrameTime = 0.0f;
		m_isActive = FALSE;
		return;
	}

	m_fLastFrameTime -= fElapsedTime;

	if (m_fLastFrameTime >= 0.0f)
		return;

	double dAdvanceFrame = double(-m_fLastFrameTime) / double(m_fFrameTime);
	DWORD dwAdvanceFrame;

	if (!(dAdvanceFrame >= 0.0))
	{
		m_fLastFrameTime = m_fFrameTime;
		return;
	}

	if (dAdvanceFrame >= 4294967295.0)
	{
		dwAdvanceFrame = 0xffffffff;
		m_fLastFrameTime = 0.0f;
	}
	else
	{
		dwAdvanceFrame = DWORD(dAdvanceFrame);

		double dLastFrameTime = double(m_fLastFrameTime) + double(m_fFrameTime) * double(dwAdvanceFrame);
		if (dLastFrameTime < 0.0)
		{
			dLastFrameTime += double(m_fFrameTime);
			++dwAdvanceFrame;
		}

		m_fLastFrameTime = float(dLastFrameTime);
	}

	if (dwAdvanceFrame == 0)
		return;

	if (m_dwcurFrame >= m_dwMaxFrame)
		m_dwcurFrame = 0;

	if (!m_isLoop)
	{
		if (dwAdvanceFrame >= m_dwMaxFrame - m_dwcurFrame)
		{
			m_iLoopCount = 1;
			m_dwcurFrame = 0;
			m_isActive = FALSE;
			return;
		}

		m_dwcurFrame += dwAdvanceFrame;
		return;
	}

	DWORD dwLoopCount = dwAdvanceFrame / m_dwMaxFrame;
	DWORD dwFrame = dwAdvanceFrame % m_dwMaxFrame;

	if (dwFrame >= m_dwMaxFrame - m_dwcurFrame)
	{
		++dwLoopCount;
		m_dwcurFrame = dwFrame - (m_dwMaxFrame - m_dwcurFrame);
	}
	else
	{
		m_dwcurFrame += dwFrame;
	}

	if (m_iLoopCount > 0)
	{
		if (dwLoopCount >= DWORD(m_iLoopCount))
		{
			m_iLoopCount = 1;
			m_dwcurFrame = 0;
			m_isActive = FALSE;
			return;
		}

		m_iLoopCount -= dwLoopCount;
	}
	else
	{
		m_iLoopCount = 0;
	}
#else
	m_fLastFrameTime -= fElapsedTime;

	for (int i = 0; i < 20; ++i)
	{
		if (m_fLastFrameTime < 0.0f)
		{
			m_fLastFrameTime += m_fFrameTime;
			++m_dwcurFrame;

			if (m_dwcurFrame >= m_dwMaxFrame)
			{
				if (m_isLoop && --m_iLoopCount!=0)
				{
					if (m_iLoopCount<0)
						m_iLoopCount = 0;
					m_dwcurFrame = 0;
				}
				else
				{
					m_iLoopCount = 1;
					m_dwcurFrame = 0;
					m_isActive = FALSE;
					return;
				}
			}
		}
		else
		{
			break;
		}
	}
#endif
}

void CFrameController::SetCurrentFrame(DWORD dwFrame)
{
	m_dwcurFrame = dwFrame;
}

BYTE CFrameController::GetCurrentFrame()
{
	return m_dwcurFrame;
}

void CFrameController::SetMaxFrame(DWORD dwMaxFrame)
{
	m_dwMaxFrame = dwMaxFrame;
}
void CFrameController::SetFrameTime(float fTime)
{
	m_fFrameTime = fTime;
	m_fLastFrameTime = fTime;
}
void CFrameController::SetStartFrame(DWORD dwStartFrame)
{
	m_dwStartFrame = dwStartFrame;
}

void CFrameController::SetLoopFlag(BOOL bFlag)
{
	m_isLoop = bFlag;
}

void CFrameController::SetLoopCount(int iLoopCount)
{
	m_iLoopCount = iLoopCount;
}

void CFrameController::SetActive(BOOL bFlag)
{
	m_isActive = bFlag;
}

BOOL CFrameController::isActive(DWORD dwMainFrame)
{
	if (dwMainFrame < m_dwStartFrame)
		return FALSE;

	return m_isActive;
}

void CFrameController::Clear()
{
	m_isActive = TRUE;
	m_dwcurFrame = 0;
	m_fLastFrameTime = 0.0f;
	m_iLoopCount = 0;
}

CFrameController::CFrameController()
{
	m_isActive = TRUE;
	m_dwcurFrame = 0;
	m_fLastFrameTime = 0.0f;
	m_iLoopCount = 0;

	m_isLoop = FALSE;
	m_dwMaxFrame = 0;
	m_fFrameTime = 0.0f;
	m_dwStartFrame = 0;
}
CFrameController::~CFrameController()
{
}

