#pragma once

#include "InstanceBase.h"

#ifdef ENABLE_OFFLINE_SHOP_PROGRESSIVE_LOADING
#include <set>
#endif

struct SNetworkActorData
{
	std::string m_stName;

	CAffectFlagContainer	m_kAffectFlags;

	BYTE	m_bType;
	DWORD	m_dwVID;
	DWORD	m_dwStateFlags;
	DWORD	m_dwEmpireID;
	DWORD	m_dwRace;
	DWORD	m_dwMovSpd;
	DWORD	m_dwAtkSpd;
	FLOAT	m_fRot;
	LONG	m_lCurX;
	LONG	m_lCurY;
	LONG	m_lSrcX;
	LONG	m_lSrcY;
	LONG	m_lDstX;
	LONG	m_lDstY;

	DWORD	m_dwServerSrcTime;
	DWORD	m_dwClientSrcTime;
	DWORD	m_dwDuration;

	DWORD	m_dwArmor;
	DWORD	m_dwWeapon;
	DWORD	m_dwHair;
#ifdef ENABLE_ACCE_COSTUME_SYSTEM
	DWORD	m_dwAcce;
#endif
#ifdef ENABLE_QUIVER_SYSTEM
	DWORD	m_dwArrow;
#endif

	DWORD	m_dwOwnerVID;


#ifdef ENABLE_ALIGN_RENEWAL
	int		m_sAlignment;
#else
	short	m_sAlignment;
#endif


	BYTE	m_byPKMode;
	DWORD	m_dwMountVnum;

	DWORD	m_dwGuildID;
#ifdef ENABLE_GUILD_ICON_LEADER
	bool	m_isGuildLeader;
#endif
	DWORD	m_dwLevel;
#ifdef ENABLE_CZAS_RUDY
	DWORD	m_dwOreDespawnRemainSec;
#endif

	SNetworkActorData();

	void SetDstPosition(DWORD dwServerTime, LONG lDstX, LONG lDstY, DWORD dwDuration);
	void SetPosition(LONG lPosX, LONG lPosY);
	void UpdatePosition();

	// NETWORK_ACTOR_DATA_COPY
	SNetworkActorData(const SNetworkActorData& src);
	void operator=(const SNetworkActorData& src);
	void __copy__(const SNetworkActorData& src);
	// END_OF_NETWORK_ACTOR_DATA_COPY
};

struct SNetworkMoveActorData
{
	DWORD	m_dwVID;
	DWORD	m_dwTime;
	LONG	m_lPosX;
	LONG	m_lPosY;
	float	m_fRot;
	DWORD	m_dwFunc;
	DWORD	m_dwArg;
	DWORD	m_dwDuration;

	SNetworkMoveActorData()
	{
		m_dwVID=0;
		m_dwTime=0;
		m_fRot=0.0f;
		m_lPosX=0;
		m_lPosY=0;
		m_dwFunc=0;
		m_dwArg=0;
		m_dwDuration=0;
	}
};

struct SNetworkUpdateActorData
{
	DWORD m_dwVID;
	DWORD m_dwGuildID;
#ifdef ENABLE_GUILD_ICON_LEADER
	bool m_isGuildLeader;
#endif
#ifdef ENABLE_HIDDEN_SHOW_LEVEL
	DWORD m_dwLevel;
#endif
	DWORD m_dwArmor;
	DWORD m_dwWeapon;
	DWORD m_dwHair;
#ifdef ENABLE_ACCE_COSTUME_SYSTEM
	DWORD	m_dwAcce;
#endif
#ifdef ENABLE_QUIVER_SYSTEM
	DWORD m_dwArrow;
#endif
	DWORD m_dwMovSpd;
	DWORD m_dwAtkSpd;


#ifdef ENABLE_ALIGN_RENEWAL
	int		m_sAlignment;
#else
	short		m_sAlignment;
#endif


	BYTE m_byPKMode;
	DWORD m_dwMountVnum;
	DWORD m_dwStateFlags;
	CAffectFlagContainer m_kAffectFlags;

	SNetworkUpdateActorData()
	{
		m_dwGuildID=0;
#ifdef ENABLE_GUILD_ICON_LEADER
		m_isGuildLeader=false;
#endif
#ifdef ENABLE_HIDDEN_SHOW_LEVEL
		m_dwLevel=0;
#endif
		m_dwVID=0;
		m_dwArmor=0;
		m_dwWeapon=0;
		m_dwHair=0;
#ifdef ENABLE_ACCE_COSTUME_SYSTEM
		m_dwAcce = 0;
#endif
#ifdef ENABLE_QUIVER_SYSTEM
		m_dwArrow=0;
#endif
		m_dwMovSpd=0;
		m_dwAtkSpd=0;
		m_sAlignment=0;
		m_byPKMode=0;
		m_dwMountVnum=0;
		m_dwStateFlags=0;
		m_kAffectFlags.Clear();
	}
};

class CPythonCharacterManager;

class CNetworkActorManager : public CReferenceObject
{
	public:
		CNetworkActorManager();
		virtual ~CNetworkActorManager();

		void Destroy();

		void SetMainActorVID(DWORD dwVID);

#ifdef ENABLE_OFFLINE_SHOP_SYSTEM
		static bool IsOfflineShopRace(DWORD dwRace);
#endif

		void RemoveActor(DWORD dwVID);
		void AppendActor(const SNetworkActorData& c_rkNetActorData);
		void UpdateActor(const SNetworkUpdateActorData& c_rkNetUpdateActorData);
		void MoveActor(const SNetworkMoveActorData& c_rkNetMoveActorData);

		void SyncActor(DWORD dwVID, LONG lPosX, LONG lPosY);
		void SetActorOwner(DWORD dwOwnerVID, DWORD dwVictimVID);

		void Update();

	protected:
		void __OLD_Update();

		void __UpdateMainActor();

		bool __IsVisiblePos(LONG lPosX, LONG lPosY);
		bool __IsVisibleActor(const SNetworkActorData& c_rkNetActorData);
		bool __IsMainActorVID(DWORD dwVID);

		void __RemoveAllGroundItems();
		void __RemoveAllActors();
		void __RemoveDynamicActors();
		void __RemoveCharacterManagerActor(SNetworkActorData& rkNetActorData);

		SNetworkActorData* __FindActorData(DWORD dwVID);

		CInstanceBase* __AppendCharacterManagerActor(SNetworkActorData& rkNetActorData);
		CInstanceBase* __FindActor(SNetworkActorData& rkNetActorData);
		CInstanceBase* __FindActor(SNetworkActorData& rkNetActorData, LONG lDstX, LONG lDstY);

		CPythonCharacterManager& __GetCharacterManager();

#ifdef ENABLE_OFFLINE_SHOP_PROGRESSIVE_LOADING
		bool __IsOfflineShopProgressiveLoadingEnabled() const;
		bool __ShouldProgressivelyLoadOfflineShop(const SNetworkActorData& c_rkNetActorData);
		bool __PrepareOfflineShopRace(DWORD dwRace);
		void __EnqueueOfflineShopActor(const SNetworkActorData& c_rkNetActorData);
		void __RemovePendingOfflineShopActor(DWORD dwVID);
		void __ClearPendingOfflineShopActors();
		bool __PickNearestPendingOfflineShopActor(DWORD* pdwVID);
		void __ProcessOfflineShopSpawnQueue();
		long long __GetDistanceSqToMainActor(const SNetworkActorData& c_rkNetActorData) const;
#endif

	protected:
		DWORD m_dwMainVID;

		LONG m_lMainPosX;
		LONG m_lMainPosY;

		std::map<DWORD, SNetworkActorData> m_kNetActorDict;
#ifdef ENABLE_OFFLINE_SHOP_PROGRESSIVE_LOADING
		std::set<DWORD> m_kPendingOfflineShopVIDSet;
		std::set<DWORD> m_kPreparedOfflineShopRaceSet;
		int m_iOfflineShopSpawnFrameCooldown;
		int m_iOfflineShopBootstrapSpawnCount;
#endif
};
//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec
