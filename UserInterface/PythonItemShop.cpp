#include "StdAfx.h"

#ifdef ENABLE_ITEMSHOP

#include "PythonItemShop.h"
#include "PythonNetworkStream.h"

namespace
{
	bool SetDictionaryUnsignedLong(PyObject* poDictionary, const char* c_szName, DWORD dwValue)
	{
		PyObject* poValue = PyLong_FromUnsignedLong(dwValue);
		if (!poValue)
			return false;

		const int iResult = PyDict_SetItemString(poDictionary, c_szName, poValue);
		Py_DECREF(poValue);
		return iResult == 0;
	}

}

CPythonItemShop::CPythonItemShop() :
	m_poWindow(NULL),
	m_dwItemDataVersion(0)
{
}

CPythonItemShop::~CPythonItemShop()
{
	SetWindow(NULL);
}

void CPythonItemShop::SetWindow(PyObject* poWindow)
{
	if (poWindow == Py_None)
		poWindow = NULL;

	if (m_poWindow != poWindow)
	{
		// 2.2.5: Nowe okno Pythona nie dziedziczy danych poprzedniego widoku ItemShop.
		m_dwItemDataVersion = 0;
	}

	Py_XINCREF(poWindow);
	Py_XDECREF(m_poWindow);
	m_poWindow = poWindow;
}

void CPythonItemShop::ClearItems()
{
	// 2.2.5: Serwer wymusil nowy snapshot; przerwany transfer nie moze pozostawic waznego cache.
	m_dwItemDataVersion = 0;
	if (m_poWindow)
		PyCallClassMemberFunc(m_poWindow, "BINARY_ClearItems", Py_BuildValue("()"));
}

void CPythonItemShop::AddCategory(BYTE bCategory, const char* szName)
{
	if (!m_poWindow || !bCategory || !szName || !szName[0])
		return;

	// 2.2.5: Python tworzy przycisk z nazwy dostarczonej przez autorytatywny GAME.
	PyCallClassMemberFunc(m_poWindow, "BINARY_AddCategory", Py_BuildValue("(is)", static_cast<int>(bCategory), szName));
}

void CPythonItemShop::AddItem(const TItemShopItem& rItem)
{
	if (!m_poWindow)
		return;

	PyObject* poItem = PyDict_New();
	PyObject* poSockets = PyList_New(ITEM_SOCKET_SLOT_MAX_NUM);
	PyObject* poAttributes = PyList_New(ITEM_ATTRIBUTE_SLOT_MAX_NUM);

	if (!poItem || !poSockets || !poAttributes)
	{
		Py_XDECREF(poItem);
		Py_XDECREF(poSockets);
		Py_XDECREF(poAttributes);
		return;
	}

	// 1.1: Przekazujemy opis przedmiotu jako dane, bez formatowania komendy czatu.
	if (!SetDictionaryUnsignedLong(poItem, "id", rItem.id) ||
		!SetDictionaryUnsignedLong(poItem, "category", rItem.category) ||
		!SetDictionaryUnsignedLong(poItem, "vnum", rItem.vnum) ||
		!SetDictionaryUnsignedLong(poItem, "count", rItem.count) ||
		!SetDictionaryUnsignedLong(poItem, "price", rItem.price) ||
		// 2.0: Rabat jest danymi wpisu, aby Python nie odtwarzal ceny z tekstu.
		!SetDictionaryUnsignedLong(poItem, "discount", rItem.discount) ||
		// 1.2.1: Python otrzymuje czas w sekundach bez konwersji przez tekstowy protokol.
		!SetDictionaryUnsignedLong(poItem, "additional_time", rItem.additional_time) ||
		// 2.1: Stan ograniczonej oferty jest przekazywany tylko do prezentacji w Pythonie.
		!SetDictionaryUnsignedLong(poItem, "limited_time", rItem.limited_time) ||
		!SetDictionaryUnsignedLong(poItem, "limited_count", rItem.limited_count) ||
		!SetDictionaryUnsignedLong(poItem, "limited_buy_count", rItem.limited_buy_count))
	{
		Py_DECREF(poItem);
		Py_DECREF(poSockets);
		Py_DECREF(poAttributes);
		return;
	}

	for (int i = 0; i < ITEM_SOCKET_SLOT_MAX_NUM; ++i)
	{
		PyObject* poSocket = PyLong_FromLong(rItem.alSockets[i]);
		if (!poSocket)
		{
			Py_DECREF(poItem);
			Py_DECREF(poSockets);
			Py_DECREF(poAttributes);
			return;
		}

		PyList_SET_ITEM(poSockets, i, poSocket);
	}

	for (int i = 0; i < ITEM_ATTRIBUTE_SLOT_MAX_NUM; ++i)
	{
		PyObject* poAttribute = Py_BuildValue("(ii)", rItem.aAttr[i].bType, rItem.aAttr[i].sValue);
		if (!poAttribute)
		{
			Py_DECREF(poItem);
			Py_DECREF(poSockets);
			Py_DECREF(poAttributes);
			return;
		}

		PyList_SET_ITEM(poAttributes, i, poAttribute);
	}

	if (PyDict_SetItemString(poItem, "sockets", poSockets) != 0 ||
		PyDict_SetItemString(poItem, "attributes", poAttributes) != 0)
	{
		Py_DECREF(poItem);
		Py_DECREF(poSockets);
		Py_DECREF(poAttributes);
		return;
	}

	Py_DECREF(poSockets);
	Py_DECREF(poAttributes);
	PyCallClassMemberFunc(m_poWindow, "BINARY_AddItem", Py_BuildValue("(O)", poItem));
	Py_DECREF(poItem);
}

void CPythonItemShop::DeleteItem(DWORD dwID, DWORD dwCategory)
{
	if (m_poWindow)
		PyCallClassMemberFunc(m_poWindow, "BINARY_DeleteItem", Py_BuildValue("(II)", dwID, dwCategory));
}

void CPythonItemShop::SetCoins(DWORD dwCoins)
{
	if (m_poWindow)
		PyCallClassMemberFunc(m_poWindow, "BINARY_SetCoins", Py_BuildValue("(I)", dwCoins));
}

void CPythonItemShop::SetEditorFlag(bool bEditor)
{
	if (m_poWindow)
		PyCallClassMemberFunc(m_poWindow, "BINARY_SetEditorFlag", Py_BuildValue("(i)", bEditor ? 1 : 0));
}

void CPythonItemShop::Open()
{
	if (m_poWindow)
		PyCallClassMemberFunc(m_poWindow, "BINARY_Open", Py_BuildValue("()"));
}

DWORD CPythonItemShop::GetItemDataVersion() const
{
	return m_dwItemDataVersion;
}

void CPythonItemShop::SetItemDataVersion(DWORD dwDataVersion)
{
	// 2.2.5: GAME wysyla wartosc po wszystkich wpisach, wiec zatwierdzamy tylko niezerowa wersje.
	m_dwItemDataVersion = dwDataVersion;
}

PyObject* itemshopSetWindow(PyObject* poSelf, PyObject* poArgs)
{
	PyObject* poWindow;
	if (!PyTuple_GetObject(poArgs, 0, &poWindow))
		return Py_BuildException();

	CPythonItemShop::Instance().SetWindow(poWindow);
	return Py_BuildNone();
}

PyObject* itemshopSendItemShopManagePacket(PyObject* poSelf, PyObject* poArgs)
{
	int iAction;
	int iID;
	int iCategory;
	int iVnum;
	int iCount;
	int iPrice;
	int iDiscount;
	DWORD dwAdditionalTime;
	DWORD dwLimitedTime;
	DWORD dwLimitedCount;
	DWORD dwLimitedBuyCount;
	if (!PyTuple_GetInteger(poArgs, 0, &iAction) ||
		!PyTuple_GetInteger(poArgs, 1, &iID) ||
		!PyTuple_GetInteger(poArgs, 2, &iCategory) ||
		!PyTuple_GetInteger(poArgs, 3, &iVnum) ||
		!PyTuple_GetInteger(poArgs, 4, &iCount) ||
		!PyTuple_GetInteger(poArgs, 5, &iPrice) ||
		!PyTuple_GetInteger(poArgs, 6, &iDiscount) ||
		!PyTuple_GetUnsignedLong(poArgs, 7, &dwAdditionalTime) ||
		!PyTuple_GetUnsignedLong(poArgs, 8, &dwLimitedTime) ||
		!PyTuple_GetUnsignedLong(poArgs, 9, &dwLimitedCount) ||
		!PyTuple_GetUnsignedLong(poArgs, 10, &dwLimitedBuyCount))
		return Py_BuildException();

	if (iAction < 1 || iAction > 3 || iID < 0 || iCategory < 0 || iVnum < 0 ||
		iCount < 0 || iCount > 255 || iPrice < 0 || iDiscount < 0 || iDiscount > 100)
		return Py_BuildException();

	PyObject* poSockets = PyTuple_GetItem(poArgs, 11);
	PyObject* poAttributes = PyTuple_GetItem(poArgs, 12);
	if (!poSockets || !poAttributes || !PyList_Check(poSockets) || !PyList_Check(poAttributes) ||
		PyList_Size(poSockets) != ITEM_SOCKET_SLOT_MAX_NUM ||
		PyList_Size(poAttributes) != ITEM_ATTRIBUTE_SLOT_MAX_NUM)
		return Py_BuildException();

	TPacketCGItemShopManage manage = {};
	manage.action = static_cast<BYTE>(iAction);
	manage.item.id = static_cast<DWORD>(iID);
	manage.item.category = static_cast<BYTE>(iCategory);
	manage.item.vnum = static_cast<DWORD>(iVnum);
	manage.item.count = static_cast<BYTE>(iCount);
	manage.item.price = static_cast<DWORD>(iPrice);
	// 2.0: GAME ponownie waliduje rabat; klient przenosi go tylko jako dane edytora.
	manage.item.discount = static_cast<BYTE>(iDiscount);
	// 1.2.1: Edycja zachowuje dodatkowy czas skonfigurowany w DB.
	manage.item.additional_time = dwAdditionalTime;
	// 2.1: GAME ignoruje klientowy licznik sprzedanych sztuk przy zapisie, ale kontrakt zachowuje pelne dane wpisu.
	manage.item.limited_time = dwLimitedTime;
	manage.item.limited_count = dwLimitedCount;
	manage.item.limited_buy_count = dwLimitedBuyCount;

	for (int i = 0; i < ITEM_SOCKET_SLOT_MAX_NUM; ++i)
	{
		PyObject* poSocket = PyList_GetItem(poSockets, i);
		if (!poSocket)
			return Py_BuildException();

		const long lSocket = PyInt_AsLong(poSocket);
		if (PyErr_Occurred())
			return Py_BuildException();

		manage.item.alSockets[i] = lSocket;
	}

	for (int i = 0; i < ITEM_ATTRIBUTE_SLOT_MAX_NUM; ++i)
	{
		PyObject* poAttribute = PyList_GetItem(poAttributes, i);
		if (!poAttribute || !PyTuple_Check(poAttribute) || PyTuple_Size(poAttribute) != 2)
			return Py_BuildException();

		const long lType = PyInt_AsLong(PyTuple_GetItem(poAttribute, 0));
		const long lValue = PyInt_AsLong(PyTuple_GetItem(poAttribute, 1));
		if (PyErr_Occurred() || lType < 0 || lType > 255 || lValue < -32768 || lValue > 32767)
			return Py_BuildException();

		manage.item.aAttr[i].bType = static_cast<BYTE>(lType);
		manage.item.aAttr[i].sValue = static_cast<short>(lValue);
	}

	// 1.2: Dane edytora maja wlasny kontrakt binarny zamiast tekstowej komendy czatu.
	CPythonNetworkStream::Instance().SendItemShopManagePacket(manage.action, manage.item);
	return Py_BuildNone();
}

void inititemshop()
{
	static PyMethodDef s_methods[] =
	{
		{ "SetWindow", itemshopSetWindow, METH_VARARGS },
		{ "SendItemShopManagePacket", itemshopSendItemShopManagePacket, METH_VARARGS },
		{ NULL, NULL, NULL },
	};

	PyObject* poModule = Py_InitModule("itemshop", s_methods);
	if (!poModule)
		return;

	PyModule_AddIntConstant(poModule, "EDITOR_ACTION_ADD", 1);
	PyModule_AddIntConstant(poModule, "EDITOR_ACTION_EDIT", 2);
	PyModule_AddIntConstant(poModule, "EDITOR_ACTION_DELETE", 3);
	// 1.2.1: Stale umozliwiaja bezpieczne mapowanie odpowiedzi GAME na popup.
	PyModule_AddIntConstant(poModule, "ERROR_NOT_ENOUGH_COINS", ITEMSHOP_ERROR_NOT_ENOUGH_COINS);
	PyModule_AddIntConstant(poModule, "ERROR_INVENTORY_FULL", ITEMSHOP_ERROR_INVENTORY_FULL);
	PyModule_AddIntConstant(poModule, "ERROR_WARP", ITEMSHOP_ERROR_WARP);
	PyModule_AddIntConstant(poModule, "ERROR_NON_EDITOR", ITEMSHOP_ERROR_NON_EDITOR);
	PyModule_AddIntConstant(poModule, "ERROR_COUNT", ITEMSHOP_ERROR_COUNT);
	PyModule_AddIntConstant(poModule, "ERROR_UNKNOWN_ERROR", ITEMSHOP_ERROR_UNKNOWN_ERROR);
	// 2.1: Popup rozroznia limit nakladu i termin oferty.
	PyModule_AddIntConstant(poModule, "ERROR_SOLD_OUT", ITEMSHOP_ERROR_SOLD_OUT);
	PyModule_AddIntConstant(poModule, "ERROR_EXPIRED", ITEMSHOP_ERROR_EXPIRED);
}

#endif
