/****************************************
* title_name		: -= Classic =-
* author			: Natek
****************************************/

#pragma once

#define ENABLE_ZIELARSTWO_MT2009


#define ENABLE_TEST_BENCHMARK										// Lokalny profiler renderu i zapisu telemetryki.
#define ENABLE_RESOURCE_PERFORMANCE_PROFILING
#define ENABLE_MAP_LOADING_PERFORMANCE_PROFILING
//#define ENABLE_SPEEDTREE_PERSISTENT_CACHE
//#define ENABLE_PROPERTY_EXTENSION_FILTER
#define ENABLE_LOADING_SCREEN_PROFILING // Loading screen texture profiling.

#define ENABLE_LZ4_PACK_COMPRESSION

/****************************************
* #define [SYSTEMY] ~~~~ (1)
****************************************/


#define FULL_YANG													// System odblokowania 2kkk yang.
#define ENABLE_ALIGN_RENEWAL										// System Rang
#define ENABLE_GLOBAL_CHAT											// Globalny Chat z flagą
#define ENABLE_LRN_LOCATION_SYSTEM									// System Lokalizacji
#define ENABLE_SERVER_LOTTERY										// Serwerowa Loteria
#define ENABLE_SOUL_STONE_EXCHANGE									// Wymiana Pelerynek na KD
#define ENABLE_SPRINT_SHIFT											// Sprint pod lewym Shift
#define WEEKLY_RANK_NEW_BYLUZER										// Ranking tygodniowy
#define ENABLE_TRASH_SYSTEM											// Kosz Koygera.
#define ENABLE_EXPRESSING_EMOTION									// Nowe Emocje
#define ENABLE_DYNAMIC_FONTS										// System dynamicznej zmiany czcionki
#define NEW_FONT_UI_GAME											// Konfigurowalne czcionki interfejsu gry
#define ENABLE_HIDDEN_SHOW_LEVEL									// Pokaż/Ukryj poziom postaci
#define BONUS_PAGE_RENEWAL											// Lista Bonusów 
#define ENABLE_TARGET_HP_SYSTEM										// licznik HP przy uitarget
#define ENABLE_BONUS_TARGET											// Wyświetlany bonus przeciwko w uitarget
#define KD_MANAGE_INV												// System stack i sortowania
#define RENEWAL_SPLIT_ITEMS											// System rozdzielania itemów (split)
#define ENABLE_EXTENDED_SELL										// Szybka sprzedaż itemów u NPC
#define ENABLE_NEW_STONE_DETACH										// Wyciąganie kd
#define ENABLE_ANTY_EXP												// Anty Exp 
#define ENABLE_SKILL_DESCRIPTION_RENEWAL							// Informacja o ilosci KU do G.
#define ENABLE_SKILE_PASYWNE
#define ENABLE_GUILD_BONUSES										// Bonusy gildii (gildia)
#define ENABLE_GUILD_ICON_LEADER									// Ikonka lidera w gildii (gildia)
#define ENABLE_GUILD_REQUEST										// Rekrutacja (gildia)
#define ENABLE_SIDE_MENU_UI											// Graficznie UI (gildia)
#define ITEM_CHECKINOUT_UPDATE										// Itemy safebox pod PPM
#define ENABLE_FIRST_FAST_LOADING									// Przyspieszenie animacji z wyboru postaci do gry.
#define ENABLE_TEXT_SHADOW											// Wyłączenie cieni przy tekscie.
#define ENABLE_BOLD_FONTS											// Pogrubienie czcionki
#define ENABLE_FREETYPE_SWITCH										// FreeType2 pod przycisk
#define ENABLE_AFFECT_POLYMORPH_REMOVE								// Usunięcie polimorfii na affect
#define REMOVE_COLLISIONS_REMASTERED								// Usunięcie kolizji będąc na wierzchowcu
#define ENABLE_CZAS_RUDY											// Timer czasu nad żyłą rudy
#define ENABLE_WINDOW_RESIZE										// rozciąganie klienta gry.
#define ENABLE_TWEENY_LIBRARY										// Animowane okienka
#define KOLOR_DROPU_PRZECIWNIKA										// Dostosowanie koloru nazw dla odróżnienia własności dropu
#define AOE_DAMAGE													// AoE obrażenia z skilli
#define ENABLE_EMOTION_HIDE_WEAPON									// Pokaż/Ukryj broń podczas emocji
#define ENABLE_ANTIALIASING_8X										// MSAA 8x z Martysama 5.9
#define ENABLE_EFFECT_TERRAIN_DEFORMATION							// Effect Deformacji
#define ENABLE_FOV_OPTION											// Pole widzenia FOV
#define ENABLE_STONE_SCALE											// Zmiana rozmiaru kamieni metin pod suwak
#define ENABLE_FIRST_PERSON_CAMERA									// First Person Camera
#define ENABLE_SKYBOX_CHANGE										// Zmiana skyboxów pod przyciski
#define ENABLE_TEXTURE_CHANGER										// Zmiana tekstur podłoża M1
#define ENABLE_STEPTIMER_FPS										// DXStepTimer FPS 120
#define STEPTIMER_FPS_LIMIT 120										// DXStepTimer FPS 120
#define MESSENGER_LAST_PLAYER_TIME									// Pokazany czas kiedy ostatnio był dostępny znajomy
#define __BL_SLOT_TIME_INFO__										// Pokazywanie czasu przy umiejętności
#define __BL_TELEPORT__												// Przerobiona mapa teleportacji
#define __BL_ENVIRONMENT_EFFECT_OPTION__							// Efekty pogody
#define __BL_SHADOW_RENDER_QUALITY_OPTION__							// Efekt cieni
#define __BL_HYPERLINK_ITEM_ICON__									// Ikonka itemka pokazana przy czacie 
#define __BL_MINIMAP_SMOOTH_ZOOM__									// # Metin2-Minimap-Smooth-Zoom
#define __BL_HIT__													// Official Collision Update [REVERSED]
#define __BL_AFFECTSHOWER_TOOLTIP_RENEWAL__							// Official Renewal tooltip
#define __BL_GPU__													// Metin2 Official GPU Selection [REVERSED]
#define KULKI_EXPA_OFF_ON											// Wlaczanie/wylaczanie efektu kulek EXP
#define NEW_ATTACK_NINJA											// Ninja dagger horse attack uses one-hand sword animation
#define NEW_ATTACK_SHAMAN											// Shaman fan horse attack uses bell animation
#define GP_WOJ_BODY_BERSERK_AS_REDUCED								// Berserk attack speed bonus reduced to max 40% at P
#define EFFECT_TEXT_END_AFFECT										// Efekt skończenia affectu nad postacią
#define ENABLE_ULTIMATE_REGEN										// Harmonogram bossow i strefa bez PVP.
#define DARK_MODE_CLIENT											// Możliwość trybu ciemnego w oknie metin2.

#define ENABLE_OFFLINE_SHOP_SYSTEM									// Sklepy offline przerobione Kena
#ifdef ENABLE_OFFLINE_SHOP_SYSTEM									// Sklepy offline przerobione Kena
	#define ENABLE_OFFLINE_SHOP_PROGRESSIVE_LOADING					// Sklepy offline [Progresywne ladowanie modeli]
	#define ENABLE_SHOP_OFFLINE_TELEPORT							// Sklepy offline [Teleport do sklepu]
	#define ENABLE_SHOP_OFFLINE_HISTORY								// Sklepy offline [Historia transakcji]
	#define ENABLE_SEARCH_SHOP										// Sklepy offline [Wyszukiwarka sklepu]
	#define ENABLE_PRZENIES_SKLEP									// Sklepy offline [Przenieś sklep]
	#define ENABLE_SHOP_OFFLINE_LOCK								// Sklepy offline [Zablokowane sloty do odblokowania]
	#define ENABLE_OFFLINE_SHOP_STATUS_SKLEPU						// Sklepy offline [Status sklepu ON/OFF]
	#define ENABLE_OFFLINE_SHOP_ZAROBEK								// Sklepy offline [Ilość zarobionych yang]
	#define ENABLE_SHOP_OFFLINE_MESSAGE								// Sklepy offline [Napisz wiadomość priv]
#endif																// Sklepy offline przerobione Kena


#define ENABLE_ITEMSHOP												// ItemShop
#define LOTERIA_MOJA												// losowanie skrzynek jak w cs:go
#define ENABLE_STATYSTYKI

#define ENABLE_SWITCHBOT											// Bonus Switcher
#ifdef ENABLE_SWITCHBOT												// Bonus Switcher
#define ENABLE_SWITCHBOT_OPTIMIZE									// Optymalizacja BS
#endif																// Bonus Switcher


#define WJ_SHOW_ALL_CHANNEL											// Pokazanie channeli.
#define ENABLE_QUEST_WIDTH_EXPANSION								// Zwiększony rozmiar okna quest.
#define ENABLE_MOB_DEATH_DISSOLVE									// nowy efekt umierania
#define ENABLE_BORDERLESS_WINDOW									// tryb okna bez ramki
#define ENABLE_EQ_SEARCH											// Wyszukiwarka przedmiotow w ekwipunku
#define ENABLE_SAVED_LOCATIONS										// Zapis lokalizacji
#define ENABLE_EXTEND_INVEN_SYSTEM									// Klucze do odblokowania.
#define __SAVE_BLOCK_ATTR__											// Odblokowanie się z uwięzi jakies sciany.
#define BL_SORT_LASTPLAYTIME										// Ostatni czas pokazywany przy graczu w znajomych.
//#define DYNAMIC_TREE												//Popraawa jakości cieni drzew prawidłowo wyglądają

//#define SHADOW_DISTANCE_MULTIPLIER 4
//#define SHADOW_TEXTURE_MULTIPLIER 2
//#define DYNAMIC_SHADOW

#define DROP_WIKI
#ifdef DROP_WIKI
#define ITEM_DROP_SIZE 70
#endif


#define ENABLE_SKILLBOOK_COMB_SYSTEM 						// Skill book combination
#define ENABLE_UI_BACKGROUND_BLUR							// Arayuz arka plan bulaniklastirma (buzlu cam)




/****************************************
* #define [DirectX9 + Ex] ~~~~ (2)
****************************************/
#define DIRECTX9													// Select DX9
#define DIRECTX9EX					//update dx9
#ifdef DIRECTX9
#define D3DLIGHT8					D3DLIGHT9
#define D3DMATERIAL8				D3DMATERIAL9
#define IDirect3DVertexBuffer8		IDirect3DVertexBuffer9
#define LPDIRECT3DTEXTURE8			LPDIRECT3DTEXTURE9
#define LPDIRECT3DSURFACE8			LPDIRECT3DSURFACE9
#define D3DVIEWPORT8				D3DVIEWPORT9
#define LPDIRECT3DDEVICE8			LPDIRECT3DDEVICE9
#define LPDIRECT3DVERTEXBUFFER8		LPDIRECT3DVERTEXBUFFER9
#define LPDIRECT3DINDEXBUFFER8		LPDIRECT3DINDEXBUFFER9
#define DXLOCKTYPE					(void**)
#define D3DVERTEXELEMENT8			D3DVERTEXELEMENT9
#define LPDIRECT3DBASETEXTURE8		LPDIRECT3DBASETEXTURE9
#define LPDIRECT3DPIXELSHADER8		LPDIRECT3DPIXELSHADER9
#define D3DADAPTER_IDENTIFIER8		D3DADAPTER_IDENTIFIER9
#define IDirect3D8					IDirect3D9
#define IDirect3DDevice8			IDirect3DDevice9
#define D3DCAPS8					D3DCAPS9
#define LPDIRECT3D8					LPDIRECT3D9
#define D3DCAPS2_CANRENDERWINDOWED	DDCAPS2_CANRENDERWINDOWED
#define IDirect3DTexture8			IDirect3DTexture9
#define Direct3DCreate8				Direct3DCreate9
#define IDirect3DSurface8			IDirect3DSurface9				
#else
#define DXLOCKTYPE					(BYTE**)
#endif


/****************************************
* #define [Utility] ~~~~ (3)
****************************************/

#define __BL_MIDDLE_BOARD_WINDOW__
#define __BL_OUTLINE_WINDOW__
#define GetLocalTime_GetTimeString
#define __BL_ON_END_KEY_FRAME__
#define ABORT_TRACEBACK_UPDATE
#define __BL_MOUSE_WHEEL_TOP_WINDOW__
//#define appSetCameraMaxDistance


#define __ENABLE_LARGE_DYNAMIC_PACKET__


/****************************************
* #define [OPTYMALIZACYJNE] ~~~~ (2)
****************************************/
#define ENABLE_PERFORMANCE_IMPROVEMENTS_NEW							// Optymalka ładowania zasobów (PlayerSettingsModule)
#define ENABLE_RACE_RESOURCE_MANIFEST_PREWARMING					// Testowy prewarm manifestu GR2 dla VNUM 112.
#define ENABLE_RESOURCE_STREAMING_STRESS_TEST					// Test diagnostyczny kolejki preloadingu GR2.
#define ENABLE_PRECACHE_DEDUPLICATION							// Usuwanie duplikatow oczekujacych zadan preloadingu.
#define ENABLE_MAP_RESOURCE_MANIFEST_PREWARMING				// Reczne prewarmowanie zasobow mapy pilota.
#if defined(ENABLE_MAP_RESOURCE_MANIFEST_PREWARMING) && (!defined(ENABLE_PRECACHE_DEDUPLICATION) || !defined(ENABLE_PERFORMANCE_IMPROVEMENTS_NEW) || !defined(ENABLE_TEST_BENCHMARK))
#error ENABLE_MAP_RESOURCE_MANIFEST_PREWARMING requires PRECACHE_DEDUPLICATION, PERFORMANCE_IMPROVEMENTS_NEW, and TEST_BENCHMARK
#endif
// #define ENABLE_PREDICTIVE_LOGIN_PREWARMING
#if defined(ENABLE_PREDICTIVE_LOGIN_PREWARMING) && (!defined(ENABLE_PRECACHE_DEDUPLICATION) || !defined(ENABLE_PERFORMANCE_IMPROVEMENTS_NEW))
#error ENABLE_PREDICTIVE_LOGIN_PREWARMING requires PRECACHE_DEDUPLICATION and PERFORMANCE_IMPROVEMENTS_NEW
#endif
#define ENABLE_ADAPTIVE_PROGRESSIVE_LOADING					// Odraczanie jednego zadania preloadingu w obciazonej klatce Game.
#if defined(ENABLE_ADAPTIVE_PROGRESSIVE_LOADING) && (!defined(ENABLE_PERFORMANCE_IMPROVEMENTS_NEW) || !defined(ENABLE_STEPTIMER_FPS))
#error ENABLE_ADAPTIVE_PROGRESSIVE_LOADING requires ENABLE_PERFORMANCE_IMPROVEMENTS_NEW and ENABLE_STEPTIMER_FPS
#endif
#define ENABLE_LOGIN_FLOW_PROFILING								// Tymczasowy profiler logowania do ekranu wyboru postaci
#define TELEMETRIA_TELEPORT									// Diagnostyka wejscia do gry i teleportow

#define ENABLE_LOGIN_TCP_NODELAY								// LOGIN_BASELINE_T1: test A/B TCP_NODELAY na socketach klienta (domyiennie WYLACZONE)

#define ENABLE_LOGIN_FLOW_OPTIMIZATION							// Szybsze przejście login -> wybór postaci
#define LOADING_PERFORMANCE_IMPROVEMENTS							// Ulepszanie: Ładowanie informacji o graczach 
#define LOAD_FROM_D_FIX												// Szybsze wczytywanie z folderów d/ymir:work
#define ENABLE_BATCHED_TEXT_RENDERING								// Batched Text Rendering
#define TEXTLINE_OPTIMIZATION										// Textline Optimization (Wyciągniete z marty 5.9)
#define __BL_GR2_FILE_LOAD_IMPROVE__								// Gr2 Load Improvement
#define ENABLE_MEMORY_POOLING										// Memory Pooling
#define ENABLE_MESH_SSE2_PERFORMANCE								// Optymalizacja SSE2
#define ENABLE_REDUCE_OVERDRAW_PERFORMANCE							// Redukcja overdraw
#define ENABLE_OPTIMIZE_PERFORMANCE									// Szybsze generowanie terenu
#define ENABLE_EFFECT_UPDATE_OPTIMIZATION							// Effect Frame Update Optimization
#define ENABLE_GR2_STATE_CACHE										// Render Pipeline Optimization (GR2 State Cache)
#define ENABLE_RESOURCE_DELETING_FAST_PATH							// Skip deleting-map scan before earliest deadline
#define ENABLE_TERRAIN_GARBAGE_EARLY_EXIT							// sprawdzić
#define ENABLE_AREA_OPTIMIZATION									// Wyciągnięte z martysama 5.9
#define AREA_OBJECT_UNLOAD_HYSTERESIS_PERCENT 10.0f					// Unload objects 10% farther than the loading distance
#define ENABLE_EFFECT_RENDER_OPTIMIZATION							// Effect render optimization
#define ENABLE_FRUSTUM_CULLING										// Technika optymalizacji grafiki (obiekty)
#define ENABLE_EARLY_CHARACTER_FRUSTUM_CULLING								// Odrzucenie niewidocznych postaci przed sortowaniem
#define ENABLE_DEFORM_CULLING										// Optymalizacja modeli granny (cpu)
#define ENABLE_CHAR_RENDER_LIMIT
#define CHAR_RENDER_LIMIT_DEFAULT       0							// Max non-player characters rendered (0 = no limit)

// Effect Limit - Limit total active effect instances
#define ENABLE_EFFECT_LIMIT
#define EFFECT_LIMIT_DEFAULT            500							// Max effects total (0 = no limit)
#define EFFECT_LIMIT_DISTANCE_DEFAULT   3000.0f						// Skip far effects when near the limit
#define EFFECT_LIMIT_IMPORTANT_RESERVE_PERCENT 15					// Reserved for gameplay-important and critical effects
#define EFFECT_LIMIT_CRITICAL_RESERVE_PERCENT  5					// Final reserve for critical local-player feedback
//#define ENABLE_RENDER_MODE_GROUPING								// Disabled: changes transparent draw order without batching per-actor state setup
#define ENABLE_UPDATE_CULLING										
#define UPDATE_CULLING_DISTANCE_FAR     15000.0f					// Very far: skip most updates
#define UPDATE_CULLING_DISTANCE_MID     8000.0f						// Mid range: reduce update frequency
#define UPDATE_CULLING_FRAME_SKIP_FAR   8							// Update every N frames when far
#define UPDATE_CULLING_FRAME_SKIP_MID   4 							// Update every N frames when mid
//#define ENABLE_FAST_WARP											// Same-map i same-core warp bez zrywania aktywnego polaczenia TCP.
#define ENABLE_ANIMATION_LOD
#define ENABLE_SHADOW_RENDER_LIMIT
#define SHADOW_RENDER_LIMIT_DEFAULT     30       // Max shadow casters (0 = no limit)
#define ANIMATION_LOD_DISTANCE_HIGH     3000.0f  // Full quality animations
#define ANIMATION_LOD_DISTANCE_MID      8000.0f  // Reduced quality
#define ANIMATION_LOD_SKIP_FRAMES_MID   2        // Update every N frames at mid distance
#define ANIMATION_LOD_SKIP_FRAMES_FAR   4        // Update every N frames at far distance
//#define ENABLE_GPU_SKINNING										// KURŁAAA SPRAWDZIĆ TO BO PODEJRZANIE
//define ENABLE_PARTICLE_CULLING
//#define PARTICLE_CULLING_DISTANCE_DEFAULT	3500.0f


/****************************************
* #define [FIXES] ~~~~ (3)
****************************************/

#define KEN_FIX_CONNECT
#define __ENABLE_SHAMAN_ATTACK_FIX__
#define FIX_SPEEDTREE_MEMORYLEAK
#define FIX_PUSH_ATTACK_CHARACTER
#define ENABLE_FIX_MEMORY_LEAKS
#define FIX_FREEZE_GAME
#define FIX_MOUNT_SPECULAR_ALFA
#define FIX_SHAMAN_SKILL
#define KEYBOARD_LOADING_FIX
#define IMAGEBOX_MEMORYLEAKFIX									// Naprawa wycieku pamięci by Koray ImageBox [POPRAWIONE PRZEZ CODEX]
#define ENABLE_MOUSE_CURSOR_RESET_FIX
#define FIX_EMPTY_LETTER_QUEST									//[Poprawka] Pusta litera po ukończeniu zadania
#define ENABLE_LENS_RENDER_FIX
#define MNC_YON_ACI_NAN_FIX		// Poprawka zawieszania się klienta gry.
#define WJ_ENABLE_ATLAS_MARK_INFO_SHORT_LINE_FIX


#define natek_fix03				// Naprawa zablokowanego kursora myszy podczas obracania kamery i jednoczesnym zminimalizowaniu klienta gry
#define natek_fix15				// Naprawa błędu w 'CheckMoving' wsparcie dla przedmiotów 3-slotowych
#define natek_fix20				// Naprawa błędów w aktualizacji statystyk i ekwipunku podczas zmiany oraz wylogowania postaci
#define natek_fix21				// Naprawa wycieków pamięci przez implementację inteligentnych wskaźników w systemie wiadomości
#define natek_fix24				// Naprawa błędu uniemożliwiającego przerwanie automatycznego ataku
#define natek_fix25				// Naprawa niespójności w systemie znajomych
#define natek_fix27				// Naprawa błędu z wyświetlaniem dolnej części skybox'a
#define natek_fix29				// Naprawa przycinania chmur w skyboxie podczas renderowania
#define natek_fix34				// Naprawa wyświetlania białych tekstur w dalekim dystansie z modeli LOD
#define natek_fix35				// Naprawa braku wpływu bonusu szybkości zaklęcia na czas odnowienia w opisie umiejętności
#define natek_fix36				// Naprawa ruchu na koniu podczas ataku bez posiadania broni
#define natek_fix37				// Naprawa błędu pustego zestawu tekstur
#define natek_fix38				// Naprawa błędu ataku dystansowego z uwzględnieniem pozycji gracza na wierzchowcu
#define natek_fix40				// Naprawa błędu opóźnionego wyświetlania obrażeń po śmierci potworów
#define natek_fix42				// Naprawa błędu aktywacji zakładki 'Wszystkie' w protokole wiadomości
#define natek_fix43				// Naprawa błędu przenoszenia tekstu z czatu w okno protokołu wiadomości
#define natek_fix45				// Naprawa błędu z wyzywaniem gracza na pojedynek podczas aktywnego trybu ochrony
#define natek_fix46				// Naprawa błędu kolizji postaci po zniknięciu
#define natek_fix48				// Usunięcie flagi królestwa nad głową
#define natek_fix49				// Naprawa błędu z atakowaniem gracza podczas trybu aktywnej ochrony
#define natek_fix60				// Naprawa wyświetlania flagi królestwa podczas niewidzialności
#define natek_fix70				// Naprawa błędu weryfikacji typu okna w klasie 'CBar3D'
#define natek_fix74				// Poprawka dla renderu loga gildii
#define natek_fix84				// Naprawa błędu podczas usuwania członka grupy przez wykluczenie na pasku targetu


#define __BL_FOG_FIX__










/****************************************
* #define [PODSTAWKA] ~~~~ (1)
****************************************/
#define LOCALE_SERVICE_EUROPE
#define ENABLE_COSTUME_SYSTEM
#define ENABLE_NEW_EQUIPMENT_SYSTEM
#define ENABLE_PACK_GET_CHECK
#define ENABLE_CANSEEHIDDENTHING_FOR_GM
#define ENABLE_PROTOSTRUCT_AUTODETECT
#define ENABLE_PLAYER_PER_ACCOUNT5
#define ENABLE_LEVEL_IN_TRADE
#define ENABLE_EXTEND_INVEN_SYSTEM					//envanter
#define ENABLE_SLOT_WINDOW_EX
#define ENABLE_TEXT_LEVEL_REFRESH
#define ENABLE_USE_COSTUME_ATTR
#define ENABLE_DISCORD_RPC
#define ENABLE_PET_SYSTEM_EX
#define ENABLE_MOUNT_COSTUME_SYSTEM
#define ENABLE_WEAPON_COSTUME_SYSTEM
#define ENABLE_MOVE_CHANNEL
#define ENABLE_QUIVER_SYSTEM
#define ENABLE_RACE_HEIGHT
#define ENABLE_INGAME_CONSOLE
#define ENABLE_LOCALE_COMMON
#define ENABLE_GUILD_TOKEN_AUTH
#define ENABLE_NEW_EVENT_STRUCT
#ifdef ENABLE_NEW_EVENT_STRUCT
#define USE_NEW_EVENT_TEXT_AUTO_Y
#endif
#define WJ_SHOW_MOB_INFO
#ifdef WJ_SHOW_MOB_INFO
#define ENABLE_SHOW_MOBAIFLAG
#define ENABLE_SHOW_MOBLEVEL
#define WJ_SHOW_MOB_INFO_EX
#endif

#define ENABLE_ACCE_COSTUME_SYSTEM
#ifdef ENABLE_ACCE_COSTUME_SYSTEM
#endif
#define ENABLE_MOUSEWHEEL_EVENT
#define ENABLE_HIGHLIGHT_NEW_ITEM
#define ENABLE_EMOJI_SYSTEM
#define __ENABLE_STEALTH_FIX__
#define ENABLE_MINIMAP_WHITEMARK_CIRCLE
#define ENABLE_MINIMAP_TELEPORT_CLICK // click on minimap as gm to warp directly
#define ENABLE_CHEQUE_SYSTEM
#define ENABLE_NEW_EXCHANGE_UI
#ifdef ENABLE_CHEQUE_SYSTEM
#define DISABLE_CHEQUE_DROP
#define ENABLE_WON_EXCHANGE_WINDOW
#endif




/*****************-- W Y Ł Ą C Z O N E --******************/

																								//#define ENABLE_ENERGY_SYSTEM
																								//#define ENABLE_DRAGON_SOUL_SYSTEM
//#define ENABLE_LVL115_ARMOR_EFFECT
//#define ENABLE_PENDANT_SYSTEM
																							//#define ENABLE_GLOVE_SYSTEM
																							//#define ENABLE_CONQUEROR_UI
//#define ENABLE_ELEMENTAL_TARGET
//#define ENABLE_4TH_AFF_SKILL_DESC
//#define ENABLE_LOCALE_EX
// #define ENABLE_MAGIC_REDUCTION_SYSTEM




// #define ENABLE_PRINT_RECV_PACKET_DEBUG
