#pragma once

#ifdef ENABLE_ITEMSHOP

#include "Packet.h"

class CPythonItemShop : public CSingleton<CPythonItemShop>
{
public:
	CPythonItemShop();
	virtual ~CPythonItemShop();

	void SetWindow(PyObject* poWindow);
	void ClearItems();
	void AddCategory(BYTE bCategory, const char* szName);
	void AddItem(const TItemShopItem& rItem);
	void DeleteItem(DWORD dwID, DWORD dwCategory);
	void SetCoins(DWORD dwCoins);
	void SetEditorFlag(bool bEditor);
	void Open();
	DWORD GetItemDataVersion() const;
	void SetItemDataVersion(DWORD dwDataVersion);

private:
	PyObject* m_poWindow;
	DWORD m_dwItemDataVersion;
};

void inititemshop();

#endif
