#pragma once

#include "Packet.h"

typedef enum
{
	SHOP_COIN_TYPE_GOLD, // DEFAULT VALUE
	SHOP_COIN_TYPE_SECONDARY_COIN,
} EShopCoinType;

class CPythonShop : public CSingleton<CPythonShop>
{
	public:
		CPythonShop(void);
		virtual ~CPythonShop(void);

		void Clear();

		void SetItemData(DWORD dwIndex, const TShopItemData & c_rShopItemData);
		BOOL GetItemData(DWORD dwIndex, const TShopItemData ** c_ppItemData);

#ifdef ENABLE_OFFLINE_SHOP_SYSTEM
		void SetOfflineShopItemData(DWORD dwIndex, const TShopItemData & c_rShopItemData);
		BOOL GetOfflineShopItemData(DWORD dwIndex, const TShopItemData ** c_ppItemData);

		void SetOfflineShopItemData(BYTE tabIdx, DWORD dwSlotPos, const TShopItemData & c_rShopItemData);
		BOOL GetOfflineShopItemData(BYTE tabIdx, DWORD dwSlotPos, const TShopItemData ** c_ppItemData);

#ifdef ENABLE_SHOP_OFFLINE_LOCK
		void SetOfflineShopLockIndex(int iLockIndex);
		int GetOfflineShopLockIndex() const;
		BOOL IsOfflineShopSlotLocked(DWORD dwIndex) const;
		BOOL IsOfflineShopItemSpaceLocked(DWORD dwIndex, BYTE bItemSize) const;
#endif

#ifdef ENABLE_SHOP_OFFLINE_HISTORY
		struct TOfflineShopHistoryData
		{
			TShopItemData	item;
			std::string		buyerName;
			std::string		sellTime;
		};

		void ClearOfflineShopHistory();
		void SetOfflineShopHistory(BYTE bType, BYTE bCount, const TPacketGCOfflineShopHistoryItem * c_pHistoryItems);
		BYTE GetOfflineShopHistoryType() const;
		BYTE GetOfflineShopHistoryCount() const;
		BOOL GetOfflineShopHistoryData(DWORD dwIndex, const TOfflineShopHistoryData ** c_ppHistoryData) const;
#endif
#endif


		void SetItemData(BYTE tabIdx, DWORD dwSlotPos, const TShopItemData & c_rShopItemData);
		BOOL GetItemData(BYTE tabIdx, DWORD dwSlotPos, const TShopItemData ** c_ppItemData);

		void SetTabCount(BYTE bTabCount) { m_bTabCount = bTabCount; }
		BYTE GetTabCount() { return m_bTabCount; }

		void SetTabCoinType(BYTE tabIdx, BYTE coinType);
		BYTE GetTabCoinType(BYTE tabIdx);

		void SetTabName(BYTE tabIdx, const char* name);
		const char* GetTabName(BYTE tabIdx);

		//BOOL GetSlotItemID(DWORD dwSlotPos, DWORD* pdwItemID);

#ifdef ENABLE_OFFLINE_SHOP_SYSTEM
		void Open(BOOL isPrivateShop, BOOL isMainPrivateShop, BOOL isOfflineShop);
#else
		void Open(BOOL isPrivateShop, BOOL isMainPrivateShop);
#endif
		void Close();
		BOOL IsOpen();
		BOOL IsPrivateShop();
		BOOL IsMainPlayerPrivateShop();
#ifdef ENABLE_OFFLINE_SHOP_SYSTEM
		BOOL IsOfflineShop();
#endif


		void ClearPrivateShopStock();

#ifdef FULL_YANG
		void AddPrivateShopItemStock(TItemPos ItemPos, BYTE dwDisplayPos, GoldType dwPrice
#else
		void AddPrivateShopItemStock(TItemPos ItemPos, BYTE dwDisplayPos, DWORD dwPrice
#endif
			#ifdef ENABLE_CHEQUE_SYSTEM
			, DWORD dwCheque
			#endif
		);
		void DelPrivateShopItemStock(TItemPos ItemPos);

#ifdef FULL_YANG
		GoldType GetPrivateShopItemPrice(TItemPos ItemPos);
#else
		int GetPrivateShopItemPrice(TItemPos ItemPos);
#endif

#ifdef ENABLE_CHEQUE_SYSTEM
		int GetPrivateShopItemCheque(TItemPos ItemPos);
#endif
		void BuildPrivateShop(const char * c_szName);

#ifdef ENABLE_OFFLINE_SHOP_SYSTEM
		void ClearOfflineShopStock();
		void	AddOfflineShopItemStock(TItemPos ItemPos, BYTE byDisplayPos, long long dwPrice);
		long long	GetOfflineShopItemPrice(TItemPos ItemPos);
		void DelOfflineShopItemStock(TItemPos ItemPos);
		void BuildOfflineShop(const char * c_szName, BYTE bTime);
#endif

	protected:
		BOOL	CheckSlotIndex(DWORD dwIndex);

	protected:
		BOOL				m_isShoping;
		BOOL				m_isPrivateShop;
		BOOL				m_isMainPlayerPrivateShop;

#ifdef ENABLE_OFFLINE_SHOP_SYSTEM
		BOOL				m_isOfflineShop;
#endif

		struct ShopTab
		{
			ShopTab()
			{
				coinType = SHOP_COIN_TYPE_GOLD;
			}
			BYTE				coinType;
			std::string			name;
			TShopItemData		items[SHOP_HOST_ITEM_MAX_NUM];
		};

#ifdef ENABLE_OFFLINE_SHOP_SYSTEM
		struct OfflineShopTab
		{
			OfflineShopTab()
			{
				coinType = SHOP_COIN_TYPE_GOLD;
			}
			BYTE				coinType;
			std::string			name;
			TShopItemData		items[OFFLINE_SHOP_HOST_ITEM_MAX_NUM];
		};
#endif

		BYTE m_bTabCount;
		ShopTab m_aShoptabs[SHOP_TAB_COUNT_MAX];

#ifdef ENABLE_OFFLINE_SHOP_SYSTEM
		OfflineShopTab m_aOfflineShoptabs[SHOP_TAB_COUNT_MAX];
#endif

		typedef std::map<TItemPos, TShopItemTable> TPrivateShopItemStock;
		TPrivateShopItemStock	m_PrivateShopItemStock;
#ifdef ENABLE_OFFLINE_SHOP_SYSTEM
		typedef std::map<TItemPos, TShopItemTable> TOfflineShopItemStock;
		TOfflineShopItemStock	m_OfflineShopItemStock;
#ifdef ENABLE_SHOP_OFFLINE_LOCK
		int m_iOfflineShopLockIndex;
#endif
#ifdef ENABLE_SHOP_OFFLINE_HISTORY
		typedef std::vector<TOfflineShopHistoryData> TOfflineShopHistoryVector;
		BYTE m_bOfflineShopHistoryType;
		TOfflineShopHistoryVector m_OfflineShopHistory;
#endif
#endif
};
//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec
