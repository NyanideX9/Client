#pragma once

#ifdef ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
#include <windows.h>
#include <stdio.h>
#include <string.h>

namespace MapLoadingProfiler
{
	enum EMetric
	{
		METRIC_APP_PROCESS_WAIT,
		METRIC_NETWORK_PROCESS,
		METRIC_APP_PROCESS_AFTER_LOADDATA,
		METRIC_NETWORK_AFTER_LOADDATA,
		METRIC_MAIN_CHARACTER_HANDLER,
		METRIC_LOAD_DATA_CALLBACK,
		METRIC_NETWORK_WARP,
		METRIC_BACKGROUND_DESTROY,
		METRIC_BACKGROUND_CREATE,
		METRIC_BACKGROUND_WARP,
		METRIC_BACKGROUND_POST_LOADMAP,
		METRIC_MAP_MANAGER_LOADMAP,
		METRIC_MAP_PROPERTY_LOAD,
		METRIC_OUTDOOR_LOAD,
		METRIC_OUTDOOR_DESTROY,
		METRIC_OUTDOOR_SETTING,
		METRIC_TEXTURE_SET_LOAD,
		METRIC_OUTDOOR_DEVICE_SETUP,
		METRIC_OUTDOOR_INITIAL_UPDATE,
		METRIC_TERRAIN_SECTOR,
		METRIC_AREA_SECTOR,
		METRIC_AREA_PROPERTY_PARSE,
		METRIC_SETTING_PARSE,
		METRIC_AREA_DATA_PARSE,
		METRIC_AREA_AMBIENCE_PARSE,
		METRIC_OTHER_MAP_TEXT_PARSE,
		METRIC_MAP_TEXT_PACK_GET,
		METRIC_RAW_PACK_GET,
		METRIC_RAW_DATA_COPY_PARSE,
		METRIC_SECTOR_WINDOW_LOAD,
		METRIC_TERRAIN_PATCH_CALC,
		METRIC_SHADOW_TEXTURE_LOAD,
		METRIC_SHADOW_MAP_LOAD,
		METRIC_MINIMAP_TEXTURE_LOAD,
		METRIC_ENVIRONMENT_SETUP,
		METRIC_POST_WARP_UPDATE,
		METRIC_WARP_GET_HEIGHT,
		METRIC_WARP_CAMERA_SETUP,
		METRIC_WARP_CHARACTER_HEIGHTS,
		METRIC_BACKGROUND_PROPERTY_INITIALIZE,
		METRIC_BACKGROUND_PROPERTY_FILE_SCAN,
		METRIC_PROPERTY_PACK_OPEN,
		METRIC_PROPERTY_REGISTER_SCAN,
		METRIC_BACKGROUND_MAP_MANAGER_CREATE,
		METRIC_BACKGROUND_SNOW_CREATE,
		METRIC_SNOW_BLUR_TEXTURE_CREATE,
		METRIC_SNOW_GEOMETRY_CREATE,
		METRIC_SNOW_IMAGE_RESOURCE,
		METRIC_UPDATE_MAP,
		METRIC_UPDATE_AMBIENCE,
		METRIC_UPDATE_SNOW,
		METRIC_UPDATE_PORTALS,
		METRIC_UPDATE_TARGET_EFFECTS,
		METRIC_UPDATE_SPEEDTREE,
		METRIC_UPDATE_GARBAGE,
		METRIC_UPDATE_TERRAIN,
		METRIC_UPDATE_AREAS,
		METRIC_UPDATE_SKY,
		METRIC_UPDATE_HEIGHT_CACHE,
		METRIC_AREA_INSTANCE_UPDATE,
		METRIC_AREA_INSTANCE_SCAN,
		METRIC_AREA_INSTANCE_CREATE,
		METRIC_UPDATE_CHARACTER_HEIGHTS,
		METRIC_AREA_ANIMATION_UPDATE,
		METRIC_AREA_EFFECT_UPDATE,
		METRIC_PROPERTY_STATE_FINGERPRINT,
		METRIC_COUNT
	};

	struct SMetric
	{
		unsigned __int64 ullTotalTicks;
		unsigned __int64 ullMaxTicks;
		unsigned __int64 ullBytes;
		DWORD dwCalls;
	};

	struct SMark
	{
		char szName[48];
		unsigned __int64 ullTicks;
	};

	struct SPropertyStats
	{
		DWORD dwRegisterAttempts;
		DWORD dwFilteredFiles;
		DWORD dwYprtHeaders;
		DWORD dwValidRecords;
		DWORD dwInvalidRecords;
		DWORD dwGetFailures;
		DWORD dwCrcReplacements;
		DWORD dwFinalCount;
		DWORD dwReservedCount;
		bool bFingerprintValid;
		unsigned __int64 ullGetValidTicks;
		unsigned __int64 ullGetInvalidTicks;
		unsigned __int64 ullParseValidTicks;
		unsigned __int64 ullParseInvalidTicks;
		unsigned __int64 ullObjectAllocationTicks;
		unsigned __int64 ullCrcInsertTicks;
		unsigned __int64 ullStateFingerprint;
	};

	enum EAreaPhase
	{
		AREA_PHASE_UNCLASSIFIED,
		AREA_PHASE_INITIAL_MAP_UPDATE,
		AREA_PHASE_POST_WARP_UPDATE,
		AREA_PHASE_TARGET_MAP_UPDATE,
		AREA_PHASE_COUNT
	};

	enum EAreaObjectType
	{
		AREA_OBJECT_BUILDING,
		AREA_OBJECT_SPEEDTREE,
		AREA_OBJECT_EFFECT,
		AREA_OBJECT_DUNGEON_BLOCK,
		AREA_OBJECT_AMBIENCE,
		AREA_OBJECT_OTHER,
		AREA_OBJECT_COUNT
	};

	enum EAreaStage
	{
		AREA_STAGE_RESOURCE_PAYLOAD_LOAD,
		AREA_STAGE_RESOURCE_PACK_GET,
		AREA_STAGE_BUILDING_RESOURCE_GET,
		AREA_STAGE_BUILDING_REGISTER_MODELS,
		AREA_STAGE_BUILDING_REGISTER_MOTIONS,
		AREA_STAGE_BUILDING_LOD,
		AREA_STAGE_BUILDING_INSTANCE_INIT,
		AREA_STAGE_BUILDING_BOUNDS,
		AREA_STAGE_SPEEDTREE_PACK_GET,
		AREA_STAGE_SPEEDTREE_LOAD_TREE,
		AREA_STAGE_SPEEDTREE_SDK_GEOMETRY,
		AREA_STAGE_SPEEDTREE_MATERIAL_TEXTURES,
		AREA_STAGE_SPEEDTREE_BUFFERS,
		AREA_STAGE_SPEEDTREE_MAKE_INSTANCE,
		AREA_STAGE_EFFECT_REGISTER_LOAD,
		AREA_STAGE_EFFECT_INSTANCE_CREATE,
		AREA_STAGE_DUNGEON_RESOURCE_INIT,
		AREA_STAGE_DUNGEON_FIRST_UPDATE_DEFORM,
		AREA_STAGE_DUNGEON_REFRESH_UPDATE_DEFORM,
		AREA_STAGE_ATTRIBUTE_GET_LOAD,
		AREA_STAGE_COLLISION_REFRESH,
		AREA_STAGE_HEIGHT_REFRESH,
		AREA_STAGE_COUNT
	};

	struct SAreaAggregate
	{
		DWORD dwCalls;
		DWORD dwPayloadReads;
		DWORD dwPayloadHits;
		DWORD dwPayloadMisses;
		DWORD dwTreeCacheHits;
		DWORD dwTreeCacheMisses;
		unsigned __int64 ullTotalTicks;
		unsigned __int64 ullMaxTicks;
	};

	struct SAreaStageAggregate
	{
		DWORD dwCalls;
		unsigned __int64 ullTotalTicks;
		unsigned __int64 ullMaxTicks;
		unsigned __int64 ullBytes;
	};

	struct SSpeedTreeIdentity
	{
		DWORD dwPropertyCRC; DWORD dwSeed; float fSize; float fSizeVariance;
		unsigned __int64 ullSptBytes, ullLoadTicks, ullCpuBytes, ullVertexBufferBytes, ullIndexBufferBytes;
		DWORD dwVertexBufferCount, dwIndexBufferCount, dwRepeats; bool bPathTruncated; char szPath[260];
	};
	struct SSpeedTreeLifetime
	{
		DWORD dwBaseCreated, dwBaseDestroyed, dwBaseCurrent, dwBasePeak;
		DWORD dwInstancesCurrent, dwInstancesPeak, dwClearCalls;
		DWORD dwVertexBufferCount, dwIndexBufferCount;
		unsigned __int64 ullCpuBytes, ullVertexBufferBytes, ullIndexBufferBytes;
		DWORD dwClearBaseBefore, dwClearActiveBefore, dwClearInactiveBefore, dwClearInstancesBefore;
		unsigned __int64 ullClearCpuBytesBefore, ullClearVertexBytesBefore, ullClearIndexBytesBefore;
		DWORD dwClearVertexBuffersBefore, dwClearIndexBuffersBefore;
		DWORD dwClearBaseAfter, dwIdentityCount, dwIdentityOverflow;
		DWORD dwPersistentCacheHits, dwPersistentCacheMisses, dwPersistentCacheReactivations;
		DWORD dwPersistentCacheEvictions, dwPersistentCacheInvalidations, dwPersistentCacheInactiveCount;
		unsigned __int64 ullPersistentCacheKnownBytes, ullPersistentCachePeakKnownBytes, ullPersistentCacheEvictionTicks;
		SSpeedTreeIdentity aIdentities[64];
	};

	struct SAreaTopEntry
	{
		unsigned __int64 ullTicks;
		DWORD dwPropertyCRC;
		BYTE byPhase;
		BYTE byType;
		char cPayloadLoaded;
		char szResource[260];
	};

	struct SAreaObjectContext
	{
		DWORD dwPropertyCRC;
		DWORD dwPayloadReads;
		DWORD dwPayloadHits;
		DWORD dwPayloadMisses;
		BYTE byPhase;
		BYTE byType;
		bool bPayloadResultKnown;
		bool bPayloadLoaded;
		char szResource[260];
	};

	struct SState
	{
		bool bActive;
		bool bWaitingForLoadingUpdate;
		bool bGamePhaseSeen;
		bool bGameSceneRendered;
		bool bLoadDataReturnValid;
		bool bNetworkRemainderPending;
		bool bAppRemainderPending;
		DWORD dwAttemptId;
		DWORD dwMarkCount;
		DWORD dwPredictiveLoginPrewarming;
		LARGE_INTEGER liFrequency;
		LARGE_INTEGER liStart;
		LARGE_INTEGER liLoadDataReturn;
		char szTransition[32];
		char szMapName[128];
		SMetric aMetrics[METRIC_COUNT];
		SMark aMarks[48];
		SPropertyStats kPropertyStats;
		BYTE byAreaPhase;
		DWORD dwAreaTopCount;
		SAreaAggregate aAreaObjects[AREA_PHASE_COUNT][AREA_OBJECT_COUNT];
		SAreaStageAggregate aAreaStages[AREA_PHASE_COUNT][AREA_OBJECT_COUNT][AREA_STAGE_COUNT];
		SAreaTopEntry aAreaTop[10];
	};

	inline SState& GetState()
	{
		static SState s_state = {};
		return s_state;
	}
	inline SSpeedTreeLifetime& GetSpeedTreeLifetime()
	{
		static SSpeedTreeLifetime s_stats = {};
		return s_stats;
	}

	inline SAreaObjectContext*& GetCurrentAreaObjectContext()
	{
		static SAreaObjectContext* s_pkContext = nullptr;
		return s_pkContext;
	}

	inline const char* GetAreaPhaseName(EAreaPhase ePhase)
	{
		static const char* s_apszNames[AREA_PHASE_COUNT] =
		{
			"unclassified", "initial_map_update", "post_warp_update", "target_map_update"
		};
		return ePhase < AREA_PHASE_COUNT ? s_apszNames[ePhase] : "unclassified";
	}

	inline const char* GetAreaObjectTypeName(EAreaObjectType eType)
	{
		static const char* s_apszNames[AREA_OBJECT_COUNT] =
		{
			"building_granny", "speedtree", "effect", "dungeon_block", "ambience", "other"
		};
		return eType < AREA_OBJECT_COUNT ? s_apszNames[eType] : "other";
	}

	inline const char* GetAreaStageName(EAreaStage eStage)
	{
		static const char* s_apszNames[AREA_STAGE_COUNT] =
		{
			"resource_payload_load", "resource_pack_get", "building_resource_get", "building_register_models",
			"building_register_motions", "building_lod", "building_instance_init",
			"building_bounds", "speedtree_pack_get", "speedtree_load_tree",
			"speedtree_sdk_load_compute_geometry", "speedtree_material_texture_setup", "speedtree_setup_buffers",
			"speedtree_make_instance", "effect_register_load", "effect_instance_create",
			"dungeon_resource_init", "dungeon_first_update_deform", "dungeon_refresh_update_deform",
			"attribute_get_load", "collision_refresh", "height_refresh"
		};
		return eStage < AREA_STAGE_COUNT ? s_apszNames[eStage] : "unknown";
	}

	inline const char* GetMetricName(EMetric eMetric)
	{
		static const char* s_apszNames[METRIC_COUNT] =
		{
			"app_process_waiting_loading_update",
			"network_process_waiting_loading_update",
			"app_process_after_load_data_return",
			"network_process_after_load_data_return",
			"main_character_packet_handler",
			"python_load_data_callback",
			"network_warp_total",
			"background_destroy",
			"background_create",
			"background_warp_total",
			"background_post_loadmap_setup",
			"map_manager_loadmap_total",
			"map_property_load",
			"outdoor_map_load_total",
			"outdoor_destroy",
			"outdoor_setting_total",
			"textureset_load",
			"outdoor_device_and_patch_setup",
			"outdoor_initial_update_total",
			"terrain_sector_total",
			"area_sector_total",
			"area_property_parse",
			"setting_parse",
			"area_data_parse",
			"area_ambience_parse",
			"other_map_text_parse",
			"map_text_eterpack_get",
			"raw_eterpack_get",
			"raw_data_copy_and_validation",
			"sector_window_initialization_total",
			"terrain_patch_calculation",
			"shadow_texture_load",
			"shadow_map_load",
			"minimap_texture_load",
			"environment_setup",
			"post_warp_update",
			"warp_get_height",
			"warp_camera_setup",
			"warp_character_height_refresh",
			"background_property_initialize",
			"background_property_file_scan",
			"property_pack_open",
			"property_register_scan",
			"background_map_manager_create",
			"background_snow_create",
			"snow_blur_texture_create",
			"snow_geometry_create",
			"snow_image_resource",
			"outdoor_update_map",
			"outdoor_update_ambience",
			"outdoor_update_snow",
			"outdoor_update_portals",
			"outdoor_update_target_effects",
			"outdoor_update_speedtree",
			"outdoor_update_garbage",
			"outdoor_update_terrain",
			"outdoor_update_areas",
			"outdoor_update_sky",
			"outdoor_update_height_cache",
			"area_instance_update_total",
			"area_instance_scan_total",
			"area_object_instance_create",
			"background_update_character_heights",
			"area_animation_update",
			"area_effect_update",
			"property_state_fingerprint"
		};
		return eMetric < METRIC_COUNT ? s_apszNames[eMetric] : "unknown";
	}

	inline unsigned __int64 ToMicroseconds(unsigned __int64 ullTicks)
	{
		SState& rkState = GetState();
		if (rkState.liFrequency.QuadPart <= 0)
			return 0;
		return (ullTicks * 1000000ULL) / static_cast<unsigned __int64>(rkState.liFrequency.QuadPart);
	}

	inline bool IsActive()
	{
		return GetState().bActive;
	}

	inline bool IsWaitingForLoadingUpdate()
	{
		return GetState().bActive && GetState().bWaitingForLoadingUpdate;
	}

	inline void AddTicks(EMetric eMetric, unsigned __int64 ullTicks, unsigned __int64 ullBytes = 0)
	{
		SState& rkState = GetState();
		if (!rkState.bActive || eMetric >= METRIC_COUNT)
			return;

		SMetric& rkMetric = rkState.aMetrics[eMetric];
		rkMetric.ullTotalTicks += ullTicks;
		if (ullTicks > rkMetric.ullMaxTicks)
			rkMetric.ullMaxTicks = ullTicks;
		rkMetric.ullBytes += ullBytes;
		++rkMetric.dwCalls;
	}

	inline void AddBytes(EMetric eMetric, unsigned __int64 ullBytes)
	{
		SState& rkState = GetState();
		if (!rkState.bActive || eMetric >= METRIC_COUNT)
			return;
		rkState.aMetrics[eMetric].ullBytes += ullBytes;
	}

	inline void RecordPropertyRegisterAttempt()
	{
		SState& rkState = GetState();
		if (rkState.bActive)
			++rkState.kPropertyStats.dwRegisterAttempts;
	}

	inline void RecordPropertyFilteredFile()
	{
		SState& rkState = GetState();
		if (rkState.bActive)
			++rkState.kPropertyStats.dwFilteredFiles;
	}

	inline void RecordPropertyGet(bool bYprtHeader, bool bSuccess, unsigned __int64 ullTicks)
	{
		SState& rkState = GetState();
		if (!rkState.bActive)
			return;

		if (!bSuccess)
		{
			++rkState.kPropertyStats.dwGetFailures;
			return;
		}

		if (bYprtHeader)
		{
			++rkState.kPropertyStats.dwYprtHeaders;
			rkState.kPropertyStats.ullGetValidTicks += ullTicks;
		}
		else
			rkState.kPropertyStats.ullGetInvalidTicks += ullTicks;
	}

	inline void RecordPropertyParse(bool bSuccess, unsigned __int64 ullTicks)
	{
		SState& rkState = GetState();
		if (!rkState.bActive)
			return;

		if (bSuccess)
			++rkState.kPropertyStats.dwValidRecords;
		else
			++rkState.kPropertyStats.dwInvalidRecords;

		if (bSuccess)
			rkState.kPropertyStats.ullParseValidTicks += ullTicks;
		else
			rkState.kPropertyStats.ullParseInvalidTicks += ullTicks;
	}

	inline void RecordPropertyObjectAllocation(unsigned __int64 ullTicks)
	{
		SState& rkState = GetState();
		if (rkState.bActive)
			rkState.kPropertyStats.ullObjectAllocationTicks += ullTicks;
	}

	inline void RecordPropertyCRCInsert(unsigned __int64 ullTicks, bool bReplacement)
	{
		SState& rkState = GetState();
		if (!rkState.bActive)
			return;

		rkState.kPropertyStats.ullCrcInsertTicks += ullTicks;
		if (bReplacement)
			++rkState.kPropertyStats.dwCrcReplacements;
	}

	inline void SetPropertyFinalCounts(DWORD dwPropertyCount, DWORD dwReservedCount)
	{
		SState& rkState = GetState();
		if (!rkState.bActive)
			return;

		rkState.kPropertyStats.dwFinalCount = dwPropertyCount;
		rkState.kPropertyStats.dwReservedCount = dwReservedCount;
	}

	inline void SetPropertyStateFingerprint(unsigned __int64 ullFingerprint)
	{
		SState& rkState = GetState();
		if (!rkState.bActive)
			return;

		rkState.kPropertyStats.ullStateFingerprint = ullFingerprint;
		rkState.kPropertyStats.bFingerprintValid = true;
	}

	inline void Mark(const char* c_szName);

	inline void Begin(const char* c_szTransition)
	{
		SState& rkState = GetState();
		const DWORD dwAttemptId = rkState.dwAttemptId + 1;
		memset(&rkState, 0, sizeof(rkState));
		GetCurrentAreaObjectContext() = nullptr;
		rkState.dwAttemptId = dwAttemptId ? dwAttemptId : 1;
		if (!QueryPerformanceFrequency(&rkState.liFrequency) || rkState.liFrequency.QuadPart <= 0 || !QueryPerformanceCounter(&rkState.liStart))
			return;
		rkState.bActive = true;
		strncpy(rkState.szTransition, c_szTransition ? c_szTransition : "unknown", sizeof(rkState.szTransition) - 1);
		rkState.szTransition[sizeof(rkState.szTransition) - 1] = 0;
#ifdef ENABLE_PREDICTIVE_LOGIN_PREWARMING
		rkState.dwPredictiveLoginPrewarming = 1;
#endif
		Mark("transition_begin");
	}

	inline void SetMapName(const char* c_szMapName)
	{
		SState& rkState = GetState();
		if (!rkState.bActive)
			return;
		strncpy(rkState.szMapName, c_szMapName ? c_szMapName : "", sizeof(rkState.szMapName) - 1);
		rkState.szMapName[sizeof(rkState.szMapName) - 1] = 0;
	}

	inline void Mark(const char* c_szName)
	{
		SState& rkState = GetState();
		if (!rkState.bActive || !c_szName)
			return;
		if (0 == strcmp(c_szName, "game_scene_render_complete") && rkState.bGameSceneRendered)
			return;

		LARGE_INTEGER liNow;
		if (!QueryPerformanceCounter(&liNow))
			return;

		if (rkState.dwMarkCount < sizeof(rkState.aMarks) / sizeof(rkState.aMarks[0]))
		{
			SMark& rkMark = rkState.aMarks[rkState.dwMarkCount++];
			strncpy(rkMark.szName, c_szName, sizeof(rkMark.szName) - 1);
			rkMark.szName[sizeof(rkMark.szName) - 1] = 0;
			rkMark.ullTicks = static_cast<unsigned __int64>(liNow.QuadPart - rkState.liStart.QuadPart);
		}

		if (0 == strcmp(c_szName, "warp_packet_received"))
			rkState.byAreaPhase = AREA_PHASE_UNCLASSIFIED;
		else if (0 == strcmp(c_szName, "network_warp_end"))
			rkState.byAreaPhase = AREA_PHASE_TARGET_MAP_UPDATE;

		if (0 == strcmp(c_szName, "load_data_return"))
		{
			rkState.liLoadDataReturn = liNow;
			rkState.bLoadDataReturnValid = true;
			rkState.bNetworkRemainderPending = true;
			rkState.bAppRemainderPending = true;
			rkState.bWaitingForLoadingUpdate = true;
		}
		else if (0 == strcmp(c_szName, "loading_update_first"))
		{
			rkState.bWaitingForLoadingUpdate = false;
		}
		else if (0 == strcmp(c_szName, "phase_game"))
		{
			rkState.bGamePhaseSeen = true;
		}
		else if (0 == strcmp(c_szName, "game_scene_render_complete"))
		{
			rkState.bGameSceneRendered = true;
		}
	}

	inline void RecordRemainder(EMetric eMetric, bool& rbPending)
	{
		SState& rkState = GetState();
		if (!rkState.bActive || !rbPending || !rkState.bLoadDataReturnValid)
			return;
		LARGE_INTEGER liNow;
		if (QueryPerformanceCounter(&liNow) && liNow.QuadPart >= rkState.liLoadDataReturn.QuadPart)
			AddTicks(eMetric, static_cast<unsigned __int64>(liNow.QuadPart - rkState.liLoadDataReturn.QuadPart));
		rbPending = false;
	}

	inline void WriteReport()
	{
		SState& rkState = GetState();
		if (!rkState.bActive)
			return;

		LARGE_INTEGER liEnd;
		if (!QueryPerformanceCounter(&liEnd))
			return;

		FILE* fp = fopen("map_loading_profile.txt", "a");
		if (!fp)
		{
			rkState.bActive = false;
			return;
		}

		fprintf(fp, "attempt=%lu;transition=%s;map=%s;predictive_login_preloading=%lu;elapsed_us=%I64u;scene_presented=1;full_interactivity_verified=0\n",
			rkState.dwAttemptId, rkState.szTransition, rkState.szMapName,
			rkState.dwPredictiveLoginPrewarming, ToMicroseconds(static_cast<unsigned __int64>(liEnd.QuadPart - rkState.liStart.QuadPart)));
		fprintf(fp, "metric;calls;total_us;max_us;bytes;scope=wall_cpu_thread_elapsed_not_gpu_time\n");
		for (int i = 0; i < METRIC_COUNT; ++i)
		{
			const SMetric& rkMetric = rkState.aMetrics[i];
			if (rkMetric.dwCalls || rkMetric.ullBytes)
				fprintf(fp, "%s;%lu;%I64u;%I64u;%I64u\n", GetMetricName(static_cast<EMetric>(i)), rkMetric.dwCalls,
					ToMicroseconds(rkMetric.ullTotalTicks), ToMicroseconds(rkMetric.ullMaxTicks), rkMetric.ullBytes);
		}
		const SPropertyStats& rkPropertyStats = rkState.kPropertyStats;
		fprintf(fp, "property_register;attempts=%lu;filtered_files=%lu;yprt_headers=%lu;valid_records=%lu;invalid_records=%lu;get_yprt_header_us=%I64u;get_non_yprt_header_us=%I64u;get_failures=%lu;parse_success_us=%I64u;parse_failure_us=%I64u;object_allocation_us=%I64u;crc_update_us=%I64u;crc_replacements=%lu;final_count=%lu;reserved_crc_count=%lu;state_fingerprint=%s%016I64X\n",
			rkPropertyStats.dwRegisterAttempts, rkPropertyStats.dwFilteredFiles,
			rkPropertyStats.dwYprtHeaders, rkPropertyStats.dwValidRecords, rkPropertyStats.dwInvalidRecords,
			ToMicroseconds(rkPropertyStats.ullGetValidTicks), ToMicroseconds(rkPropertyStats.ullGetInvalidTicks),
			rkPropertyStats.dwGetFailures, ToMicroseconds(rkPropertyStats.ullParseValidTicks),
			ToMicroseconds(rkPropertyStats.ullParseInvalidTicks), ToMicroseconds(rkPropertyStats.ullObjectAllocationTicks),
			ToMicroseconds(rkPropertyStats.ullCrcInsertTicks), rkPropertyStats.dwCrcReplacements,
			rkPropertyStats.dwFinalCount, rkPropertyStats.dwReservedCount,
			rkPropertyStats.bFingerprintValid ? "" : "unavailable:", rkPropertyStats.ullStateFingerprint);

		fprintf(fp, "area_object;phase;type;calls;total_us;max_us;payload_reads;payload_hits;payload_misses;tree_cache_hits;tree_cache_misses\n");
		for (int iPhase = 0; iPhase < AREA_PHASE_COUNT; ++iPhase)
			for (int iType = 0; iType < AREA_OBJECT_COUNT; ++iType)
			{
				const SAreaAggregate& rkArea = rkState.aAreaObjects[iPhase][iType];
				if (rkArea.dwCalls || rkArea.dwPayloadReads || rkArea.dwPayloadHits || rkArea.dwPayloadMisses || rkArea.dwTreeCacheHits || rkArea.dwTreeCacheMisses)
					fprintf(fp, "%s;%s;%lu;%I64u;%I64u;%lu;%lu;%lu;%lu;%lu\n", GetAreaPhaseName(static_cast<EAreaPhase>(iPhase)),
					GetAreaObjectTypeName(static_cast<EAreaObjectType>(iType)), rkArea.dwCalls,
					ToMicroseconds(rkArea.ullTotalTicks), ToMicroseconds(rkArea.ullMaxTicks), rkArea.dwPayloadReads,
					rkArea.dwPayloadHits, rkArea.dwPayloadMisses, rkArea.dwTreeCacheHits, rkArea.dwTreeCacheMisses);
			}
		fprintf(fp, "area_stage;phase;type;calls;total_us;max_us;bytes;scope= nested_and_overlapping\n");
		for (int iPhase = 0; iPhase < AREA_PHASE_COUNT; ++iPhase)
			for (int iType = 0; iType < AREA_OBJECT_COUNT; ++iType)
				for (int iStage = 0; iStage < AREA_STAGE_COUNT; ++iStage)
				{
				const SAreaStageAggregate& rkStage = rkState.aAreaStages[iPhase][iType][iStage];
					if (rkStage.dwCalls || rkStage.ullBytes)
						fprintf(fp, "%s;%s;%s;%lu;%I64u;%I64u;%I64u\n", GetAreaPhaseName(static_cast<EAreaPhase>(iPhase)),
							GetAreaObjectTypeName(static_cast<EAreaObjectType>(iType)), GetAreaStageName(static_cast<EAreaStage>(iStage)),
							rkStage.dwCalls, ToMicroseconds(rkStage.ullTotalTicks), ToMicroseconds(rkStage.ullMaxTicks), rkStage.ullBytes);
				}
		fprintf(fp, "area_object_top;rank;phase;type;property_crc;time_us;payload_loaded;resource\n");
		for (DWORD i = 0; i < rkState.dwAreaTopCount; ++i)
		{
			const SAreaTopEntry& rkTop = rkState.aAreaTop[i];
			fprintf(fp, "area_object_top;%lu;%s;%s;%08lX;%I64u;%d;%s\n", i + 1,
				GetAreaPhaseName(static_cast<EAreaPhase>(rkTop.byPhase)), GetAreaObjectTypeName(static_cast<EAreaObjectType>(rkTop.byType)),
				rkTop.dwPropertyCRC, ToMicroseconds(rkTop.ullTicks), static_cast<int>(rkTop.cPayloadLoaded), rkTop.szResource);
		}
		const SSpeedTreeLifetime& tree = GetSpeedTreeLifetime();
		fprintf(fp, "speedtree_lifetime;created=%lu;destroyed=%lu;current=%lu;peak=%lu;instances_current=%lu;instances_peak=%lu;clear_calls=%lu;vertex_buffers=%lu;index_buffers=%lu;known_cpu_bytes=%I64u;known_vertex_buffer_bytes=%I64u;known_index_buffer_bytes=%I64u;estimate=partial_not_vram\n", tree.dwBaseCreated,tree.dwBaseDestroyed,tree.dwBaseCurrent,tree.dwBasePeak,tree.dwInstancesCurrent,tree.dwInstancesPeak,tree.dwClearCalls,tree.dwVertexBufferCount,tree.dwIndexBufferCount,tree.ullCpuBytes,tree.ullVertexBufferBytes,tree.ullIndexBufferBytes);
		fprintf(fp, "speedtree_clear_snapshot;before_bases=%lu;before_active=%lu;before_inactive=%lu;before_instances=%lu;before_cpu_bytes=%I64u;before_vb_count=%lu;before_vb_bytes=%I64u;before_ib_count=%lu;before_ib_bytes=%I64u;after_bases=%lu\n", tree.dwClearBaseBefore,tree.dwClearActiveBefore,tree.dwClearInactiveBefore,tree.dwClearInstancesBefore,tree.ullClearCpuBytesBefore,tree.dwClearVertexBuffersBefore,tree.ullClearVertexBytesBefore,tree.dwClearIndexBuffersBefore,tree.ullClearIndexBytesBefore,tree.dwClearBaseAfter);
		fprintf(fp, "speedtree_persistent_cache;hits=%lu;misses=%lu;reactivations=%lu;evictions=%lu;invalidations=%lu;inactive_count=%lu;known_bytes=%I64u;peak_known_bytes=%I64u;eviction_us=%I64u;limits=32_bases_8MiB_known_partial\n",tree.dwPersistentCacheHits,tree.dwPersistentCacheMisses,tree.dwPersistentCacheReactivations,tree.dwPersistentCacheEvictions,tree.dwPersistentCacheInvalidations,tree.dwPersistentCacheInactiveCount,tree.ullPersistentCacheKnownBytes,tree.ullPersistentCachePeakKnownBytes,ToMicroseconds(tree.ullPersistentCacheEvictionTicks));
		fprintf(fp, "speedtree_identity;crc;path;seed;size;variance;spt_input_bytes;load_us;known_cpu_bytes;vertex_buffers;vertex_buffer_bytes;index_buffers;index_buffer_bytes;repeat_count;identity_overflow=%lu\n",tree.dwIdentityOverflow);
		for(DWORD iTree=0;iTree<tree.dwIdentityCount;++iTree){const SSpeedTreeIdentity& x=tree.aIdentities[iTree];fprintf(fp,"speedtree_identity;%08lX;%s%s;%lu;%.6f;%.6f;%I64u;%I64u;%I64u;%lu;%I64u;%lu;%I64u;%lu\n",x.dwPropertyCRC,x.szPath,x.bPathTruncated?"[truncated]":"",x.dwSeed,x.fSize,x.fSizeVariance,x.ullSptBytes,ToMicroseconds(x.ullLoadTicks),x.ullCpuBytes,x.dwVertexBufferCount,x.ullVertexBufferBytes,x.dwIndexBufferCount,x.ullIndexBufferBytes,x.dwRepeats);}
		fprintf(fp, "speedtree_memory_note=known_wrapper_allocations_and_d3d_buffer_desc_only; excludes_sdk_internal_allocations_and_textures; buffer_bytes_are_api_sizes_not_vram\n");
		fprintf(fp, "mark;elapsed_us;gap_from_previous_us\n");
		for (DWORD i = 0; i < rkState.dwMarkCount; ++i)
		{
			const unsigned __int64 ullGap = i ? rkState.aMarks[i].ullTicks - rkState.aMarks[i - 1].ullTicks : rkState.aMarks[i].ullTicks;
			fprintf(fp, "%s;%I64u;%I64u\n", rkState.aMarks[i].szName,
				ToMicroseconds(rkState.aMarks[i].ullTicks), ToMicroseconds(ullGap));
		}
		fprintf(fp, "nested_scope_totals_overlap=1;pack_get_includes_lookup_mapping_or_unpack=1;gpu_execution_time_measured=0\n\n");
		fclose(fp);
		rkState.bActive = false;
	}

	inline void OnFramePresented()
	{
		SState& rkState = GetState();
		if (!rkState.bActive || !rkState.bGamePhaseSeen || !rkState.bGameSceneRendered)
			return;
		Mark("first_game_scene_presented");
		WriteReport();
	}

	inline void SetAreaPhase(EAreaPhase ePhase)
	{
		SState& rkState = GetState();
		if (rkState.bActive && ePhase < AREA_PHASE_COUNT)
			rkState.byAreaPhase = static_cast<BYTE>(ePhase);
	}

	class CAreaPhaseScope
	{
	public:
		CAreaPhaseScope(EAreaPhase ePhase) : m_byPrevious(GetState().byAreaPhase), m_bActive(GetState().bActive)
		{
			if (m_bActive)
				SetAreaPhase(ePhase);
		}
		~CAreaPhaseScope()
		{
			if (m_bActive)
				SetAreaPhase(static_cast<EAreaPhase>(m_byPrevious));
		}
	private:
		BYTE m_byPrevious;
		bool m_bActive;
	};

	inline void SetCurrentAreaObjectType(EAreaObjectType eType, DWORD dwPropertyCRC)
	{
		SAreaObjectContext* pkContext = GetCurrentAreaObjectContext();
		if (!pkContext || eType >= AREA_OBJECT_COUNT)
			return;
		pkContext->byType = static_cast<BYTE>(eType);
		pkContext->dwPropertyCRC = dwPropertyCRC;
	}

	inline void SetCurrentAreaObjectResource(const char* c_szResource)
	{
		SAreaObjectContext* pkContext = GetCurrentAreaObjectContext();
		if (!pkContext)
			return;
		strncpy(pkContext->szResource, c_szResource ? c_szResource : "", sizeof(pkContext->szResource) - 1);
		pkContext->szResource[sizeof(pkContext->szResource) - 1] = 0;
	}

	inline void RecordAreaPayloadLookup(bool bPayloadHit)
	{
		SAreaObjectContext* pkContext = GetCurrentAreaObjectContext();
		if (!pkContext || !IsActive())
			return;
		SAreaAggregate& rkAggregate = GetState().aAreaObjects[pkContext->byPhase][pkContext->byType];
		pkContext->bPayloadResultKnown = true;
		pkContext->bPayloadLoaded = bPayloadHit;
		if (bPayloadHit)
		{
			++pkContext->dwPayloadHits;
			++rkAggregate.dwPayloadHits;
		}
		else
		{
			++pkContext->dwPayloadMisses;
			++rkAggregate.dwPayloadMisses;
		}
	}

	inline void RecordAreaPayloadResult(bool bLoaded)
	{
		SAreaObjectContext* pkContext = GetCurrentAreaObjectContext();
		if (!pkContext || !IsActive())
			return;
		pkContext->bPayloadResultKnown = true;
		pkContext->bPayloadLoaded = bLoaded;
	}

	inline void RecordAreaPayloadRead(bool bSuccess, unsigned __int64 ullBytes)
	{
		SAreaObjectContext* pkContext = GetCurrentAreaObjectContext();
		if (!pkContext || !IsActive())
			return;
		if (!bSuccess)
			return;
		
		++pkContext->dwPayloadReads;
		++GetState().aAreaObjects[pkContext->byPhase][pkContext->byType].dwPayloadReads;
		(void)ullBytes;
	}

	inline void RecordAreaTreeCache(bool bHit)
	{
		SAreaObjectContext* pkContext = GetCurrentAreaObjectContext();
		if (!pkContext || !IsActive())
			return;
		SAreaAggregate& rkAggregate = GetState().aAreaObjects[pkContext->byPhase][pkContext->byType];
		if (bHit)
			++rkAggregate.dwTreeCacheHits;
		else
			++rkAggregate.dwTreeCacheMisses;
	}

	inline void RecordSpeedTreeClearBegin(DWORD dwBases, DWORD dwInstances, unsigned __int64 ullCpu, unsigned __int64 ullVertex, unsigned __int64 ullIndex, DWORD dwVertexCount, DWORD dwIndexCount)
	{
		SSpeedTreeLifetime& rkStats = GetSpeedTreeLifetime();
		rkStats.dwClearBaseBefore = dwBases;
		rkStats.dwClearActiveBefore = 0;
		rkStats.dwClearInactiveBefore = 0;
		rkStats.dwClearInstancesBefore = dwInstances;
		rkStats.ullClearCpuBytesBefore = ullCpu;
		rkStats.ullClearVertexBytesBefore = ullVertex;
		rkStats.ullClearIndexBytesBefore = ullIndex;
		rkStats.dwClearVertexBuffersBefore = dwVertexCount;
		rkStats.dwClearIndexBuffersBefore = dwIndexCount;
		++rkStats.dwClearCalls;
	}

	inline void RecordSpeedTreeClearPopulation(DWORD dwActive, DWORD dwInactive)
	{
		SSpeedTreeLifetime& rkStats = GetSpeedTreeLifetime();
		rkStats.dwClearActiveBefore = dwActive;
		rkStats.dwClearInactiveBefore = dwInactive;
	}

	inline void RecordSpeedTreeClearEnd(DWORD dwBases)
	{
		GetSpeedTreeLifetime().dwClearBaseAfter = dwBases;
	}

	inline void RecordSpeedTreeBaseCreated(unsigned __int64 ullCpu, unsigned __int64 ullVertex, unsigned __int64 ullIndex, DWORD dwVertexCount, DWORD dwIndexCount)
	{
		SSpeedTreeLifetime& rkStats = GetSpeedTreeLifetime();
		++rkStats.dwBaseCreated;
		++rkStats.dwBaseCurrent;
		if (rkStats.dwBaseCurrent > rkStats.dwBasePeak) rkStats.dwBasePeak = rkStats.dwBaseCurrent;
		rkStats.ullCpuBytes += ullCpu;
		rkStats.ullVertexBufferBytes += ullVertex;
		rkStats.ullIndexBufferBytes += ullIndex;
		rkStats.dwVertexBufferCount += dwVertexCount;
		rkStats.dwIndexBufferCount += dwIndexCount;
	}

	inline void RecordSpeedTreeBaseDestroyed(unsigned __int64 ullCpu, unsigned __int64 ullVertex, unsigned __int64 ullIndex, DWORD dwVertexCount, DWORD dwIndexCount)
	{
		SSpeedTreeLifetime& rkStats = GetSpeedTreeLifetime();
		++rkStats.dwBaseDestroyed;
		if (rkStats.dwBaseCurrent) --rkStats.dwBaseCurrent;
		rkStats.ullCpuBytes = rkStats.ullCpuBytes >= ullCpu ? rkStats.ullCpuBytes - ullCpu : 0;
		rkStats.ullVertexBufferBytes = rkStats.ullVertexBufferBytes >= ullVertex ? rkStats.ullVertexBufferBytes - ullVertex : 0;
		rkStats.ullIndexBufferBytes = rkStats.ullIndexBufferBytes >= ullIndex ? rkStats.ullIndexBufferBytes - ullIndex : 0;
		rkStats.dwVertexBufferCount = rkStats.dwVertexBufferCount >= dwVertexCount ? rkStats.dwVertexBufferCount - dwVertexCount : 0;
		rkStats.dwIndexBufferCount = rkStats.dwIndexBufferCount >= dwIndexCount ? rkStats.dwIndexBufferCount - dwIndexCount : 0;
	}

	inline void RecordSpeedTreeInstanceCreated()
	{
		SSpeedTreeLifetime& rkStats = GetSpeedTreeLifetime();
		++rkStats.dwInstancesCurrent;
		if (rkStats.dwInstancesCurrent > rkStats.dwInstancesPeak) rkStats.dwInstancesPeak = rkStats.dwInstancesCurrent;
	}

	inline void RecordSpeedTreeInstanceDestroyed()
	{
		SSpeedTreeLifetime& rkStats = GetSpeedTreeLifetime();
		if (rkStats.dwInstancesCurrent) --rkStats.dwInstancesCurrent;
	}

	inline void RecordSpeedTreePersistentCacheHit(bool bReactivation)
	{
		SSpeedTreeLifetime& rkStats = GetSpeedTreeLifetime();
		++rkStats.dwPersistentCacheHits;
		if (bReactivation)
			++rkStats.dwPersistentCacheReactivations;
	}

	inline void RecordSpeedTreePersistentCacheMiss()
	{
		++GetSpeedTreeLifetime().dwPersistentCacheMisses;
	}

	inline void RecordSpeedTreePersistentCacheInvalidation()
	{
		++GetSpeedTreeLifetime().dwPersistentCacheInvalidations;
	}

	inline void RecordSpeedTreePersistentCacheEviction(unsigned __int64 ullTicks, DWORD dwInactive, unsigned __int64 ullKnownBytes)
	{
		SSpeedTreeLifetime& rkStats = GetSpeedTreeLifetime();
		++rkStats.dwPersistentCacheEvictions;
		rkStats.ullPersistentCacheEvictionTicks += ullTicks;
		rkStats.dwPersistentCacheInactiveCount = dwInactive;
		rkStats.ullPersistentCacheKnownBytes = ullKnownBytes;
	}

	inline void RecordSpeedTreePersistentCacheState(DWORD dwInactive, unsigned __int64 ullKnownBytes)
	{
		SSpeedTreeLifetime& rkStats = GetSpeedTreeLifetime();
		rkStats.dwPersistentCacheInactiveCount = dwInactive;
		rkStats.ullPersistentCacheKnownBytes = ullKnownBytes;
		if (ullKnownBytes > rkStats.ullPersistentCachePeakKnownBytes)
			rkStats.ullPersistentCachePeakKnownBytes = ullKnownBytes;
	}

	inline void RecordSpeedTreeBasePrepared(DWORD dwCRC, const char* c_szPath, DWORD dwSeed, float fSize, float fSizeVariance, unsigned __int64 ullSptBytes, unsigned __int64 ullLoadTicks, unsigned __int64 ullCpuBytes, unsigned __int64 ullVertexBytes, unsigned __int64 ullIndexBytes, DWORD dwVertexCount, DWORD dwIndexCount)
	{
		SSpeedTreeLifetime& rkStats = GetSpeedTreeLifetime();
		char szNormalized[260];
		size_t i = 0;
		bool bTruncated = false;
		if (!c_szPath) c_szPath = "";
		for (; c_szPath[i] && i < sizeof(szNormalized) - 1; ++i)
		{
			char ch = c_szPath[i] == '\\' ? '/' : c_szPath[i];
			if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch + ('a' - 'A'));
			szNormalized[i] = ch;
		}
		szNormalized[i] = 0;
		if (c_szPath[i]) bTruncated = true;

		for (DWORD n = 0; n < rkStats.dwIdentityCount; ++n)
		{
			SSpeedTreeIdentity& rkIdentity = rkStats.aIdentities[n];
			if (!bTruncated && !rkIdentity.bPathTruncated && rkIdentity.dwPropertyCRC == dwCRC && 0 == strcmp(rkIdentity.szPath, szNormalized) &&
				rkIdentity.dwSeed == dwSeed && rkIdentity.fSize == fSize && rkIdentity.fSizeVariance == fSizeVariance && rkIdentity.ullSptBytes == ullSptBytes)
			{
				++rkIdentity.dwRepeats;
				rkIdentity.ullLoadTicks += ullLoadTicks;
				return;
			}
		}

		if (rkStats.dwIdentityCount >= sizeof(rkStats.aIdentities) / sizeof(rkStats.aIdentities[0]))
		{
			++rkStats.dwIdentityOverflow;
			return;
		}
		SSpeedTreeIdentity& rkIdentity = rkStats.aIdentities[rkStats.dwIdentityCount++];
		memset(&rkIdentity, 0, sizeof(rkIdentity));
		rkIdentity.dwPropertyCRC = dwCRC;
		rkIdentity.dwSeed = dwSeed;
		rkIdentity.fSize = fSize;
		rkIdentity.fSizeVariance = fSizeVariance;
		rkIdentity.ullSptBytes = ullSptBytes;
		rkIdentity.ullLoadTicks = ullLoadTicks;
		rkIdentity.ullCpuBytes = ullCpuBytes;
		rkIdentity.ullVertexBufferBytes = ullVertexBytes;
		rkIdentity.ullIndexBufferBytes = ullIndexBytes;
		rkIdentity.dwVertexBufferCount = dwVertexCount;
		rkIdentity.dwIndexBufferCount = dwIndexCount;
		rkIdentity.dwRepeats = 1;
		rkIdentity.bPathTruncated = bTruncated;
		strncpy(rkIdentity.szPath, szNormalized, sizeof(rkIdentity.szPath) - 1);
		rkIdentity.szPath[sizeof(rkIdentity.szPath) - 1] = 0;
	}

	inline void RecordAreaObject(SAreaObjectContext& rkContext, unsigned __int64 ullTicks)
	{
		SState& rkState = GetState();
		if (!rkState.bActive || rkContext.byPhase >= AREA_PHASE_COUNT || rkContext.byType >= AREA_OBJECT_COUNT)
			return;
		SAreaAggregate& rkAggregate = rkState.aAreaObjects[rkContext.byPhase][rkContext.byType];
		++rkAggregate.dwCalls;
		rkAggregate.ullTotalTicks += ullTicks;
		if (ullTicks > rkAggregate.ullMaxTicks)
			rkAggregate.ullMaxTicks = ullTicks;
		AddTicks(METRIC_AREA_INSTANCE_CREATE, ullTicks);

		DWORD dwIndex = rkState.dwAreaTopCount;
		if (dwIndex == 10 && ullTicks <= rkState.aAreaTop[9].ullTicks)
			return;
		if (dwIndex > 9)
			dwIndex = 9;
		while (dwIndex > 0 && ullTicks > rkState.aAreaTop[dwIndex - 1].ullTicks)
		{
			rkState.aAreaTop[dwIndex] = rkState.aAreaTop[dwIndex - 1];
			--dwIndex;
		}
		SAreaTopEntry& rkTop = rkState.aAreaTop[dwIndex];
		rkTop.ullTicks = ullTicks;
		rkTop.dwPropertyCRC = rkContext.dwPropertyCRC;
		rkTop.byPhase = rkContext.byPhase;
		rkTop.byType = rkContext.byType;
		rkTop.cPayloadLoaded = rkContext.bPayloadResultKnown ? (rkContext.bPayloadLoaded ? 1 : 0) : -1;
		strncpy(rkTop.szResource, rkContext.szResource, sizeof(rkTop.szResource) - 1);
		rkTop.szResource[sizeof(rkTop.szResource) - 1] = 0;
		if (rkState.dwAreaTopCount < 10)
			++rkState.dwAreaTopCount;
	}

	class CAreaObjectScope
	{
	public:
		CAreaObjectScope(DWORD dwPropertyCRC) : m_bActive(false), m_liStart(), m_pkPrevious(GetCurrentAreaObjectContext())
		{
			SState& rkState = GetState();
			if (!rkState.bActive || !QueryPerformanceCounter(&m_liStart))
				return;
			memset(&m_kContext, 0, sizeof(m_kContext));
			m_kContext.dwPropertyCRC = dwPropertyCRC;
			m_kContext.byPhase = rkState.byAreaPhase < AREA_PHASE_COUNT ? rkState.byAreaPhase : AREA_PHASE_UNCLASSIFIED;
			m_kContext.byType = AREA_OBJECT_OTHER;
			m_bActive = true;
			GetCurrentAreaObjectContext() = &m_kContext;
		}
		~CAreaObjectScope()
		{
			if (!m_bActive)
				return;
			LARGE_INTEGER liEnd;
			if (QueryPerformanceCounter(&liEnd) && liEnd.QuadPart >= m_liStart.QuadPart)
				RecordAreaObject(m_kContext, static_cast<unsigned __int64>(liEnd.QuadPart - m_liStart.QuadPart));
			GetCurrentAreaObjectContext() = m_pkPrevious;
		}
	private:
		bool m_bActive;
		LARGE_INTEGER m_liStart;
		SAreaObjectContext m_kContext;
		SAreaObjectContext* m_pkPrevious;
	};

	class CAreaStageScope
	{
	public:
		CAreaStageScope(EAreaStage eStage) : m_eStage(eStage), m_bActive(false), m_ullBytes(0), m_liStart()
		{
			if (IsActive() && GetCurrentAreaObjectContext() && eStage < AREA_STAGE_COUNT)
				m_bActive = QueryPerformanceCounter(&m_liStart) != FALSE;
		}
		void SetBytes(unsigned __int64 ullBytes) { m_ullBytes = ullBytes; }
		void Finish()
		{
			if (!m_bActive) return;
			m_bActive = false;
			LARGE_INTEGER liEnd; SAreaObjectContext* pkContext = GetCurrentAreaObjectContext();
			if (!pkContext || !QueryPerformanceCounter(&liEnd) || liEnd.QuadPart < m_liStart.QuadPart) return;
			SAreaStageAggregate& rkStage = GetState().aAreaStages[pkContext->byPhase][pkContext->byType][m_eStage];
			const unsigned __int64 ullElapsed=static_cast<unsigned __int64>(liEnd.QuadPart-m_liStart.QuadPart); ++rkStage.dwCalls;rkStage.ullTotalTicks+=ullElapsed;if(ullElapsed>rkStage.ullMaxTicks)rkStage.ullMaxTicks=ullElapsed;rkStage.ullBytes+=m_ullBytes;
		}
		~CAreaStageScope() { Finish(); }
	private:
		EAreaStage m_eStage;
		bool m_bActive;
		unsigned __int64 m_ullBytes;
		LARGE_INTEGER m_liStart;
	};

	class CAreaObjectTypeScope
	{
	public:
		CAreaObjectTypeScope(EAreaObjectType eType, DWORD dwCRC) : m_pkContext(GetCurrentAreaObjectContext()), m_byType(AREA_OBJECT_OTHER), m_dwCRC(0)
		{
			if (m_pkContext)
			{
				m_byType = m_pkContext->byType;
				m_dwCRC = m_pkContext->dwPropertyCRC;
				SetCurrentAreaObjectType(eType, dwCRC);
			}
		}
		~CAreaObjectTypeScope()
		{
			if (m_pkContext)
				SetCurrentAreaObjectType(static_cast<EAreaObjectType>(m_byType), m_dwCRC);
		}
	private:
		SAreaObjectContext* m_pkContext;
		BYTE m_byType;
		DWORD m_dwCRC;
	};

	class CAreaResourcePathScope
	{
	public:
		CAreaResourcePathScope(const char* c_szResource) : m_pkContext(GetCurrentAreaObjectContext())
		{
			m_szPrevious[0] = 0;
			if (!m_pkContext)
				return;
			strncpy(m_szPrevious, m_pkContext->szResource, sizeof(m_szPrevious) - 1);
			m_szPrevious[sizeof(m_szPrevious) - 1] = 0;
			SetCurrentAreaObjectResource(c_szResource);
		}
		~CAreaResourcePathScope()
		{
			if (m_pkContext)
				SetCurrentAreaObjectResource(m_szPrevious);
		}
	private:
		SAreaObjectContext* m_pkContext;
		char m_szPrevious[260];
	};

	class CScope
	{
	public:
		CScope(EMetric eMetric, bool bEnabled = true) :
			m_eMetric(eMetric),
			m_bActive(false),
			m_bRecordDuration(false),
			m_liStart()
		{
			SState& rkState = GetState();
			if (!rkState.bActive)
				return;
			const bool bProcessScope = eMetric == METRIC_NETWORK_PROCESS || eMetric == METRIC_APP_PROCESS_WAIT;
			if (!bEnabled && !bProcessScope)
				return;
			m_bActive = QueryPerformanceCounter(&m_liStart) != FALSE;
			m_bRecordDuration = m_bActive && bEnabled;
		}

		~CScope()
		{
			if (!m_bActive)
				return;
			LARGE_INTEGER liEnd;
			if (!QueryPerformanceCounter(&liEnd) || liEnd.QuadPart < m_liStart.QuadPart)
				return;
			const unsigned __int64 ullElapsed = static_cast<unsigned __int64>(liEnd.QuadPart - m_liStart.QuadPart);
			if (m_bRecordDuration)
				AddTicks(m_eMetric, ullElapsed);
			if (m_eMetric == METRIC_NETWORK_PROCESS)
				RecordRemainder(METRIC_NETWORK_AFTER_LOADDATA, GetState().bNetworkRemainderPending);
			else if (m_eMetric == METRIC_APP_PROCESS_WAIT)
				RecordRemainder(METRIC_APP_PROCESS_AFTER_LOADDATA, GetState().bAppRemainderPending);
		}

	private:
		EMetric m_eMetric;
		bool m_bActive;
		bool m_bRecordDuration;
		LARGE_INTEGER m_liStart;
	};
}
#endif
