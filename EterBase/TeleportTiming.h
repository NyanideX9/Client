#pragma once

#ifdef TELEMETRIA_TELEPORT

#include "Timer.h"

#include <string>
#include <vector>

namespace TeleportTiming
{
	struct SMark
	{
		std::string stName;
		DWORD dwTime;
	};

	struct STimeline
	{
		bool bActive;
		bool bWaitFirstFrame;
		DWORD dwStart;
		std::string stKind;
		std::string stFromMap;
		std::string stToMap;
		std::vector<SMark> vecMarks;
		DWORD dwTerrainMs;
		DWORD dwAreaMs;
		DWORD dwMapSectorCount;

		STimeline() :
			bActive(false),
			bWaitFirstFrame(false),
			dwStart(0),
			dwTerrainMs(0),
			dwAreaMs(0),
			dwMapSectorCount(0)
		{
		}
	};

	inline STimeline& Get()
	{
		static STimeline s_timeline;
		return s_timeline;
	}

	inline bool IsActive()
	{
		return Get().bActive;
	}

	inline void Begin(const char* c_szKind, const char* c_szFromMap)
	{
		STimeline& rkTimeline = Get();
		rkTimeline.bActive = true;
		rkTimeline.bWaitFirstFrame = false;
		rkTimeline.dwStart = ELTimer_GetMSec();
		rkTimeline.stKind = c_szKind ? c_szKind : "";
		rkTimeline.stFromMap = c_szFromMap ? c_szFromMap : "";
		rkTimeline.stToMap.clear();
		rkTimeline.vecMarks.clear();
		rkTimeline.dwTerrainMs = 0;
		rkTimeline.dwAreaMs = 0;
		rkTimeline.dwMapSectorCount = 0;
	}

	inline void Mark(const char* c_szName)
	{
		STimeline& rkTimeline = Get();
		if (!rkTimeline.bActive || rkTimeline.vecMarks.size() >= 128)
			return;

		SMark kMark;
		kMark.stName = c_szName ? c_szName : "";
		kMark.dwTime = ELTimer_GetMSec();
		rkTimeline.vecMarks.push_back(kMark);
	}

	inline void SetToMap(const char* c_szMapName)
	{
		STimeline& rkTimeline = Get();
		if (!rkTimeline.bActive)
			return;

		rkTimeline.stToMap = c_szMapName ? c_szMapName : "";
	}

	inline void AddMapSector(DWORD dwTerrainMs, DWORD dwAreaMs)
	{
		STimeline& rkTimeline = Get();
		if (!rkTimeline.bActive)
			return;

		rkTimeline.dwTerrainMs += dwTerrainMs;
		rkTimeline.dwAreaMs += dwAreaMs;
		++rkTimeline.dwMapSectorCount;
	}

	inline void End()
	{
		STimeline& rkTimeline = Get();
		rkTimeline.bActive = false;
		rkTimeline.bWaitFirstFrame = false;
		rkTimeline.dwStart = 0;
		rkTimeline.stKind.clear();
		rkTimeline.stFromMap.clear();
		rkTimeline.stToMap.clear();
		rkTimeline.vecMarks.clear();
		rkTimeline.dwTerrainMs = 0;
		rkTimeline.dwAreaMs = 0;
		rkTimeline.dwMapSectorCount = 0;
	}
}

#endif
