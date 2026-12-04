#include "stdafx.h"
#include "PythonShop.h"

#include "PythonNetworkStream.h"

#ifdef ENABLE_SHOP_OFFLINE_LOCK
namespace
{
	int ClampOfflineShopLockIndex(int iLockIndex)
	{
		if (iLockIndex < OFFLINE_SHOP_LOCK_INDEX_INIT)
			return OFFLINE_SHOP_LOCK_INDEX_INIT;

		if (iLockIndex > OFFLINE_SHOP_LOCK_INDEX_MAX)
			return OFFLINE_SHOP_LOCK_INDEX_MAX;

		return iLockIndex;
	}

	bool IsOfflineShopSlotUnlocked(DWORD dwIndex, int iLockIndex)
	{
		if (dwIndex >= OFFLINE_SHOP_HOST_ITEM_MAX_NUM)
			return false;

		const int iColumn = dwIndex % OFFLINE_SHOP_GRID_WIDTH;
		const int iRow = dwIndex / OFFLINE_SHOP_GRID_WIDTH;

		if (iColumn < OFFLINE_SHOP_UNLOCKED_COLUMN_COUNT)
			return true;

		const int iUnlockedLockedCells = ClampOfflineShopLockIndex(iLockIndex) - OFFLINE_SHOP_LOCK_INDEX_INIT;
		const int iLockedAreaOrder = (iColumn - OFFLINE_SHOP_UNLOCKED_COLUMN_COUNT) * OFFLINE_SHOP_GRID_HEIGHT + iRow;
		return iLockedAreaOrder < iUnlockedLockedCells;
	}
}
#endif

//BOOL CPythonShop::GetSlotItemID(DWORD dwSlotPos, DWORD* pdwItemID)
//{
//	if (!CheckSlotIndex(dwSlotPos))
//		return FALSE;
//	const TShopItemData * itemData;
//	if (!GetItemData(dwSlotPos, &itemData))
//		return FALSE;
//	*pdwItemID=itemData->vnum;
//	return TRUE;
//}
void CPythonShop::SetTabCoinType(BYTE tabIdx, BYTE coinType)
{
	if (tabIdx >= m_bTabCount)
	{
		TraceError("Out of Index. tabIdx(%d) must be less than %d.", tabIdx, SHOP_TAB_COUNT_MAX);
		return;
	}
	m_aShoptabs[tabIdx].coinType = coinType;
}

BYTE CPythonShop::GetTabCoinType(BYTE tabIdx)
{
	if (tabIdx >= m_bTabCount)
	{
		TraceError("Out of Index. tabIdx(%d) must be less than %d.", tabIdx, SHOP_TAB_COUNT_MAX);
		return 0xff;
	}
	return m_aShoptabs[tabIdx].coinType;
}

void CPythonShop::SetTabName(BYTE tabIdx, const char* name)
{
	if (tabIdx >= m_bTabCount)
	{
		TraceError("Out of Index. tabIdx(%d) must be less than %d.", tabIdx, SHOP_TAB_COUNT_MAX);
		return;
	}
	m_aShoptabs[tabIdx].name = name;
}

const char* CPythonShop::GetTabName(BYTE tabIdx)
{
	if (tabIdx >= m_bTabCount)
	{
		TraceError("Out of Index. tabIdx(%d) must be less than %d.", tabIdx, SHOP_TAB_COUNT_MAX);
		return NULL;
	}

	return m_aShoptabs[tabIdx].name.c_str();
}

void CPythonShop::SetItemData(DWORD dwIndex, const TShopItemData & c_rShopItemData)
{
	BYTE tabIdx = dwIndex / SHOP_HOST_ITEM_MAX_NUM;
	DWORD dwSlotPos = dwIndex % SHOP_HOST_ITEM_MAX_NUM;

	SetItemData(tabIdx, dwSlotPos, c_rShopItemData);
}

BOOL CPythonShop::GetItemData(DWORD dwIndex, const TShopItemData ** c_ppItemData)
{
	BYTE tabIdx = dwIndex / SHOP_HOST_ITEM_MAX_NUM;
	DWORD dwSlotPos = dwIndex % SHOP_HOST_ITEM_MAX_NUM;

	return GetItemData(tabIdx, dwSlotPos, c_ppItemData);
}

void CPythonShop::SetItemData(BYTE tabIdx, DWORD dwSlotPos, const TShopItemData & c_rShopItemData)
{
	if (tabIdx >= SHOP_TAB_COUNT_MAX || dwSlotPos >= SHOP_HOST_ITEM_MAX_NUM)
	{
		TraceError("Out of Index. tabIdx(%d) must be less than %d. dwSlotPos(%d) must be less than %d", tabIdx, SHOP_TAB_COUNT_MAX, dwSlotPos, SHOP_HOST_ITEM_MAX_NUM);
		return;
	}

	m_aShoptabs[tabIdx].items[dwSlotPos] = c_rShopItemData;
}

BOOL CPythonShop::GetItemData(BYTE tabIdx, DWORD dwSlotPos, const TShopItemData ** c_ppItemData)
{
	if (tabIdx >= SHOP_TAB_COUNT_MAX || dwSlotPos >= SHOP_HOST_ITEM_MAX_NUM)
	{
		TraceError("Out of Index. tabIdx(%d) must be less than %d. dwSlotPos(%d) must be less than %d", tabIdx, SHOP_TAB_COUNT_MAX, dwSlotPos, SHOP_HOST_ITEM_MAX_NUM);
		return FALSE;
	}

	*c_ppItemData = &m_aShoptabs[tabIdx].items[dwSlotPos];

	return TRUE;
}
//
//BOOL CPythonShop::CheckSlotIndex(DWORD dwSlotPos)
//{
//	if (dwSlotPos >= SHOP_HOST_ITEM_MAX_NUM * SHOP_TAB_COUNT_MAX)
//		return FALSE;
//
//	return TRUE;
//}

void CPythonShop::ClearPrivateShopStock()
{
	m_PrivateShopItemStock.clear();
}

#ifdef FULL_YANG
void CPythonShop::AddPrivateShopItemStock(TItemPos ItemPos, BYTE dwDisplayPos, GoldType dwPrice
#else
void CPythonShop::AddPrivateShopItemStock(TItemPos ItemPos, BYTE dwDisplayPos, DWORD dwPrice
#endif
	#ifdef ENABLE_CHEQUE_SYSTEM
	, DWORD dwCheque
	#endif
)
{
	DelPrivateShopItemStock(ItemPos);

	TShopItemTable SellingItem;
	SellingItem.vnum = 0;
	SellingItem.count = 0;
	SellingItem.pos = ItemPos;
	SellingItem.price = dwPrice;
	SellingItem.display_pos = dwDisplayPos;
#ifdef ENABLE_CHEQUE_SYSTEM
	SellingItem.cheque = dwCheque;
#endif
	m_PrivateShopItemStock.emplace(ItemPos, SellingItem);
}
void CPythonShop::DelPrivateShopItemStock(TItemPos ItemPos)
{
	if (m_PrivateShopItemStock.end() == m_PrivateShopItemStock.find(ItemPos))
		return;

	m_PrivateShopItemStock.erase(ItemPos);
}

#ifdef FULL_YANG
GoldType CPythonShop::GetPrivateShopItemPrice(TItemPos ItemPos)
#else
int CPythonShop::GetPrivateShopItemPrice(TItemPos ItemPos)
#endif
{
	TPrivateShopItemStock::iterator itor = m_PrivateShopItemStock.find(ItemPos);

	if (m_PrivateShopItemStock.end() == itor)
		return 0;

	TShopItemTable & rShopItemTable = itor->second;
	return rShopItemTable.price;
}

#ifdef ENABLE_CHEQUE_SYSTEM
int CPythonShop::GetPrivateShopItemCheque(TItemPos ItemPos)
{
	const auto itor = m_PrivateShopItemStock.find(ItemPos);
	if (m_PrivateShopItemStock.end() == itor)
		return 0;

	const auto& rShopItemTable = itor->second;
	return rShopItemTable.cheque;
}
#endif

struct ItemStockSortFunc
{
	bool operator() (TShopItemTable & rkLeft, TShopItemTable & rkRight)
	{
		return rkLeft.display_pos < rkRight.display_pos;
	}
};
void CPythonShop::BuildPrivateShop(const char * c_szName)
{
	std::vector<TShopItemTable> ItemStock;
	ItemStock.reserve(m_PrivateShopItemStock.size());

	TPrivateShopItemStock::iterator itor = m_PrivateShopItemStock.begin();
	for (; itor != m_PrivateShopItemStock.end(); ++itor)
	{
		ItemStock.push_back(itor->second);
	}

	std::sort(ItemStock.begin(), ItemStock.end(), ItemStockSortFunc());

	CPythonNetworkStream::Instance().SendBuildPrivateShopPacket(c_szName, ItemStock);
}
#ifdef ENABLE_OFFLINE_SHOP_SYSTEM
void CPythonShop::Open(BOOL isPrivateShop, BOOL isMainPrivateShop, BOOL isOfflineShop)
#else
void CPythonShop::Open(BOOL isPrivateShop, BOOL isMainPrivateShop)
#endif
{
	m_isShoping = TRUE;
	m_isPrivateShop = isPrivateShop;
	m_isMainPlayerPrivateShop = isMainPrivateShop;
#ifdef ENABLE_OFFLINE_SHOP_SYSTEM	
	m_isOfflineShop = isOfflineShop;
#endif
}

void CPythonShop::Close()
{
	m_isShoping = FALSE;
	m_isPrivateShop = FALSE;
	m_isMainPlayerPrivateShop = FALSE;

}

BOOL CPythonShop::IsOpen()
{
	return m_isShoping;
}

BOOL CPythonShop::IsPrivateShop()
{
	return m_isPrivateShop;
}

BOOL CPythonShop::IsMainPlayerPrivateShop()
{
	return m_isMainPlayerPrivateShop;
}

void CPythonShop::Clear()
{
	m_isShoping = FALSE;
	m_isPrivateShop = FALSE;
	m_isMainPlayerPrivateShop = FALSE;
	ClearPrivateShopStock();
#ifdef ENABLE_OFFLINE_SHOP_SYSTEM
	m_isOfflineShop = FALSE;
	ClearOfflineShopStock();
#ifdef ENABLE_SHOP_OFFLINE_LOCK
	m_iOfflineShopLockIndex = OFFLINE_SHOP_LOCK_INDEX_INIT;
#endif
#ifdef ENABLE_SHOP_OFFLINE_HISTORY
	ClearOfflineShopHistory();
#endif
#endif
	m_bTabCount = 1;

	for (int i = 0; i < SHOP_TAB_COUNT_MAX; i++)
	{
		// @fixme016 BEGIN
		m_aShoptabs[i].coinType = SHOP_COIN_TYPE_GOLD;
		m_aShoptabs[i].name = "";
		// @fixme016 END
		memset (m_aShoptabs[i].items, 0, sizeof(TShopItemData) * SHOP_HOST_ITEM_MAX_NUM);
#ifdef ENABLE_OFFLINE_SHOP_SYSTEM
		// [DEV] OfflineShop: czyscimy rowniez tablice offline shop, zeby UI nie czytalo starych lub niezainicjalizowanych slotow.
		m_aOfflineShoptabs[i].coinType = SHOP_COIN_TYPE_GOLD;
		m_aOfflineShoptabs[i].name = "";
		memset(m_aOfflineShoptabs[i].items, 0, sizeof(TShopItemData) * OFFLINE_SHOP_HOST_ITEM_MAX_NUM);
#endif
	}
}

CPythonShop::CPythonShop(void)
{
	Clear();
}

CPythonShop::~CPythonShop(void)
{
}

PyObject * shopOpen(PyObject * poSelf, PyObject * poArgs)
{
	int isPrivateShop = false;
	PyTuple_GetInteger(poArgs, 0, &isPrivateShop);
	int isMainPrivateShop = false;
	PyTuple_GetInteger(poArgs, 1, &isMainPrivateShop);
#ifdef ENABLE_OFFLINE_SHOP_SYSTEM	
	int isOfflineShop = false;
	PyTuple_GetInteger(poArgs, 2, &isOfflineShop);
#endif

	CPythonShop& rkShop=CPythonShop::Instance();
#ifdef ENABLE_OFFLINE_SHOP_SYSTEM	
	rkShop.Open(isPrivateShop, isMainPrivateShop, isOfflineShop);
#else
	rkShop.Open(isPrivateShop, isMainPrivateShop);
#endif
	return Py_BuildNone();
}

PyObject * shopClose(PyObject * poSelf, PyObject * poArgs)
{
	CPythonShop& rkShop=CPythonShop::Instance();
	rkShop.Close();
	return Py_BuildNone();
}

PyObject * shopIsOpen(PyObject * poSelf, PyObject * poArgs)
{
	CPythonShop& rkShop=CPythonShop::Instance();
	return Py_BuildValue("i", rkShop.IsOpen());
}

PyObject * shopIsPrviateShop(PyObject * poSelf, PyObject * poArgs)
{
	CPythonShop& rkShop=CPythonShop::Instance();
	return Py_BuildValue("i", rkShop.IsPrivateShop());
}

PyObject * shopIsMainPlayerPrivateShop(PyObject * poSelf, PyObject * poArgs)
{
	CPythonShop& rkShop=CPythonShop::Instance();
	return Py_BuildValue("i", rkShop.IsMainPlayerPrivateShop());
}

PyObject * shopGetItemID(PyObject * poSelf, PyObject * poArgs)
{
	int nPos;
	if (!PyTuple_GetInteger(poArgs, 0, &nPos))
		return Py_BuildException();

	const TShopItemData * c_pItemData;
	if (CPythonShop::Instance().GetItemData(nPos, &c_pItemData))
		return Py_BuildValue("i", c_pItemData->vnum);

	return Py_BuildValue("i", 0);
}

PyObject * shopGetItemCount(PyObject * poSelf, PyObject * poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BuildException();

	const TShopItemData * c_pItemData;
	if (CPythonShop::Instance().GetItemData(iIndex, &c_pItemData))
		return Py_BuildValue("i", c_pItemData->count);

	return Py_BuildValue("i", 0);
}

#ifdef FULL_YANG
PyObject * shopGetItemPrice(PyObject * poSelf, PyObject * poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BuildException();

	const TShopItemData * c_pItemData;
	if (CPythonShop::Instance().GetItemData(iIndex, &c_pItemData))
		return Py_BuildValue("L", c_pItemData->price);

	return Py_BuildValue("i", 0);
}
#else
PyObject * shopGetItemPrice(PyObject * poSelf, PyObject * poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BuildException();

	const TShopItemData * c_pItemData;
	if (CPythonShop::Instance().GetItemData(iIndex, &c_pItemData))
		return Py_BuildValue("i", c_pItemData->price);

	return Py_BuildValue("i", 0);
}
#endif



#ifdef ENABLE_CHEQUE_SYSTEM
PyObject* shopGetItemCheque(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BuildException();

	const TShopItemData* c_pItemData;
	if (CPythonShop::Instance().GetItemData(iIndex, &c_pItemData))
		return Py_BuildValue("i", c_pItemData->cheque);

	return Py_BuildValue("i", 0);
}
#endif

PyObject * shopGetItemMetinSocket(PyObject * poSelf, PyObject * poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BuildException();
	int iMetinSocketIndex;
	if (!PyTuple_GetInteger(poArgs, 1, &iMetinSocketIndex))
		return Py_BuildException();

	const TShopItemData * c_pItemData;
	if (CPythonShop::Instance().GetItemData(iIndex, &c_pItemData))
		return Py_BuildValue("i", c_pItemData->alSockets[iMetinSocketIndex]);

	return Py_BuildValue("i", 0);
}

PyObject * shopGetItemAttribute(PyObject * poSelf, PyObject * poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BuildException();
	int iAttrSlotIndex;
	if (!PyTuple_GetInteger(poArgs, 1, &iAttrSlotIndex))
		return Py_BuildException();

	if (iAttrSlotIndex >= 0 && iAttrSlotIndex < ITEM_ATTRIBUTE_SLOT_MAX_NUM)
	{
		const TShopItemData * c_pItemData;
		if (CPythonShop::Instance().GetItemData(iIndex, &c_pItemData))
			return Py_BuildValue("ii", c_pItemData->aAttr[iAttrSlotIndex].bType, c_pItemData->aAttr[iAttrSlotIndex].sValue);
	}

	return Py_BuildValue("ii", 0, 0);
}

PyObject * shopClearPrivateShopStock(PyObject * poSelf, PyObject * poArgs)
{
	CPythonShop::Instance().ClearPrivateShopStock();
	return Py_BuildNone();
}
PyObject * shopAddPrivateShopItemStock(PyObject * poSelf, PyObject * poArgs)
{
	BYTE bItemWindowType;
	if (!PyTuple_GetInteger(poArgs, 0, &bItemWindowType))
		return Py_BuildException();
	WORD wItemSlotIndex;
	if (!PyTuple_GetInteger(poArgs, 1, &wItemSlotIndex))
		return Py_BuildException();
	int iDisplaySlotIndex;
	if (!PyTuple_GetInteger(poArgs, 2, &iDisplaySlotIndex))
		return Py_BuildException();

#ifdef FULL_YANG
	GoldType iPrice;
#else
	int iPrice;
#endif

#ifdef FULL_YANG
	if (!PyTuple_GetLongLong(poArgs, 3, &iPrice))
#else
	if (!PyTuple_GetInteger(poArgs, 3, &iPrice))
#endif
		return Py_BuildException();


#ifdef ENABLE_CHEQUE_SYSTEM
	int iCheque;
	if (!PyTuple_GetInteger(poArgs, 4, &iCheque))
		return Py_BuildException();
#endif

	CPythonShop::Instance().AddPrivateShopItemStock(TItemPos(bItemWindowType, wItemSlotIndex), iDisplaySlotIndex, iPrice
		#ifdef ENABLE_CHEQUE_SYSTEM
		, iCheque
		#endif
	);
	return Py_BuildNone();
}
PyObject * shopDelPrivateShopItemStock(PyObject * poSelf, PyObject * poArgs)
{
	BYTE bItemWindowType;
	if (!PyTuple_GetInteger(poArgs, 0, &bItemWindowType))
		return Py_BuildException();
	WORD wItemSlotIndex;
	if (!PyTuple_GetInteger(poArgs, 1, &wItemSlotIndex))
		return Py_BuildException();

	CPythonShop::Instance().DelPrivateShopItemStock(TItemPos(bItemWindowType, wItemSlotIndex));
	return Py_BuildNone();
}
PyObject * shopGetPrivateShopItemPrice(PyObject * poSelf, PyObject * poArgs)
{
	BYTE bItemWindowType;
	if (!PyTuple_GetInteger(poArgs, 0, &bItemWindowType))
		return Py_BuildException();
	WORD wItemSlotIndex;
	if (!PyTuple_GetInteger(poArgs, 1, &wItemSlotIndex))
		return Py_BuildException();

#ifdef FULL_YANG
	GoldType iValue = CPythonShop::Instance().GetPrivateShopItemPrice(TItemPos(bItemWindowType, wItemSlotIndex));
	return Py_BuildValue("L", iValue);
#else
	int iValue = CPythonShop::Instance().GetPrivateShopItemPrice(TItemPos(bItemWindowType, wItemSlotIndex));
	return Py_BuildValue("i", iValue);
#endif
}

#ifdef ENABLE_CHEQUE_SYSTEM
PyObject* shopGetPrivateShopItemCheque(PyObject* poSelf, PyObject* poArgs)
{
	BYTE bItemWindowType;
	if (!PyTuple_GetInteger(poArgs, 0, &bItemWindowType))
		return Py_BuildException();
	WORD wItemSlotIndex;
	if (!PyTuple_GetInteger(poArgs, 1, &wItemSlotIndex))
		return Py_BuildException();

	int iValue = CPythonShop::Instance().GetPrivateShopItemCheque(TItemPos(bItemWindowType, wItemSlotIndex));
	return Py_BuildValue("i", iValue);
}
#endif

PyObject * shopBuildPrivateShop(PyObject * poSelf, PyObject * poArgs)
{
	char * szName;
	if (!PyTuple_GetString(poArgs, 0, &szName))
		return Py_BuildException();

	CPythonShop::Instance().BuildPrivateShop(szName);
	return Py_BuildNone();
}

PyObject * shopGetTabCount(PyObject * poSelf, PyObject * poArgs)
{
	return Py_BuildValue("i", CPythonShop::instance().GetTabCount());
}

PyObject * shopGetTabName(PyObject * poSelf, PyObject * poArgs)
{
	BYTE bTabIdx;
	if (!PyTuple_GetInteger(poArgs, 0, &bTabIdx))
		return Py_BuildException();

	return Py_BuildValue("s", CPythonShop::instance().GetTabName(bTabIdx));
}

PyObject * shopGetTabCoinType(PyObject * poSelf, PyObject * poArgs)
{
	BYTE bTabIdx;
	if (!PyTuple_GetInteger(poArgs, 0, &bTabIdx))
		return Py_BuildException();

	return Py_BuildValue("i", CPythonShop::instance().GetTabCoinType(bTabIdx));
}

#ifdef ENABLE_OFFLINE_SHOP_SYSTEM
extern inline bool str_to_numbers(long long& out, const char *in);
void CPythonShop::SetOfflineShopItemData(DWORD dwIndex, const TShopItemData & c_rShopItemData)
{
	BYTE tabIdx = dwIndex / OFFLINE_SHOP_HOST_ITEM_MAX_NUM;
	DWORD dwSlotPos = dwIndex % OFFLINE_SHOP_HOST_ITEM_MAX_NUM;

	SetOfflineShopItemData(tabIdx, dwSlotPos, c_rShopItemData);
}


void CPythonShop::SetOfflineShopItemData(BYTE tabIdx, DWORD dwSlotPos, const TShopItemData & c_rShopItemData)
{
	if (tabIdx >= SHOP_TAB_COUNT_MAX || dwSlotPos >= OFFLINE_SHOP_HOST_ITEM_MAX_NUM)
	{
		TraceError("Out of Index. tabIdx(%d) must be less than %d. dwSlotPos(%d) must be less than %d", tabIdx, SHOP_TAB_COUNT_MAX, dwSlotPos, OFFLINE_SHOP_HOST_ITEM_MAX_NUM);
		return;
	}

	m_aOfflineShoptabs[tabIdx].items[dwSlotPos] = c_rShopItemData;
}

BOOL CPythonShop::GetOfflineShopItemData(DWORD dwIndex, const TShopItemData ** c_ppItemData)
{
	BYTE tabIdx = dwIndex / OFFLINE_SHOP_HOST_ITEM_MAX_NUM;
	DWORD dwSlotPos = dwIndex % OFFLINE_SHOP_HOST_ITEM_MAX_NUM;

	return GetOfflineShopItemData(tabIdx, dwSlotPos, c_ppItemData);
}


BOOL CPythonShop::GetOfflineShopItemData(BYTE tabIdx, DWORD dwSlotPos, const TShopItemData ** c_ppItemData)
{
	if (tabIdx >= SHOP_TAB_COUNT_MAX || dwSlotPos >= OFFLINE_SHOP_HOST_ITEM_MAX_NUM)
	{
		TraceError("Out of Index. tabIdx(%d) must be less than %d. dwSlotPos(%d) must be less than %d", tabIdx, SHOP_TAB_COUNT_MAX, dwSlotPos, OFFLINE_SHOP_HOST_ITEM_MAX_NUM);
		return FALSE;
	}

	*c_ppItemData = &m_aOfflineShoptabs[tabIdx].items[dwSlotPos];

	return TRUE;
}

#ifdef ENABLE_SHOP_OFFLINE_LOCK
void CPythonShop::SetOfflineShopLockIndex(int iLockIndex)
{
	m_iOfflineShopLockIndex = ClampOfflineShopLockIndex(iLockIndex);
}

int CPythonShop::GetOfflineShopLockIndex() const
{
	return m_iOfflineShopLockIndex;
}

BOOL CPythonShop::IsOfflineShopSlotLocked(DWORD dwIndex) const
{
	return IsOfflineShopSlotUnlocked(dwIndex, m_iOfflineShopLockIndex) ? FALSE : TRUE;
}

BOOL CPythonShop::IsOfflineShopItemSpaceLocked(DWORD dwIndex, BYTE bItemSize) const
{
	if (dwIndex >= OFFLINE_SHOP_HOST_ITEM_MAX_NUM)
		return TRUE;

	const BYTE bSafeItemSize = bItemSize > 0 ? bItemSize : 1;
	const int iRow = dwIndex / OFFLINE_SHOP_GRID_WIDTH;
	if (iRow + bSafeItemSize > OFFLINE_SHOP_GRID_HEIGHT)
		return TRUE;

	for (BYTE i = 0; i < bSafeItemSize; ++i)
	{
		const DWORD dwCell = dwIndex + i * OFFLINE_SHOP_GRID_WIDTH;
		if (!IsOfflineShopSlotUnlocked(dwCell, m_iOfflineShopLockIndex))
			return TRUE;
	}

	return FALSE;
}
#endif

#ifdef ENABLE_SHOP_OFFLINE_HISTORY
void CPythonShop::ClearOfflineShopHistory()
{
	m_bOfflineShopHistoryType = OFFLINE_SHOP_HISTORY_TYPE_SELL;
	m_OfflineShopHistory.clear();
}

void CPythonShop::SetOfflineShopHistory(BYTE bType, BYTE bCount, const TPacketGCOfflineShopHistoryItem * c_pHistoryItems)
{
	ClearOfflineShopHistory();
	m_bOfflineShopHistoryType = bType;

	if (!c_pHistoryItems)
		return;

	const BYTE bSafeCount = bCount > OFFLINE_SHOP_HISTORY_MAX_NUM ? OFFLINE_SHOP_HISTORY_MAX_NUM : bCount;
	m_OfflineShopHistory.reserve(bSafeCount);

	for (BYTE i = 0; i < bSafeCount; ++i)
	{
		TOfflineShopHistoryData data;
		data.item = c_pHistoryItems[i].item;
		data.buyerName = c_pHistoryItems[i].szBuyerName;
		data.sellTime = c_pHistoryItems[i].szSellTime;
		m_OfflineShopHistory.push_back(data);
	}
}

BYTE CPythonShop::GetOfflineShopHistoryType() const
{
	return m_bOfflineShopHistoryType;
}

BYTE CPythonShop::GetOfflineShopHistoryCount() const
{
	if (m_OfflineShopHistory.size() > 255)
		return 255;

	return static_cast<BYTE>(m_OfflineShopHistory.size());
}

BOOL CPythonShop::GetOfflineShopHistoryData(DWORD dwIndex, const TOfflineShopHistoryData ** c_ppHistoryData) const
{
	if (dwIndex >= m_OfflineShopHistory.size())
		return FALSE;

	*c_ppHistoryData = &m_OfflineShopHistory[dwIndex];
	return TRUE;
}
#endif

void CPythonShop::ClearOfflineShopStock()
{
	m_OfflineShopItemStock.clear();
}

void CPythonShop::AddOfflineShopItemStock(TItemPos ItemPos, BYTE dwDisplayPos, long long dwPrice)
{
	DelOfflineShopItemStock(ItemPos);

	TShopItemTable SellingItem;
	SellingItem.vnum = 0;
	SellingItem.count = 0;
	SellingItem.pos = ItemPos;
	SellingItem.price = dwPrice;
	SellingItem.display_pos = dwDisplayPos;
	m_OfflineShopItemStock.emplace(ItemPos, SellingItem);
}

void CPythonShop::DelOfflineShopItemStock(TItemPos ItemPos)
{
	if (m_OfflineShopItemStock.end() == m_OfflineShopItemStock.find(ItemPos))
		return;

	m_OfflineShopItemStock.erase(ItemPos);
}

long long CPythonShop::GetOfflineShopItemPrice(TItemPos ItemPos)
{
	TOfflineShopItemStock::iterator itor = m_OfflineShopItemStock.find(ItemPos);

	if (m_OfflineShopItemStock.end() == itor)
		return 0;

	TShopItemTable & rShopItemTable = itor->second;
	return rShopItemTable.price;
}
void CPythonShop::BuildOfflineShop(const char * c_szName, BYTE bTime)
{
	std::vector<TShopItemTable> ItemStock;
	ItemStock.reserve(m_OfflineShopItemStock.size());

	TOfflineShopItemStock::iterator itor = m_OfflineShopItemStock.begin();
	for (; itor != m_OfflineShopItemStock.end(); ++itor)
	{
		ItemStock.push_back(itor->second);
	}

	std::sort(ItemStock.begin(), ItemStock.end(), ItemStockSortFunc());

	CPythonNetworkStream::Instance().SendBuildOfflineShopPacket(c_szName, ItemStock, bTime);
}

BOOL CPythonShop::IsOfflineShop()
{
	return m_isOfflineShop;
}

PyObject * shopIsOfflineShop(PyObject * poSelf, PyObject * poArgs)
{
	CPythonShop & rkShop = CPythonShop::Instance();
	return Py_BuildValue("i", rkShop.IsOfflineShop());
}

#ifdef ENABLE_SHOP_OFFLINE_LOCK
PyObject * shopGetOfflineShopLockIndex(PyObject * poSelf, PyObject * poArgs)
{
	return Py_BuildValue("i", CPythonShop::Instance().GetOfflineShopLockIndex());
}

PyObject * shopIsOfflineShopSlotLocked(PyObject * poSelf, PyObject * poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BuildException();

	if (iIndex < 0)
		return Py_BuildValue("i", TRUE);

	return Py_BuildValue("i", CPythonShop::Instance().IsOfflineShopSlotLocked(static_cast<DWORD>(iIndex)));
}

PyObject * shopIsOfflineShopItemSpaceLocked(PyObject * poSelf, PyObject * poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BuildException();

	int iItemSize;
	if (!PyTuple_GetInteger(poArgs, 1, &iItemSize))
		return Py_BuildException();

	if (iIndex < 0)
		return Py_BuildValue("i", TRUE);

	if (iItemSize < 1)
		iItemSize = 1;

	if (iItemSize > OFFLINE_SHOP_GRID_HEIGHT)
		return Py_BuildValue("i", TRUE);

	return Py_BuildValue("i", CPythonShop::Instance().IsOfflineShopItemSpaceLocked(static_cast<DWORD>(iIndex), static_cast<BYTE>(iItemSize)));
}
#endif

PyObject * shopGetOfflineShopItemID(PyObject * poSelf, PyObject * poArgs)
{
	int nPos;
	if (!PyTuple_GetInteger(poArgs, 0, &nPos))
		return Py_BuildException();

	const TShopItemData * c_pItemData;
	if (CPythonShop::Instance().GetOfflineShopItemData(nPos, &c_pItemData))
		return Py_BuildValue("i", c_pItemData->vnum);

	return Py_BuildValue("i", 0);
}

PyObject * shopGetOfflineShopItemCount(PyObject * poSelf, PyObject * poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BuildException();

	const TShopItemData * c_pItemData;
	if (CPythonShop::Instance().GetOfflineShopItemData(iIndex, &c_pItemData))
		return Py_BuildValue("i", c_pItemData->count);

	return Py_BuildValue("i", 0);
}

PyObject * shopGetOfflineShopItemPrice(PyObject * poSelf, PyObject * poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BuildException();

	const TShopItemData * c_pItemData;
	if (CPythonShop::Instance().GetOfflineShopItemData(iIndex, &c_pItemData))
		return Py_BuildValue("L", c_pItemData->price);

	return Py_BuildValue("i", 0);
}

PyObject * shopGetOfflineShopItemMetinSocket(PyObject * poSelf, PyObject * poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BuildException();
	int iMetinSocketIndex;
	if (!PyTuple_GetInteger(poArgs, 1, &iMetinSocketIndex))
		return Py_BuildException();

	const TShopItemData * c_pItemData;
	if (CPythonShop::Instance().GetOfflineShopItemData(iIndex, &c_pItemData))
		return Py_BuildValue("i", c_pItemData->alSockets[iMetinSocketIndex]);

	return Py_BuildValue("i", 0);
}

PyObject * shopGetOfflineShopItemAttribute(PyObject * poSelf, PyObject * poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BuildException();
	int iAttrSlotIndex;
	if (!PyTuple_GetInteger(poArgs, 1, &iAttrSlotIndex))
		return Py_BuildException();

	if (iAttrSlotIndex >= 0 && iAttrSlotIndex < ITEM_ATTRIBUTE_SLOT_MAX_NUM)
	{
		const TShopItemData * c_pItemData;
		if (CPythonShop::Instance().GetOfflineShopItemData(iIndex, &c_pItemData))
			return Py_BuildValue("ii", c_pItemData->aAttr[iAttrSlotIndex].bType, c_pItemData->aAttr[iAttrSlotIndex].sValue);
	}

	return Py_BuildValue("ii", 0, 0);
}

#ifdef ENABLE_SHOP_OFFLINE_HISTORY
PyObject * shopClearOfflineShopHistory(PyObject * poSelf, PyObject * poArgs)
{
	CPythonShop::Instance().ClearOfflineShopHistory();
	return Py_BuildNone();
}

PyObject * shopGetOfflineShopHistoryCount(PyObject * poSelf, PyObject * poArgs)
{
	return Py_BuildValue("i", CPythonShop::Instance().GetOfflineShopHistoryCount());
}

PyObject * shopGetOfflineShopHistoryType(PyObject * poSelf, PyObject * poArgs)
{
	return Py_BuildValue("i", CPythonShop::Instance().GetOfflineShopHistoryType());
}

PyObject * shopGetOfflineShopHistoryItemID(PyObject * poSelf, PyObject * poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BuildException();

	const CPythonShop::TOfflineShopHistoryData * c_pHistoryData;
	if (CPythonShop::Instance().GetOfflineShopHistoryData(iIndex, &c_pHistoryData))
		return Py_BuildValue("i", c_pHistoryData->item.vnum);

	return Py_BuildValue("i", 0);
}

PyObject * shopGetOfflineShopHistoryItemCount(PyObject * poSelf, PyObject * poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BuildException();

	const CPythonShop::TOfflineShopHistoryData * c_pHistoryData;
	if (CPythonShop::Instance().GetOfflineShopHistoryData(iIndex, &c_pHistoryData))
		return Py_BuildValue("i", c_pHistoryData->item.count);

	return Py_BuildValue("i", 0);
}

PyObject * shopGetOfflineShopHistoryItemPrice(PyObject * poSelf, PyObject * poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BuildException();

	const CPythonShop::TOfflineShopHistoryData * c_pHistoryData;
	if (CPythonShop::Instance().GetOfflineShopHistoryData(iIndex, &c_pHistoryData))
		return Py_BuildValue("L", c_pHistoryData->item.price);

	return Py_BuildValue("i", 0);
}

PyObject * shopGetOfflineShopHistoryItemMetinSocket(PyObject * poSelf, PyObject * poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BuildException();
	int iMetinSocketIndex;
	if (!PyTuple_GetInteger(poArgs, 1, &iMetinSocketIndex))
		return Py_BuildException();

	if (iMetinSocketIndex >= 0 && iMetinSocketIndex < ITEM_SOCKET_SLOT_MAX_NUM)
	{
		const CPythonShop::TOfflineShopHistoryData * c_pHistoryData;
		if (CPythonShop::Instance().GetOfflineShopHistoryData(iIndex, &c_pHistoryData))
			return Py_BuildValue("i", c_pHistoryData->item.alSockets[iMetinSocketIndex]);
	}

	return Py_BuildValue("i", 0);
}

PyObject * shopGetOfflineShopHistoryItemAttribute(PyObject * poSelf, PyObject * poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BuildException();
	int iAttrSlotIndex;
	if (!PyTuple_GetInteger(poArgs, 1, &iAttrSlotIndex))
		return Py_BuildException();

	if (iAttrSlotIndex >= 0 && iAttrSlotIndex < ITEM_ATTRIBUTE_SLOT_MAX_NUM)
	{
		const CPythonShop::TOfflineShopHistoryData * c_pHistoryData;
		if (CPythonShop::Instance().GetOfflineShopHistoryData(iIndex, &c_pHistoryData))
			return Py_BuildValue("ii", c_pHistoryData->item.aAttr[iAttrSlotIndex].bType, c_pHistoryData->item.aAttr[iAttrSlotIndex].sValue);
	}

	return Py_BuildValue("ii", 0, 0);
}

PyObject * shopGetOfflineShopHistoryBuyerName(PyObject * poSelf, PyObject * poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BuildException();

	const CPythonShop::TOfflineShopHistoryData * c_pHistoryData;
	if (CPythonShop::Instance().GetOfflineShopHistoryData(iIndex, &c_pHistoryData))
		return Py_BuildValue("s", c_pHistoryData->buyerName.c_str());

	return Py_BuildValue("s", "");
}

PyObject * shopGetOfflineShopHistorySellTime(PyObject * poSelf, PyObject * poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BuildException();

	const CPythonShop::TOfflineShopHistoryData * c_pHistoryData;
	if (CPythonShop::Instance().GetOfflineShopHistoryData(iIndex, &c_pHistoryData))
		return Py_BuildValue("s", c_pHistoryData->sellTime.c_str());

	return Py_BuildValue("s", "");
}
#endif

PyObject * shopClearOfflineShopStock(PyObject * poSelf, PyObject * poArgs)
{
	CPythonShop::Instance().ClearOfflineShopStock();
	return Py_BuildNone();
}
PyObject * shopAddOfflineShopItemStock(PyObject * poSelf, PyObject * poArgs)
{
	BYTE bItemWindowType;
	if (!PyTuple_GetInteger(poArgs, 0, &bItemWindowType))
		return Py_BuildException();
	WORD wItemSlotIndex;
	if (!PyTuple_GetInteger(poArgs, 1, &wItemSlotIndex))
		return Py_BuildException();
	int iDisplaySlotIndex;
	if (!PyTuple_GetInteger(poArgs, 2, &iDisplaySlotIndex))
		return Py_BuildException();
	
	long long iPrice;
	char * str;
	if (!PyTuple_GetString(poArgs, 3, &str))
		return Py_BuildException();
	
	str_to_numbers(iPrice, str);

	CPythonShop::Instance().AddOfflineShopItemStock(TItemPos(bItemWindowType, wItemSlotIndex), iDisplaySlotIndex, iPrice);
	return Py_BuildNone();
}
PyObject * shopDelOfflineShopItemStock(PyObject * poSelf, PyObject * poArgs)
{
	BYTE bItemWindowType;
	if (!PyTuple_GetInteger(poArgs, 0, &bItemWindowType))
		return Py_BuildException();
	WORD wItemSlotIndex;
	if (!PyTuple_GetInteger(poArgs, 1, &wItemSlotIndex))
		return Py_BuildException();

	CPythonShop::Instance().DelOfflineShopItemStock(TItemPos(bItemWindowType, wItemSlotIndex));
	return Py_BuildNone();
}
PyObject * shopGetOfflineShopItemPrice2(PyObject * poSelf, PyObject * poArgs)
{
	BYTE bItemWindowType;
	if (!PyTuple_GetInteger(poArgs, 0, &bItemWindowType))
		return Py_BuildException();
	WORD wItemSlotIndex;
	if (!PyTuple_GetInteger(poArgs, 1, &wItemSlotIndex))
		return Py_BuildException();

	long long iValue = CPythonShop::Instance().GetOfflineShopItemPrice(TItemPos(bItemWindowType, wItemSlotIndex));
	return Py_BuildValue("L", iValue);
}
PyObject * shopBuildOfflineShop(PyObject * poSelf, PyObject * poArgs)
{
	char * szName;
	if (!PyTuple_GetString(poArgs, 0, &szName))
		return Py_BuildException();

	BYTE bTime;
	if (!PyTuple_GetInteger(poArgs, 1, &bTime))
		return Py_BuildException();

	CPythonShop::Instance().BuildOfflineShop(szName, bTime);
	return Py_BuildNone();
}
#endif


void initshop()
{
	static PyMethodDef s_methods[] =
	{
		// Shop
		{ "Open",						shopOpen,						METH_VARARGS },
		{ "Close",						shopClose,						METH_VARARGS },
		{ "IsOpen",						shopIsOpen,						METH_VARARGS },
		{ "IsPrivateShop",				shopIsPrviateShop,				METH_VARARGS },
		{ "IsMainPlayerPrivateShop",	shopIsMainPlayerPrivateShop,	METH_VARARGS },
		{ "GetItemID",					shopGetItemID,					METH_VARARGS },
		{ "GetItemCount",				shopGetItemCount,				METH_VARARGS },
		{ "GetItemPrice",				shopGetItemPrice,				METH_VARARGS },
		{ "GetItemMetinSocket",			shopGetItemMetinSocket,			METH_VARARGS },
		{ "GetItemAttribute",			shopGetItemAttribute,			METH_VARARGS },
		{ "GetTabCount",				shopGetTabCount,				METH_VARARGS },
		{ "GetTabName",					shopGetTabName,					METH_VARARGS },
		{ "GetTabCoinType",				shopGetTabCoinType,				METH_VARARGS },

		// Private Shop
		{ "ClearPrivateShopStock",		shopClearPrivateShopStock,		METH_VARARGS },
		{ "AddPrivateShopItemStock",	shopAddPrivateShopItemStock,	METH_VARARGS },
		{ "DelPrivateShopItemStock",	shopDelPrivateShopItemStock,	METH_VARARGS },
		{ "GetPrivateShopItemPrice",	shopGetPrivateShopItemPrice,	METH_VARARGS },
		{ "BuildPrivateShop",			shopBuildPrivateShop,			METH_VARARGS },
#ifdef ENABLE_CHEQUE_SYSTEM
		{ "GetItemCheque",				shopGetItemCheque,				METH_VARARGS },
		{ "GetPrivateShopItemCheque",	shopGetPrivateShopItemCheque,	METH_VARARGS },
#endif

#ifdef ENABLE_OFFLINE_SHOP_SYSTEM
		{ "IsOfflineShop",				shopIsOfflineShop,				METH_VARARGS },
#ifdef ENABLE_SHOP_OFFLINE_LOCK
		{ "GetOfflineShopLockIndex",	shopGetOfflineShopLockIndex,	METH_VARARGS },
		{ "IsOfflineShopSlotLocked",	shopIsOfflineShopSlotLocked,	METH_VARARGS },
		{ "IsOfflineShopItemSpaceLocked",shopIsOfflineShopItemSpaceLocked,METH_VARARGS },
#endif
		{ "GetOfflineShopItemID",		shopGetOfflineShopItemID,		METH_VARARGS },
		{ "GetOfflineShopItemCount",	shopGetOfflineShopItemCount,	METH_VARARGS },
		{ "GetOfflineShopItemPrice",	shopGetOfflineShopItemPrice,	METH_VARARGS },
		{ "GetOfflineShopItemMetinSocket",shopGetOfflineShopItemMetinSocket,METH_VARARGS },
		{ "GetOfflineShopItemAttribute",shopGetOfflineShopItemAttribute,METH_VARARGS },
#ifdef ENABLE_SHOP_OFFLINE_HISTORY
		{ "ClearOfflineShopHistory",	shopClearOfflineShopHistory,	METH_VARARGS },
		{ "GetOfflineShopHistoryCount",	shopGetOfflineShopHistoryCount,	METH_VARARGS },
		{ "GetOfflineShopHistoryType",	shopGetOfflineShopHistoryType,	METH_VARARGS },
		{ "GetOfflineShopHistoryItemID",	shopGetOfflineShopHistoryItemID,	METH_VARARGS },
		{ "GetOfflineShopHistoryItemCount",	shopGetOfflineShopHistoryItemCount,	METH_VARARGS },
		{ "GetOfflineShopHistoryItemPrice",	shopGetOfflineShopHistoryItemPrice,	METH_VARARGS },
		{ "GetOfflineShopHistoryItemMetinSocket",	shopGetOfflineShopHistoryItemMetinSocket,	METH_VARARGS },
		{ "GetOfflineShopHistoryItemAttribute",	shopGetOfflineShopHistoryItemAttribute,	METH_VARARGS },
		{ "GetOfflineShopHistoryBuyerName",	shopGetOfflineShopHistoryBuyerName,	METH_VARARGS },
		{ "GetOfflineShopHistorySellTime",	shopGetOfflineShopHistorySellTime,	METH_VARARGS },
#endif
		{ "ClearOfflineShopStock",		shopClearOfflineShopStock,		METH_VARARGS },
		{ "AddOfflineShopItemStock",	shopAddOfflineShopItemStock,	METH_VARARGS },
		{ "DelOfflineShopItemStock",	shopDelOfflineShopItemStock,	METH_VARARGS },
		{ "GetOfflineShopItemPrice2",	shopGetOfflineShopItemPrice2,	METH_VARARGS },
		{ "BuildOfflineShop",			shopBuildOfflineShop,			METH_VARARGS },
#endif


		{ NULL,							NULL,							NULL },
	};
	PyObject * poModule = Py_InitModule("shop", s_methods);

	PyModule_AddIntConstant(poModule, "SHOP_SLOT_COUNT", SHOP_HOST_ITEM_MAX_NUM);
	PyModule_AddIntConstant(poModule, "SHOP_COIN_TYPE_GOLD", SHOP_COIN_TYPE_GOLD);
	PyModule_AddIntConstant(poModule, "SHOP_COIN_TYPE_SECONDARY_COIN", SHOP_COIN_TYPE_SECONDARY_COIN);

#ifdef ENABLE_OFFLINE_SHOP_SYSTEM
	PyModule_AddIntConstant(poModule, "OFFLINE_SHOP_SLOT_COUNT", OFFLINE_SHOP_HOST_ITEM_MAX_NUM);
#ifdef ENABLE_SHOP_OFFLINE_LOCK
	PyModule_AddIntConstant(poModule, "OFFLINE_SHOP_GRID_WIDTH", OFFLINE_SHOP_GRID_WIDTH);
	PyModule_AddIntConstant(poModule, "OFFLINE_SHOP_GRID_HEIGHT", OFFLINE_SHOP_GRID_HEIGHT);
	PyModule_AddIntConstant(poModule, "OFFLINE_SHOP_LOCKED_COLUMN_COUNT", OFFLINE_SHOP_LOCKED_COLUMN_COUNT);
	PyModule_AddIntConstant(poModule, "OFFLINE_SHOP_UNLOCKED_COLUMN_COUNT", OFFLINE_SHOP_UNLOCKED_COLUMN_COUNT);
	PyModule_AddIntConstant(poModule, "OFFLINE_SHOP_LOCK_INDEX_INIT", OFFLINE_SHOP_LOCK_INDEX_INIT);
	PyModule_AddIntConstant(poModule, "OFFLINE_SHOP_LOCK_INDEX_MAX", OFFLINE_SHOP_LOCK_INDEX_MAX);
	PyModule_AddIntConstant(poModule, "OFFLINE_SHOP_UNLOCK_KEY_VNUM", OFFLINE_SHOP_UNLOCK_KEY_VNUM);
#endif
#endif

}
//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec
