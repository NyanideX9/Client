//
// StepTimer.h - high precision elapsed-time timer with optional frame limiting.
//

#pragma once

#ifndef STEPTIMER_FPS_LIMIT
#define STEPTIMER_FPS_LIMIT 120
#endif

#include <cmath>
#include <cstdint>
#include <exception>
#include <profileapi.h>
#include <synchapi.h>
#include "Singleton.h"

namespace DX
{
	class StepTimer : public CSingleton<StepTimer>
	{
	public:
		StepTimer() noexcept(false) :
			m_elapsedTicks(0),
			m_totalTicks(0),
			m_leftOverTicks(0),
			m_frameCount(0),
			m_framesPerSecond(0),
			m_framesThisSecond(0),
			m_qpcSecondCounter(0),
			m_isFixedTimeStep(false),
			m_targetElapsedTicks(TicksPerSecond / 60),
			m_targetFPS(STEPTIMER_FPS_LIMIT),
			m_frameLimitEnabled(true)
		{
			if (!QueryPerformanceFrequency(&m_qpcFrequency))
				throw std::exception("QueryPerformanceFrequency");

			if (!QueryPerformanceCounter(&m_qpcLastTime))
				throw std::exception("QueryPerformanceCounter");

			m_qpcMaxDelta = static_cast<uint64_t>(m_qpcFrequency.QuadPart / 10);
			m_qpcFrameStart = m_qpcLastTime;
			m_qpcTargetFrameTime = m_qpcFrequency.QuadPart / m_targetFPS;
		}

		uint64_t GetElapsedTicks() const noexcept { return m_elapsedTicks; }
		double GetElapsedSeconds() const noexcept { return TicksToSeconds(m_elapsedTicks); }
		double GetElapsedMillieSeconds() const noexcept { return TicksToMillieSeconds(m_elapsedTicks); }

		uint64_t GetTotalTicks() const noexcept { return m_totalTicks; }
		double GetTotalSeconds() const noexcept { return TicksToSeconds(m_totalTicks); }
		double GetTotalMillieSeconds() const noexcept { return TicksToMillieSeconds(m_totalTicks); }

		uint32_t GetFrameCount() const noexcept { return m_frameCount; }
		uint32_t GetFramesPerSecond() const noexcept { return m_framesPerSecond; }
		uint32_t GetFramesThisSecond() const noexcept { return m_framesThisSecond; }

		void SetFixedTimeStep(bool isFixedTimestep) noexcept { m_isFixedTimeStep = isFixedTimestep; }
		void SetTargetElapsedTicks(uint64_t targetElapsed) noexcept { m_targetElapsedTicks = targetElapsed; }
		void SetTargetElapsedSeconds(double targetElapsed) noexcept { m_targetElapsedTicks = SecondsToTicks(targetElapsed); }

		static const uint64_t TicksPerSecond = 10000000;
		static const uint64_t TicksPerMillieSecond = 10000;

		static constexpr double TicksToSeconds(uint64_t ticks) noexcept { return static_cast<double>(ticks) / TicksPerSecond; }
		static constexpr uint64_t SecondsToTicks(double seconds) noexcept { return static_cast<uint64_t>(seconds * TicksPerSecond); }
		static constexpr double TicksToMillieSeconds(uint64_t ticks) noexcept { return static_cast<double>(ticks) / TicksPerMillieSecond; }
		static constexpr uint64_t MillieSecondsToTicks(double milliseconds) noexcept { return static_cast<uint64_t>(milliseconds * TicksPerMillieSecond); }

		void ResetElapsedTime()
		{
			if (!QueryPerformanceCounter(&m_qpcLastTime))
				throw std::exception("QueryPerformanceCounter");

			m_leftOverTicks = 0;
			m_framesPerSecond = 0;
			m_framesThisSecond = 0;
			m_qpcSecondCounter = 0;
			m_qpcFrameStart = m_qpcLastTime;
		}

		void SetTargetFPS(uint32_t fps) noexcept
		{
			m_targetFPS = fps;
			if (fps > 0)
			{
				m_qpcTargetFrameTime = m_qpcFrequency.QuadPart / fps;
				m_frameLimitEnabled = true;
			}
			else
			{
				m_frameLimitEnabled = false;
			}
		}

		uint32_t GetTargetFPS() const noexcept { return m_targetFPS; }
		bool IsFrameLimitEnabled() const noexcept { return m_frameLimitEnabled; }

		void WaitForNextFrame()
		{
			if (!m_frameLimitEnabled || m_targetFPS == 0)
				return;

			LARGE_INTEGER currentTime;
			QueryPerformanceCounter(&currentTime);

			int64_t elapsed = currentTime.QuadPart - m_qpcFrameStart.QuadPart;
			int64_t remaining = static_cast<int64_t>(m_qpcTargetFrameTime) - elapsed;

			if (remaining > 0)
			{
				int64_t remainingMs = (remaining * 1000) / m_qpcFrequency.QuadPart;

				if (remainingMs > 2)
					Sleep(static_cast<DWORD>(remainingMs - 2));

				do
				{
					QueryPerformanceCounter(&currentTime);
					elapsed = currentTime.QuadPart - m_qpcFrameStart.QuadPart;
				} while (elapsed < static_cast<int64_t>(m_qpcTargetFrameTime));
			}

			QueryPerformanceCounter(&m_qpcFrameStart);
		}

		template<typename TUpdate>
		void Tick(const TUpdate& update)
		{
			LARGE_INTEGER currentTime;

			if (!QueryPerformanceCounter(&currentTime))
				throw std::exception("QueryPerformanceCounter");

			uint64_t timeDelta = static_cast<uint64_t>(currentTime.QuadPart - m_qpcLastTime.QuadPart);

			m_qpcLastTime = currentTime;
			m_qpcSecondCounter += timeDelta;

			if (timeDelta > m_qpcMaxDelta)
				timeDelta = m_qpcMaxDelta;

			timeDelta *= TicksPerSecond;
			timeDelta /= static_cast<uint64_t>(m_qpcFrequency.QuadPart);

			uint32_t lastFrameCount = m_frameCount;

			if (m_isFixedTimeStep)
			{
				if (static_cast<uint64_t>(std::abs(static_cast<int64_t>(timeDelta - m_targetElapsedTicks))) < TicksPerSecond / 4000)
					timeDelta = m_targetElapsedTicks;

				m_leftOverTicks += timeDelta;

				while (m_leftOverTicks >= m_targetElapsedTicks)
				{
					m_elapsedTicks = m_targetElapsedTicks;
					m_totalTicks += m_targetElapsedTicks;
					m_leftOverTicks -= m_targetElapsedTicks;
					m_frameCount++;

					update();
				}
			}
			else
			{
				m_elapsedTicks = timeDelta;
				m_totalTicks += timeDelta;
				m_leftOverTicks = 0;
				m_frameCount++;

				update();
			}

			if (m_frameCount != lastFrameCount)
				m_framesThisSecond++;

			if (m_qpcSecondCounter >= static_cast<uint64_t>(m_qpcFrequency.QuadPart))
			{
				m_framesPerSecond = m_framesThisSecond;
				m_framesThisSecond = 0;
				m_qpcSecondCounter %= static_cast<uint64_t>(m_qpcFrequency.QuadPart);
			}
		}

	private:
		LARGE_INTEGER m_qpcFrequency;
		LARGE_INTEGER m_qpcLastTime;
		uint64_t m_qpcMaxDelta;

		uint64_t m_elapsedTicks;
		uint64_t m_totalTicks;
		uint64_t m_leftOverTicks;

		uint32_t m_frameCount;
		uint32_t m_framesPerSecond;
		uint32_t m_framesThisSecond;
		uint64_t m_qpcSecondCounter;

		bool m_isFixedTimeStep;
		uint64_t m_targetElapsedTicks;

		uint32_t m_targetFPS;
		bool m_frameLimitEnabled;
		LARGE_INTEGER m_qpcFrameStart;
		uint64_t m_qpcTargetFrameTime;
	};
}
