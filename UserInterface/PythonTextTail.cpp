//
//
#include "stdafx.h"
#ifdef ENABLE_STEPTIMER_FPS
#include "../EterBase/StepTimer.h"
#endif
#include "InstanceBase.h"
#include "resource.h"
#include "PythonTextTail.h"
#include "PythonCharacterManager.h"
#include "PythonGuild.h"
#include "Locale.h"
#include "MarkManager.h"
#include "PythonSystem.h"
#ifdef ENABLE_GUILD_ICON_LEADER
#include "../eterLib/GrpImageInstance.h"
#include "../eterLib/ResourceManager.h"
#endif

const D3DXCOLOR c_TextTail_Player_Color = D3DXCOLOR(1.0f, 1.0f, 1.0f, 1.0f);
const D3DXCOLOR c_TextTail_Monster_Color = D3DXCOLOR(1.0f, 0.0f, 0.0f, 1.0f);
const D3DXCOLOR c_TextTail_Item_Color = D3DXCOLOR(1.0f, 1.0f, 1.0f, 1.0f);
const D3DXCOLOR c_TextTail_Chat_Color = D3DXCOLOR(1.0f, 1.0f, 1.0f, 1.0f);
const D3DXCOLOR c_TextTail_Info_Color = D3DXCOLOR(1.0f, 0.785f, 0.785f, 1.0f);
const D3DXCOLOR c_TextTail_Guild_Name_Color = 0xFFEFD3FF;
#ifdef ENABLE_CZAS_RUDY
const D3DXCOLOR c_TextTail_Ore_Timer_Color = D3DXCOLOR(0.96f, 0.89f, 0.72f, 1.0f);
#endif
const float c_TextTail_Name_Position = -10.0f;
const float c_fxMarkPosition = 1.5f;
const float c_fyGuildNamePosition = 15.0f;
const float c_fyMarkPosition = 15.0f + 11.0f;
const int c_iTextTailCollisionGridCellWidth = 128;
const int c_iTextTailCollisionGridCellHeight = 32;
#ifdef ENABLE_GUILD_ICON_LEADER
const char * c_szGuildLeaderIconFileName = "d:/ymir work/ui/game/guild/leader_icon.png";
const float c_fxGuildLeaderIconSpacing = 2.0f;
#endif
BOOL bPKTitleEnable = TRUE;

int TextTail_GetCollisionGridPosition(float fPosition, int iCellSize, int iCellCount)
{
	if (fPosition <= 0.0f)
		return 0;

	const int iPosition = int(fPosition) / iCellSize;
	if (iPosition >= iCellCount)
		return iCellCount - 1;

	return iPosition;
}

// TEXTTAIL_LIVINGTIME_CONTROL
long gs_TextTail_LivingTime = 5000;

long TextTail_GetLivingTime()
{
	assert(gs_TextTail_LivingTime>1000);
	return gs_TextTail_LivingTime;
}

void TextTail_SetLivingTime(long livingTime)
{
	gs_TextTail_LivingTime = livingTime;
}
// END_OF_TEXTTAIL_LIVINGTIME_CONTROL

CGraphicText * ms_pFont = NULL;
#ifdef NEW_FONT_UI_GAME
CGraphicText * ms_pNPCNameFont = NULL;

struct TMobNameStyle
{
	CGraphicText* pFont;
	DWORD dwColor;
};

typedef std::map<DWORD, TMobNameStyle> TMobNameStyleMap;
TMobNameStyleMap ms_mapMobNameStyles;
#endif
#ifdef ENABLE_CZAS_RUDY
CGraphicText * ms_pOreTimerFont = NULL;

namespace
{
	const char* GetOreTimerFormat()
	{
		static bool s_isLoaded = false;
		static std::string s_stFormat = "Pozosta\xC5\x82y Czas: %s";

		if (!s_isLoaded)
		{
			s_isLoaded = true;

			PyObject* pyLocaleInfo = PyImport_ImportModule("localeInfo");
			if (pyLocaleInfo)
			{
				PyObject* pyAttr = PyObject_GetAttrString(pyLocaleInfo, "TIME_TXT_RUDA");
				if (pyAttr)
				{
#if PY_MAJOR_VERSION >= 3
					if (PyUnicode_Check(pyAttr))
					{
						PyObject* pyUtf8 = PyUnicode_AsUTF8String(pyAttr);
						if (pyUtf8)
						{
							const char* c_szValue = PyBytes_AsString(pyUtf8);
							if (c_szValue && c_szValue[0] != '\0')
								s_stFormat = c_szValue;
							Py_DECREF(pyUtf8);
						}
					}
#else
					if (PyString_Check(pyAttr))
					{
						const char* c_szValue = PyString_AsString(pyAttr);
						if (c_szValue && c_szValue[0] != '\0')
							s_stFormat = c_szValue;
					}
					else if (PyUnicode_Check(pyAttr))
					{
						PyObject* pyUtf8 = PyUnicode_AsUTF8String(pyAttr);
						if (pyUtf8)
						{
							const char* c_szValue = PyString_AsString(pyUtf8);
							if (c_szValue && c_szValue[0] != '\0')
								s_stFormat = c_szValue;
							Py_DECREF(pyUtf8);
						}
					}
#endif
					Py_DECREF(pyAttr);
				}
				Py_DECREF(pyLocaleInfo);
			}

			PyErr_Clear();
		}

		return s_stFormat.c_str();
	}
}
#endif

#ifdef ENABLE_TEXT_SHADOW
namespace
{
	void ApplyTextTailOutline(CGraphicTextInstance* pTextInstance)
	{
		if (!pTextInstance)
			return;

		pTextInstance->SetOutline(CPythonSystem::Instance().GetTextShadowMode());
	}
}
#endif

void CPythonTextTail::GetInfo(std::string* pstInfo)
{
	char szInfo[256];
	sprintf(szInfo, "TextTail: ChatTail %d, ChrTail (Map %d, List %d), ItemTail (Map %d, List %d), Pool %d",
		m_ChatTailMap.size(),
		m_CharacterTextTailMap.size(), m_CharacterTextTailList.size(),
		m_ItemTextTailMap.size(), m_ItemTextTailList.size(),
		m_TextTailPool.GetCapacity());

	pstInfo->append(szInfo);
}

void CPythonTextTail::UpdateAllTextTail()
{
	CInstanceBase * pInstance = CPythonCharacterManager::Instance().GetMainInstancePtr();
	if (pInstance)
	{
		TPixelPosition pixelPos;
		pInstance->NEW_GetPixelPosition(&pixelPos);

		TTextTailMap::iterator itorMap;

		for (itorMap = m_CharacterTextTailMap.begin(); itorMap != m_CharacterTextTailMap.end(); ++itorMap)
		{
			UpdateDistance(pixelPos, itorMap->second);
		}

		for (itorMap = m_ItemTextTailMap.begin(); itorMap != m_ItemTextTailMap.end(); ++itorMap)
		{
			UpdateDistance(pixelPos, itorMap->second);
		}

		for (TChatTailMap::iterator itorChat=m_ChatTailMap.begin(); itorChat!=m_ChatTailMap.end(); ++itorChat)
		{
			UpdateDistance(pixelPos, itorChat->second);

			if (itorChat->second->bNameFlag)
			{
				DWORD dwVID = itorChat->first;
				ShowCharacterTextTail(dwVID);
			}
		}
	}
}

void CPythonTextTail::UpdateShowingTextTail()
{
	TTextTailList::iterator itor;

	for (itor = m_ItemTextTailList.begin(); itor != m_ItemTextTailList.end(); ++itor)
	{
		UpdateTextTail(*itor);
	}

	for (TChatTailMap::iterator itorChat=m_ChatTailMap.begin(); itorChat!=m_ChatTailMap.end(); ++itorChat)
	{
		UpdateTextTail(itorChat->second);
	}

#ifdef ENABLE_CZAS_RUDY
	for (itor = m_CharacterTextTailList.begin(); itor != m_CharacterTextTailList.end(); ++itor)
	{
		RefreshOreTimerText(*itor);
	}
#endif

	for (itor = m_CharacterTextTailList.begin(); itor != m_CharacterTextTailList.end(); ++itor)
	{
		TTextTail * pTextTail = *itor;
		UpdateTextTail(pTextTail);

		TChatTailMap::iterator itor = m_ChatTailMap.find(pTextTail->dwVirtualID);
		if (m_ChatTailMap.end() != itor)
		{
			TTextTail * pChatTail = itor->second;
			if (pChatTail->bNameFlag)
			{
				pTextTail->y = pChatTail->y - 17.0f;
			}
		}
	}
}

void CPythonTextTail::UpdateTextTail(TTextTail * pTextTail)
{
	if (!pTextTail->pOwner)
		return;

	/////

	CPythonGraphic & rpyGraphic = CPythonGraphic::Instance();
	rpyGraphic.Identity();

	const D3DXVECTOR3 & c_rv3Position = pTextTail->pOwner->GetPosition();
	rpyGraphic.ProjectPosition(c_rv3Position.x,
							   c_rv3Position.y,
							   c_rv3Position.z + pTextTail->fHeight,
							   &pTextTail->x,
							   &pTextTail->y,
							   &pTextTail->z);

	pTextTail->x = floorf(pTextTail->x);
	pTextTail->y = floorf(pTextTail->y);

	if (pTextTail->fDistanceFromPlayer < 1300.0f)
	{
		pTextTail->z = 0.0f;
	}
	else
	{
		pTextTail->z = pTextTail->z * CPythonGraphic::Instance().GetOrthoDepth() * -1.0f;
		pTextTail->z += 10.0f;
	}
}

#ifdef ENABLE_CZAS_RUDY
void CPythonTextTail::RefreshOreTimerText(TTextTail* pTextTail)
{
	if (!pTextTail || !pTextTail->pTextInstance)
		return;

	CInstanceBase* pCharacterInstance = CPythonCharacterManager::Instance().GetInstancePtr(pTextTail->dwVirtualID);
	if (!pCharacterInstance || !pCharacterInstance->IsResource())
	{
		if (pTextTail->pOreTimerTextInstance)
		{
			CGraphicTextInstance::Delete(pTextTail->pOreTimerTextInstance);
			pTextTail->pOreTimerTextInstance = NULL;
		}

		pTextTail->dwLastOreRemainSec = 0xFFFFFFFF;
		pTextTail->bHasOreTimerText = false;
		return;
	}

	const DWORD dwRemainSec = pCharacterInstance->GetOreMiningRemainSeconds();
	if (dwRemainSec == 0)
	{
		if (pTextTail->pOreTimerTextInstance)
		{
			CGraphicTextInstance::Delete(pTextTail->pOreTimerTextInstance);
			pTextTail->pOreTimerTextInstance = NULL;
		}

		pTextTail->dwLastOreRemainSec = 0xFFFFFFFF;
		pTextTail->bHasOreTimerText = false;
		return;
	}

	if (pTextTail->bHasOreTimerText && pTextTail->dwLastOreRemainSec == dwRemainSec)
		return;

	char szRemain[32];
	sprintf_s(szRemain, sizeof(szRemain), "%um %us", dwRemainSec / 60, dwRemainSec % 60);

	std::string stTimerText = GetOreTimerFormat();
	const std::string::size_type nPos = stTimerText.find("%s");
	if (nPos != std::string::npos)
		stTimerText.replace(nPos, 2, szRemain);
	else
		stTimerText += szRemain;

	if (!pTextTail->pOreTimerTextInstance)
	{
		pTextTail->pOreTimerTextInstance = CGraphicTextInstance::New();
		pTextTail->pOreTimerTextInstance->SetHorizonalAlign(CGraphicTextInstance::HORIZONTAL_ALIGN_CENTER);
		pTextTail->pOreTimerTextInstance->SetTextPointer(ms_pOreTimerFont ? ms_pOreTimerFont : ms_pFont);
#ifdef ENABLE_TEXT_SHADOW
		ApplyTextTailOutline(pTextTail->pOreTimerTextInstance);
#endif
	}

	pTextTail->pOreTimerTextInstance->SetValue(stTimerText.c_str());
	pTextTail->pOreTimerTextInstance->SetColor(c_TextTail_Ore_Timer_Color.r, c_TextTail_Ore_Timer_Color.g, c_TextTail_Ore_Timer_Color.b);
	pTextTail->pOreTimerTextInstance->Update();

	pTextTail->dwLastOreRemainSec = dwRemainSec;
	pTextTail->bHasOreTimerText = true;
}
#endif

void CPythonTextTail::ArrangeTextTail()
{
	TTextTailList::iterator itor;

#ifdef ENABLE_STEPTIMER_FPS
	DWORD dwTime = static_cast<DWORD>(DX::StepTimer::instance().GetTotalMillieSeconds());
#else
	DWORD dwTime = CTimer::Instance().GetCurrentMillisecond();
#endif
	long lScreenWidth = UI::CWindowManager::Instance().GetScreenWidth();
	long lScreenHeight = UI::CWindowManager::Instance().GetScreenHeight();
	if (lScreenWidth < 1)
		lScreenWidth = 1;
	if (lScreenHeight < 1)
		lScreenHeight = 1;

	const int iGridColumnCount = int((lScreenWidth + c_iTextTailCollisionGridCellWidth - 1) / c_iTextTailCollisionGridCellWidth);
	const int iGridRowCount = int((lScreenHeight + c_iTextTailCollisionGridCellHeight - 1) / c_iTextTailCollisionGridCellHeight);
	const int iGridCellCount = iGridColumnCount * iGridRowCount;

	if (m_iItemTextTailGridColumnCount != iGridColumnCount || m_iItemTextTailGridRowCount != iGridRowCount)
	{
		m_ItemTextTailCollisionGrid.clear();
		m_ItemTextTailCollisionGrid.resize(iGridCellCount);
		m_iItemTextTailGridColumnCount = iGridColumnCount;
		m_iItemTextTailGridRowCount = iGridRowCount;
	}
	else
	{
		for (TTextTailGrid::iterator itorGrid = m_ItemTextTailCollisionGrid.begin(); itorGrid != m_ItemTextTailCollisionGrid.end(); ++itorGrid)
			itorGrid->clear();
	}

	DWORD dwArrangeOrder = 0;
	DWORD dwCollisionQueryGeneration = 0;
	for (itor = m_ItemTextTailList.begin(); itor != m_ItemTextTailList.end(); ++itor)
	{
		TTextTail * pTextTail = *itor;
		pTextTail->dwArrangeOrder = dwArrangeOrder++;
		pTextTail->dwCollisionQueryGeneration = 0;
	}

	for (itor = m_ItemTextTailList.begin(); itor != m_ItemTextTailList.end(); ++itor)
	{
		TTextTail * pInsertTextTail = *itor;

		int yTemp = 5;
		int LimitCount = 0;

		while (LimitCount < 20)
		{
			const int iStartColumn = TextTail_GetCollisionGridPosition(pInsertTextTail->x + pInsertTextTail->xStart, c_iTextTailCollisionGridCellWidth, iGridColumnCount);
			const int iEndColumn = TextTail_GetCollisionGridPosition(pInsertTextTail->x + pInsertTextTail->xEnd, c_iTextTailCollisionGridCellWidth, iGridColumnCount);
			const int iStartRow = TextTail_GetCollisionGridPosition(pInsertTextTail->y + pInsertTextTail->yStart, c_iTextTailCollisionGridCellHeight, iGridRowCount);
			const int iEndRow = TextTail_GetCollisionGridPosition(pInsertTextTail->y + pInsertTextTail->yEnd, c_iTextTailCollisionGridCellHeight, iGridRowCount);

			++dwCollisionQueryGeneration;
			TTextTail * pFirstCollisionTextTail = NULL;

			for (int iRow = iStartRow; iRow <= iEndRow; ++iRow)
			{
				for (int iColumn = iStartColumn; iColumn <= iEndColumn; ++iColumn)
				{
					TTextTailVector & rGridCell = m_ItemTextTailCollisionGrid[iRow * iGridColumnCount + iColumn];
					for (TTextTailVector::iterator itorCompare = rGridCell.begin(); itorCompare != rGridCell.end(); ++itorCompare)
					{
						TTextTail * pCompareTextTail = *itorCompare;
						if (pCompareTextTail->dwCollisionQueryGeneration == dwCollisionQueryGeneration)
							continue;

						pCompareTextTail->dwCollisionQueryGeneration = dwCollisionQueryGeneration;
						if (!isIn(pInsertTextTail, pCompareTextTail))
							continue;

						if (!pFirstCollisionTextTail || pCompareTextTail->dwArrangeOrder < pFirstCollisionTextTail->dwArrangeOrder)
							pFirstCollisionTextTail = pCompareTextTail;
					}
				}
			}

			if (!pFirstCollisionTextTail)
				break;

			pInsertTextTail->y = pFirstCollisionTextTail->y + pFirstCollisionTextTail->yEnd + yTemp;
			++LimitCount;
		}

		const int iStartColumn = TextTail_GetCollisionGridPosition(pInsertTextTail->x + pInsertTextTail->xStart, c_iTextTailCollisionGridCellWidth, iGridColumnCount);
		const int iEndColumn = TextTail_GetCollisionGridPosition(pInsertTextTail->x + pInsertTextTail->xEnd, c_iTextTailCollisionGridCellWidth, iGridColumnCount);
		const int iStartRow = TextTail_GetCollisionGridPosition(pInsertTextTail->y + pInsertTextTail->yStart, c_iTextTailCollisionGridCellHeight, iGridRowCount);
		const int iEndRow = TextTail_GetCollisionGridPosition(pInsertTextTail->y + pInsertTextTail->yEnd, c_iTextTailCollisionGridCellHeight, iGridRowCount);

		for (int iRow = iStartRow; iRow <= iEndRow; ++iRow)
		{
			for (int iColumn = iStartColumn; iColumn <= iEndColumn; ++iColumn)
				m_ItemTextTailCollisionGrid[iRow * iGridColumnCount + iColumn].push_back(pInsertTextTail);
		}

		if (pInsertTextTail->pOwnerTextInstance)
		{
#ifdef ENABLE_TEXT_SHADOW
			ApplyTextTailOutline(pInsertTextTail->pOwnerTextInstance);
			ApplyTextTailOutline(pInsertTextTail->pTextInstance);
#endif
			pInsertTextTail->pOwnerTextInstance->SetPosition(pInsertTextTail->x, pInsertTextTail->y, pInsertTextTail->z);
			pInsertTextTail->pOwnerTextInstance->Update();

			pInsertTextTail->pTextInstance->SetColor(pInsertTextTail->Color.r, pInsertTextTail->Color.g, pInsertTextTail->Color.b);
			pInsertTextTail->pTextInstance->SetPosition(pInsertTextTail->x, pInsertTextTail->y + 15.0f, pInsertTextTail->z);
			pInsertTextTail->pTextInstance->Update();

		}
		else
		{
#ifdef ENABLE_TEXT_SHADOW
			ApplyTextTailOutline(pInsertTextTail->pTextInstance);
#endif
			pInsertTextTail->pTextInstance->SetColor(pInsertTextTail->Color.r, pInsertTextTail->Color.g, pInsertTextTail->Color.b);
			pInsertTextTail->pTextInstance->SetPosition(pInsertTextTail->x, pInsertTextTail->y, pInsertTextTail->z);
			pInsertTextTail->pTextInstance->Update();

		}
	}

	for (itor = m_CharacterTextTailList.begin(); itor != m_CharacterTextTailList.end(); ++itor)
	{
		TTextTail * pTextTail = *itor;

		float fxAdd = 0.0f;

		CGraphicMarkInstance * pMarkInstance = pTextTail->pMarkInstance;
		CGraphicTextInstance * pGuildNameInstance = pTextTail->pGuildNameTextInstance;
		if (pMarkInstance && pGuildNameInstance)
		{
#ifdef ENABLE_TEXT_SHADOW
			ApplyTextTailOutline(pGuildNameInstance);
#endif
			int iWidth, iHeight;
			int iImageHalfSize = pMarkInstance->GetWidth()/2 + c_fxMarkPosition;
			pGuildNameInstance->GetTextSize(&iWidth, &iHeight);

			const float fMarkX = pTextTail->x - iWidth/2 - iImageHalfSize;
			const float fMarkY = pTextTail->y - c_fyMarkPosition;
			pMarkInstance->SetPosition(fMarkX, fMarkY);
#ifdef natek_fix74
			pMarkInstance->SetDepth(pTextTail->z);
#endif
#ifdef ENABLE_GUILD_ICON_LEADER
			if (pTextTail->pGuildLeaderIconInstance)
			{
				const int iMarkHeight = pMarkInstance->GetHeight() ? pMarkInstance->GetHeight() : 12;
				const int iLeaderIconWidth = pTextTail->pGuildLeaderIconInstance->GetWidth();
				const int iLeaderIconHeight = pTextTail->pGuildLeaderIconInstance->GetHeight();
				pTextTail->pGuildLeaderIconInstance->SetPosition(
					fMarkX - iLeaderIconWidth - c_fxGuildLeaderIconSpacing,
					fMarkY + float(iMarkHeight - iLeaderIconHeight) / 2.0f);
			}
#endif

			pGuildNameInstance->SetPosition(pTextTail->x + iImageHalfSize, pTextTail->y - c_fyGuildNamePosition, pTextTail->z);
			pGuildNameInstance->Update();
		}

		int iNameWidth, iNameHeight;
		pTextTail->pTextInstance->GetTextSize(&iNameWidth, &iNameHeight);

		CGraphicTextInstance * pTitle = pTextTail->pTitleTextInstance;
		if (pTitle)
		{
#ifdef ENABLE_TEXT_SHADOW
			ApplyTextTailOutline(pTitle);
#endif
			int iTitleWidth, iTitleHeight;
			pTitle->GetTextSize(&iTitleWidth, &iTitleHeight);

			fxAdd = 8.0f;

			if (GetDefaultCodePage() == CP_ARABIC)
				pTitle->SetPosition(pTextTail->x - (iNameWidth / 2) - iTitleWidth - 4.0f, pTextTail->y, pTextTail->z);
			else
				pTitle->SetPosition(pTextTail->x - (iNameWidth / 2) + 0.0f, pTextTail->y, pTextTail->z); // @fixme036

			pTitle->Update();

			CGraphicTextInstance * pLevel = pTextTail->pLevelTextInstance;
			if (pLevel)
			{
#ifdef ENABLE_TEXT_SHADOW
				ApplyTextTailOutline(pLevel);
#endif
				int iLevelWidth, iLevelHeight;
				pLevel->GetTextSize(&iLevelWidth, &iLevelHeight);

				if( GetDefaultCodePage() == CP_ARABIC )
					pLevel->SetPosition(pTextTail->x - (iNameWidth / 2) - iLevelWidth - iTitleWidth - 8.0f, pTextTail->y, pTextTail->z);
				else
					pLevel->SetPosition(pTextTail->x - (iNameWidth / 2) - iTitleWidth, pTextTail->y, pTextTail->z);

				pLevel->Update();
			}
		}
		else
		{
			fxAdd = 4.0f;

			CGraphicTextInstance * pLevel = pTextTail->pLevelTextInstance;
			if (pLevel)
			{
#ifdef ENABLE_TEXT_SHADOW
				ApplyTextTailOutline(pLevel);
#endif
				int iLevelWidth, iLevelHeight;
				pLevel->GetTextSize(&iLevelWidth, &iLevelHeight);

				if (GetDefaultCodePage() == CP_ARABIC)
					pLevel->SetPosition(pTextTail->x - (iNameWidth / 2) - iLevelWidth - 4.0f, pTextTail->y, pTextTail->z);
				else
					pLevel->SetPosition(pTextTail->x - (iNameWidth / 2) - 2.0f, pTextTail->y, pTextTail->z); // @fixme036

				pLevel->Update();
			}
		}

#ifdef ENABLE_TEXT_SHADOW
		ApplyTextTailOutline(pTextTail->pTextInstance);
#endif
		pTextTail->pTextInstance->SetColor(pTextTail->Color.r, pTextTail->Color.g, pTextTail->Color.b);
		pTextTail->pTextInstance->SetPosition(pTextTail->x + fxAdd, pTextTail->y, pTextTail->z);
		pTextTail->pTextInstance->Update();
#ifdef ENABLE_CZAS_RUDY
		if (pTextTail->bHasOreTimerText && pTextTail->pOreTimerTextInstance)
		{
			int iTimerWidth = 0, iTimerHeight = 0;
			pTextTail->pOreTimerTextInstance->GetTextSize(&iTimerWidth, &iTimerHeight);
			pTextTail->pOreTimerTextInstance->SetPosition(pTextTail->x + fxAdd, pTextTail->y - float(iTimerHeight + 20), pTextTail->z);
			pTextTail->pOreTimerTextInstance->Update();
		}
#endif
	}

	for (TChatTailMap::iterator itorChat=m_ChatTailMap.begin(); itorChat!=m_ChatTailMap.end();)
	{
		TTextTail * pTextTail = itorChat->second;

		if (pTextTail->LivingTime < dwTime)
		{
			DeleteTextTail(pTextTail);
			itorChat = m_ChatTailMap.erase(itorChat);
			continue;
		}
		else
			++itorChat;

#ifdef ENABLE_TEXT_SHADOW
		ApplyTextTailOutline(pTextTail->pTextInstance);
#endif
		pTextTail->pTextInstance->SetColor(pTextTail->Color);
		pTextTail->pTextInstance->SetPosition(pTextTail->x, pTextTail->y, pTextTail->z);
		pTextTail->pTextInstance->Update();
	}
}

void CPythonTextTail::Render()
{
	TTextTailList::iterator itor;

	for (itor = m_CharacterTextTailList.begin(); itor != m_CharacterTextTailList.end(); ++itor)
	{
		TTextTail * pTextTail = *itor;
		pTextTail->pTextInstance->Render();
		if (pTextTail->pMarkInstance && pTextTail->pGuildNameTextInstance)
		{
			pTextTail->pMarkInstance->Render();
#ifdef ENABLE_GUILD_ICON_LEADER
			if (pTextTail->pGuildLeaderIconInstance)
				pTextTail->pGuildLeaderIconInstance->Render();
#endif
			pTextTail->pGuildNameTextInstance->Render();
		}
		if (pTextTail->pTitleTextInstance)
		{
			pTextTail->pTitleTextInstance->Render();
		}
		if (pTextTail->pLevelTextInstance)
		{
			pTextTail->pLevelTextInstance->Render();
		}
#ifdef ENABLE_CZAS_RUDY
		if (pTextTail->bHasOreTimerText && pTextTail->pOreTimerTextInstance)
		{
			pTextTail->pOreTimerTextInstance->Render();
		}
#endif
	}

	for (itor = m_ItemTextTailList.begin(); itor != m_ItemTextTailList.end(); ++itor)
	{
		TTextTail * pTextTail = *itor;

		RenderTextTailBox(pTextTail);
		pTextTail->pTextInstance->Render();
		if (pTextTail->pOwnerTextInstance)
			pTextTail->pOwnerTextInstance->Render();
	}

	for (TChatTailMap::iterator itorChat = m_ChatTailMap.begin(); itorChat!=m_ChatTailMap.end(); ++itorChat)
	{
		TTextTail * pTextTail = itorChat->second;
		if (pTextTail->pOwner->isShow())
			RenderTextTailName(pTextTail);
	}
}

void CPythonTextTail::RenderTextTailBox(TTextTail * pTextTail)
{
	CPythonGraphic::Instance().SetDiffuseColor(0.0f, 0.0f, 0.0f, 1.0f);
	CPythonGraphic::Instance().RenderBox2d(pTextTail->x + pTextTail->xStart,
										   pTextTail->y + pTextTail->yStart,
										   pTextTail->x + pTextTail->xEnd,
										   pTextTail->y + pTextTail->yEnd,
										   pTextTail->z);

	CPythonGraphic::Instance().SetDiffuseColor(0.0f, 0.0f, 0.0f, 0.3f);
	CPythonGraphic::Instance().RenderBar2d(pTextTail->x + pTextTail->xStart,
										   pTextTail->y + pTextTail->yStart,
										   pTextTail->x + pTextTail->xEnd,
										   pTextTail->y + pTextTail->yEnd,
										   pTextTail->z);
}

void CPythonTextTail::RenderTextTailName(TTextTail * pTextTail)
{
	pTextTail->pTextInstance->Render();
}

void CPythonTextTail::HideAllTextTail()
{
	for (TTextTailList::iterator itor = m_CharacterTextTailList.begin(); itor != m_CharacterTextTailList.end(); ++itor)
		(*itor)->bVisible = FALSE;
	for (TTextTailList::iterator itor = m_ItemTextTailList.begin(); itor != m_ItemTextTailList.end(); ++itor)
		(*itor)->bVisible = FALSE;

	m_CharacterTextTailList.clear();
	m_ItemTextTailList.clear();
}

void CPythonTextTail::UpdateDistance(const TPixelPosition & c_rCenterPosition, TTextTail * pTextTail)
{
	const D3DXVECTOR3 & c_rv3Position = pTextTail->pOwner->GetPosition();
	D3DXVECTOR2 v2Distance(c_rv3Position.x - c_rCenterPosition.x, -c_rv3Position.y - c_rCenterPosition.y);
	pTextTail->fDistanceFromPlayer = D3DXVec2Length(&v2Distance);
}

void CPythonTextTail::ShowAllTextTail()
{
	TTextTailMap::iterator itor;
	for (itor = m_CharacterTextTailMap.begin(); itor != m_CharacterTextTailMap.end(); ++itor)
	{
		TTextTail * pTextTail = itor->second;
		if (pTextTail->fDistanceFromPlayer < 3500.0f)
			ShowCharacterTextTail(itor->first);
	}
	for (itor = m_ItemTextTailMap.begin(); itor != m_ItemTextTailMap.end(); ++itor)
	{
		TTextTail * pTextTail = itor->second;
		if (pTextTail->fDistanceFromPlayer < 3500.0f)
			ShowItemTextTail(itor->first);
	}
}

void CPythonTextTail::ShowCharacterTextTail(DWORD VirtualID)
{
	TTextTailMap::iterator itor = m_CharacterTextTailMap.find(VirtualID);

	if (m_CharacterTextTailMap.end() == itor)
		return;

	TTextTail * pTextTail = itor->second;

	if (pTextTail->bVisible)
		return;

	if (!pTextTail->pOwner->isShow())
		return;

	CInstanceBase * pInstance = CPythonCharacterManager::Instance().GetInstancePtr(pTextTail->dwVirtualID);
	if (!pInstance)
		return;

	if (pInstance->IsGuildWall())
		return;

	if (pInstance->CanPickInstance())
	{
		pTextTail->bVisible = TRUE;
		m_CharacterTextTailList.push_back(pTextTail);
	}
}

void CPythonTextTail::ShowItemTextTail(DWORD VirtualID)
{
	TTextTailMap::iterator itor = m_ItemTextTailMap.find(VirtualID);

	if (m_ItemTextTailMap.end() == itor)
		return;

	TTextTail * pTextTail = itor->second;

	if (pTextTail->bVisible)
		return;

	pTextTail->bVisible = TRUE;
	m_ItemTextTailList.push_back(pTextTail);
}

bool CPythonTextTail::isIn(CPythonTextTail::TTextTail * pSource, CPythonTextTail::TTextTail * pTarget)
{
	float x1Source = pSource->x + pSource->xStart;
	float y1Source = pSource->y + pSource->yStart;
	float x2Source = pSource->x + pSource->xEnd;
	float y2Source = pSource->y + pSource->yEnd;
	float x1Target = pTarget->x + pTarget->xStart;
	float y1Target = pTarget->y + pTarget->yStart;
	float x2Target = pTarget->x + pTarget->xEnd;
	float y2Target = pTarget->y + pTarget->yEnd;

	if (x1Source <= x2Target && x2Source >= x1Target &&
	    y1Source <= y2Target && y2Source >= y1Target)
	{
		return true;
	}

	return false;
}

void CPythonTextTail::RegisterCharacterTextTail(DWORD dwGuildID, DWORD dwVirtualID, const D3DXCOLOR & c_rColor, float fAddHeight
#ifdef ENABLE_GUILD_ICON_LEADER
	, bool bGuildLeader
#endif
)
{
	CInstanceBase * pCharacterInstance = CPythonCharacterManager::Instance().GetInstancePtr(dwVirtualID);

	if (!pCharacterInstance)
		return;

	CGraphicText* pkNameFont = ms_pFont;
	D3DXCOLOR cNameColor = c_rColor;
#ifdef NEW_FONT_UI_GAME
	if (pCharacterInstance->IsNPC() && ms_pNPCNameFont)
		pkNameFont = ms_pNPCNameFont;

	TMobNameStyleMap::const_iterator it = ms_mapMobNameStyles.find(pCharacterInstance->GetRace());
	if (it != ms_mapMobNameStyles.end())
	{
		pkNameFont = it->second.pFont;
		cNameColor = D3DXCOLOR(
			float((it->second.dwColor >> 16) & 0xff) / 255.0f,
			float((it->second.dwColor >> 8) & 0xff) / 255.0f,
			float(it->second.dwColor & 0xff) / 255.0f,
			1.0f);
	}
#endif

	TTextTail * pTextTail = RegisterTextTail(dwVirtualID,
											 pCharacterInstance->GetNameString(),
											 pCharacterInstance->GetGraphicThingInstancePtr(),
											 pCharacterInstance->GetGraphicThingInstanceRef().GetHeight() + fAddHeight,
											 cNameColor,
											 pkNameFont);

	CGraphicTextInstance * pTextInstance = pTextTail->pTextInstance;
#ifdef ENABLE_TEXT_SHADOW
	ApplyTextTailOutline(pTextInstance);
#else
	pTextInstance->SetOutline(true);
#endif
	pTextInstance->SetVerticalAlign(CGraphicTextInstance::VERTICAL_ALIGN_BOTTOM);

	pTextTail->pMarkInstance=NULL;
#ifdef ENABLE_GUILD_ICON_LEADER
	pTextTail->pGuildLeaderIconInstance=NULL;
#endif
	pTextTail->pGuildNameTextInstance=NULL;
	pTextTail->pTitleTextInstance=NULL;
	pTextTail->pLevelTextInstance=NULL;

	if (0 != dwGuildID)
	{
		pTextTail->pMarkInstance = CGraphicMarkInstance::New();

		DWORD dwMarkID = CGuildMarkManager::Instance().GetMarkID(dwGuildID);

		if (dwMarkID != CGuildMarkManager::INVALID_MARK_ID)
		{
			std::string markImagePath;

			if (CGuildMarkManager::Instance().GetMarkImageFilename(dwMarkID / CGuildMarkImage::MARK_TOTAL_COUNT, markImagePath))
			{
				pTextTail->pMarkInstance->SetImageFileName(markImagePath.c_str());
				pTextTail->pMarkInstance->Load();
				pTextTail->pMarkInstance->SetIndex(dwMarkID % CGuildMarkImage::MARK_TOTAL_COUNT);
			}
		}

		std::string strGuildName;
		if (!CPythonGuild::Instance().GetGuildName(dwGuildID, &strGuildName))
			strGuildName = "Noname";

		CGraphicTextInstance *& prGuildNameInstance = pTextTail->pGuildNameTextInstance;
		prGuildNameInstance = CGraphicTextInstance::New();
		prGuildNameInstance->SetTextPointer(ms_pFont);
#ifdef ENABLE_TEXT_SHADOW
		ApplyTextTailOutline(prGuildNameInstance);
#else
		prGuildNameInstance->SetOutline(true);
#endif
		prGuildNameInstance->SetHorizonalAlign(CGraphicTextInstance::HORIZONTAL_ALIGN_CENTER);
		prGuildNameInstance->SetVerticalAlign(CGraphicTextInstance::VERTICAL_ALIGN_BOTTOM);
		prGuildNameInstance->SetValue(strGuildName.c_str());
		prGuildNameInstance->SetColor(c_TextTail_Guild_Name_Color.r, c_TextTail_Guild_Name_Color.g, c_TextTail_Guild_Name_Color.b);
		prGuildNameInstance->Update();

#ifdef ENABLE_GUILD_ICON_LEADER
		if (bGuildLeader)
		{
			CResource * pResource = CResourceManager::Instance().GetResourcePointer(c_szGuildLeaderIconFileName);
			if (pResource && pResource->IsType(CGraphicImage::Type()))
			{
				pTextTail->pGuildLeaderIconInstance = CGraphicImageInstance::New();
				pTextTail->pGuildLeaderIconInstance->SetImagePointer(static_cast<CGraphicImage*>(pResource));
			}
			else
			{
				TraceError("CPythonTextTail::RegisterCharacterTextTail - [%s] NOT EXIST", c_szGuildLeaderIconFileName);
			}
		}
#endif
	}

	m_CharacterTextTailMap.insert(TTextTailMap::value_type(dwVirtualID, pTextTail));
}

void CPythonTextTail::RegisterItemTextTail(DWORD VirtualID, const char * c_szText, CGraphicObjectInstance * pOwner)
{
#ifdef __DEBUG
	char szName[256];
	spritnf(szName, "%s[%d]", c_szText, VirtualID);

	TTextTail * pTextTail = RegisterTextTail(VirtualID, c_szText, pOwner, c_TextTail_Name_Position, c_TextTail_Item_Color);
	m_ItemTextTailMap.insert(TTextTailMap::value_type(VirtualID, pTextTail));
#else
	TTextTail * pTextTail = RegisterTextTail(VirtualID, c_szText, pOwner, c_TextTail_Name_Position, c_TextTail_Item_Color);
	m_ItemTextTailMap.insert(TTextTailMap::value_type(VirtualID, pTextTail));
#endif
}

void CPythonTextTail::RegisterChatTail(DWORD VirtualID, const char * c_szChat)
{
	CInstanceBase * pCharacterInstance = CPythonCharacterManager::Instance().GetInstancePtr(VirtualID);

	if (!pCharacterInstance)
		return;

	TChatTailMap::iterator itor = m_ChatTailMap.find(VirtualID);

	if (m_ChatTailMap.end() != itor)
	{
		TTextTail * pTextTail = itor->second;

		pTextTail->pTextInstance->SetValue(c_szChat);
		pTextTail->pTextInstance->Update();
		pTextTail->Color = c_TextTail_Chat_Color;
		pTextTail->pTextInstance->SetColor(c_TextTail_Chat_Color);

		// TEXTTAIL_LIVINGTIME_CONTROL
#ifdef ENABLE_STEPTIMER_FPS
		pTextTail->LivingTime = static_cast<DWORD>(DX::StepTimer::instance().GetTotalMillieSeconds()) + TextTail_GetLivingTime();
#else
		pTextTail->LivingTime = CTimer::Instance().GetCurrentMillisecond() + TextTail_GetLivingTime();
#endif
		// END_OF_TEXTTAIL_LIVINGTIME_CONTROL

		pTextTail->bNameFlag = TRUE;

		return;
	}

	auto baseHeight = pCharacterInstance->GetGraphicThingInstanceRef().GetHeight() + 10.0f;
#ifdef ENABLE_RACE_HEIGHT
	baseHeight += pCharacterInstance->GetBaseHeight();
#endif

	TTextTail * pTextTail = RegisterTextTail(VirtualID,
											 c_szChat,
											 pCharacterInstance->GetGraphicThingInstancePtr(),
											 baseHeight,
											 c_TextTail_Chat_Color);

	// TEXTTAIL_LIVINGTIME_CONTROL
#ifdef ENABLE_STEPTIMER_FPS
	pTextTail->LivingTime = static_cast<DWORD>(DX::StepTimer::instance().GetTotalMillieSeconds()) + TextTail_GetLivingTime();
#else
	pTextTail->LivingTime = CTimer::Instance().GetCurrentMillisecond() + TextTail_GetLivingTime();
#endif
	// END_OF_TEXTTAIL_LIVINGTIME_CONTROL

	pTextTail->bNameFlag = TRUE;
#ifdef ENABLE_TEXT_SHADOW
	ApplyTextTailOutline(pTextTail->pTextInstance);
#else
	pTextTail->pTextInstance->SetOutline(true);
#endif
	pTextTail->pTextInstance->SetVerticalAlign(CGraphicTextInstance::VERTICAL_ALIGN_BOTTOM);
	m_ChatTailMap.emplace(VirtualID, pTextTail);
}

void CPythonTextTail::RegisterInfoTail(DWORD VirtualID, const char * c_szChat)
{
	CInstanceBase * pCharacterInstance = CPythonCharacterManager::Instance().GetInstancePtr(VirtualID);

	if (!pCharacterInstance)
		return;

	TChatTailMap::iterator itor = m_ChatTailMap.find(VirtualID);

	if (m_ChatTailMap.end() != itor)
	{
		TTextTail * pTextTail = itor->second;

		pTextTail->pTextInstance->SetValue(c_szChat);
		pTextTail->pTextInstance->Update();
		pTextTail->Color = c_TextTail_Info_Color;
		pTextTail->pTextInstance->SetColor(c_TextTail_Info_Color);

		// TEXTTAIL_LIVINGTIME_CONTROL
#ifdef ENABLE_STEPTIMER_FPS
		pTextTail->LivingTime = static_cast<DWORD>(DX::StepTimer::instance().GetTotalMillieSeconds()) + TextTail_GetLivingTime();
#else
		pTextTail->LivingTime = CTimer::Instance().GetCurrentMillisecond() + TextTail_GetLivingTime();
#endif
		// END_OF_TEXTTAIL_LIVINGTIME_CONTROL

		pTextTail->bNameFlag = FALSE;

		return;
	}

	TTextTail * pTextTail = RegisterTextTail(VirtualID,
											 c_szChat,
											 pCharacterInstance->GetGraphicThingInstancePtr(),
											 pCharacterInstance->GetGraphicThingInstanceRef().GetHeight() + 10.0f,
											 c_TextTail_Info_Color);

	// TEXTTAIL_LIVINGTIME_CONTROL
#ifdef ENABLE_STEPTIMER_FPS
	pTextTail->LivingTime = static_cast<DWORD>(DX::StepTimer::instance().GetTotalMillieSeconds()) + TextTail_GetLivingTime();
#else
	pTextTail->LivingTime = CTimer::Instance().GetCurrentMillisecond() + TextTail_GetLivingTime();
#endif
	// END_OF_TEXTTAIL_LIVINGTIME_CONTROL

	pTextTail->bNameFlag = FALSE;
#ifdef ENABLE_TEXT_SHADOW
	ApplyTextTailOutline(pTextTail->pTextInstance);
#else
	pTextTail->pTextInstance->SetOutline(true);
#endif
	pTextTail->pTextInstance->SetVerticalAlign(CGraphicTextInstance::VERTICAL_ALIGN_BOTTOM);
	m_ChatTailMap.insert(TTextTailMap::value_type(VirtualID, pTextTail));
}

bool CPythonTextTail::GetTextTailPosition(DWORD dwVID, float* px, float* py, float* pz)
{
	TTextTailMap::iterator itorCharacter = m_CharacterTextTailMap.find(dwVID);

	if (m_CharacterTextTailMap.end() == itorCharacter)
	{
		return false;
	}

	TTextTail * pTextTail = itorCharacter->second;
	*px=pTextTail->x;
	*py=pTextTail->y;
	*pz=pTextTail->z;

	return true;
}

bool CPythonTextTail::IsChatTextTail(DWORD dwVID)
{
	TChatTailMap::iterator itorChat = m_ChatTailMap.find(dwVID);

	if (m_ChatTailMap.end() == itorChat)
		return false;

	return true;
}

void CPythonTextTail::SetCharacterTextTailColor(DWORD VirtualID, const D3DXCOLOR & c_rColor)
{
	TTextTailMap::iterator itorCharacter = m_CharacterTextTailMap.find(VirtualID);

	if (m_CharacterTextTailMap.end() == itorCharacter)
		return;

	D3DXCOLOR cTextTailColor = c_rColor;
#ifdef NEW_FONT_UI_GAME
	CInstanceBase* pCharacterInstance = CPythonCharacterManager::Instance().GetInstancePtr(VirtualID);
	if (pCharacterInstance)
	{
		TMobNameStyleMap::const_iterator it = ms_mapMobNameStyles.find(pCharacterInstance->GetRace());
		if (it != ms_mapMobNameStyles.end())
		{
			cTextTailColor = D3DXCOLOR(
				float((it->second.dwColor >> 16) & 0xff) / 255.0f,
				float((it->second.dwColor >> 8) & 0xff) / 255.0f,
				float(it->second.dwColor & 0xff) / 255.0f,
				1.0f);
		}
	}
#endif

	TTextTail * pTextTail = itorCharacter->second;
	pTextTail->pTextInstance->SetColor(cTextTailColor);
	pTextTail->Color = cTextTailColor;
}

void CPythonTextTail::SetItemTextTailOwner(DWORD dwVID, const char * c_szName)
{
	TTextTailMap::iterator itor = m_ItemTextTailMap.find(dwVID);
	if (m_ItemTextTailMap.end() == itor)
		return;

	TTextTail * pTextTail = itor->second;

	if (strlen(c_szName) > 0)
	{
		if (!pTextTail->pOwnerTextInstance)
		{
			pTextTail->pOwnerTextInstance = CGraphicTextInstance::New();
		}

		std::string strName = c_szName;
		static const string & strOwnership = ApplicationStringTable_GetString(IDS_POSSESSIVE_MORPHENE) == "" ? "" : ApplicationStringTable_GetString(IDS_POSSESSIVE_MORPHENE);
		strName += strOwnership;

		pTextTail->pOwnerTextInstance->SetTextPointer(ms_pFont);
#ifdef ENABLE_TEXT_SHADOW
		ApplyTextTailOutline(pTextTail->pOwnerTextInstance);
#endif
		pTextTail->pOwnerTextInstance->SetHorizonalAlign(CGraphicTextInstance::HORIZONTAL_ALIGN_CENTER);
		pTextTail->pOwnerTextInstance->SetValue(strName.c_str());
		pTextTail->pOwnerTextInstance->SetColor(1.0f, 1.0f, 0.0f);

#ifdef KOLOR_DROPU_PRZECIWNIKA
		CInstanceBase* pInstanceBase = CPythonCharacterManager::Instance().GetMainInstancePtr();

		if (pInstanceBase)
		{
			if (strcmp(pInstanceBase->GetNameString(), c_szName))
			{
				pTextTail->pOwnerTextInstance->SetColor(0.0f, 1.0f, 0.0f);
			}
		}
#endif

		pTextTail->pOwnerTextInstance->Update();

		int xOwnerSize, yOwnerSize;
		pTextTail->pOwnerTextInstance->GetTextSize(&xOwnerSize, &yOwnerSize);
		pTextTail->yStart	= -2.0f;
		pTextTail->yEnd		+= float(yOwnerSize + 4);
		pTextTail->xStart	= fMIN(pTextTail->xStart, float(-xOwnerSize / 2 - 1));
		pTextTail->xEnd		= fMAX(pTextTail->xEnd, float(xOwnerSize / 2 + 1));
	}
	else
	{
		if (pTextTail->pOwnerTextInstance)
		{
			CGraphicTextInstance::Delete(pTextTail->pOwnerTextInstance);
			pTextTail->pOwnerTextInstance = NULL;
		}

		int xSize, ySize;
		pTextTail->pTextInstance->GetTextSize(&xSize, &ySize);
		pTextTail->xStart	= (float) (-xSize / 2 - 2);
		pTextTail->yStart	= -2.0f;
		pTextTail->xEnd		= (float) (xSize / 2 + 2);
		pTextTail->yEnd		= (float) ySize;
	}
}

void CPythonTextTail::DeleteCharacterTextTail(DWORD VirtualID)
{
	TTextTailMap::iterator itorCharacter = m_CharacterTextTailMap.find(VirtualID);
	TTextTailMap::iterator itorChat = m_ChatTailMap.find(VirtualID);

	if (m_CharacterTextTailMap.end() != itorCharacter)
	{
		DeleteTextTail(itorCharacter->second);
		m_CharacterTextTailMap.erase(itorCharacter);
	}
	else
	{
		Tracenf("CPythonTextTail::DeleteCharacterTextTail - Find VID[%d] Error", VirtualID);
	}

	if (m_ChatTailMap.end() != itorChat)
	{
		DeleteTextTail(itorChat->second);
		m_ChatTailMap.erase(itorChat);
	}
}

void CPythonTextTail::DeleteItemTextTail(DWORD VirtualID)
{
	TTextTailMap::iterator itor = m_ItemTextTailMap.find(VirtualID);

	if (m_ItemTextTailMap.end() == itor)
	{
		Tracef(" CPythonTextTail::DeleteItemTextTail - None Item Text Tail\n");
		return;
	}

	DeleteTextTail(itor->second);
	m_ItemTextTailMap.erase(itor);
}

CPythonTextTail::TTextTail * CPythonTextTail::RegisterTextTail(DWORD dwVirtualID, const char * c_szText, CGraphicObjectInstance * pOwner, float fHeight, const D3DXCOLOR & c_rColor, CGraphicText* pFont)
{
	TTextTail * pTextTail = m_TextTailPool.Alloc();

	pTextTail->dwVirtualID = dwVirtualID;
	pTextTail->pOwner = pOwner;
	pTextTail->pTextInstance = CGraphicTextInstance::New();
	pTextTail->pOwnerTextInstance = NULL;
	pTextTail->fHeight = fHeight;

	pTextTail->pTextInstance->SetTextPointer(pFont ? pFont : ms_pFont);
#ifdef ENABLE_TEXT_SHADOW
	ApplyTextTailOutline(pTextTail->pTextInstance);
#endif
	pTextTail->pTextInstance->SetHorizonalAlign(CGraphicTextInstance::HORIZONTAL_ALIGN_CENTER);
	pTextTail->pTextInstance->SetValue(c_szText);
	pTextTail->pTextInstance->SetColor(c_rColor.r, c_rColor.g, c_rColor.b);
	pTextTail->pTextInstance->Update();

	int xSize, ySize;
	pTextTail->pTextInstance->GetTextSize(&xSize, &ySize);
	pTextTail->xStart				= (float) (-xSize / 2 - 2);
	pTextTail->yStart				= -2.0f;
	pTextTail->xEnd					= (float) (xSize / 2 + 2);
	pTextTail->yEnd					= (float) ySize;
	pTextTail->Color				= c_rColor;
	pTextTail->fDistanceFromPlayer	= 0.0f;
	pTextTail->bVisible				= FALSE;
	pTextTail->dwArrangeOrder		= 0;
	pTextTail->dwCollisionQueryGeneration = 0;
	pTextTail->x = -100.0f;
	pTextTail->y = -100.0f;
	pTextTail->z = 0.0f;
	pTextTail->pMarkInstance = NULL;
#ifdef ENABLE_GUILD_ICON_LEADER
	pTextTail->pGuildLeaderIconInstance = NULL;
#endif
	pTextTail->pGuildNameTextInstance = NULL;
	pTextTail->pTitleTextInstance = NULL;
	pTextTail->pLevelTextInstance = NULL;
#ifdef ENABLE_CZAS_RUDY
	pTextTail->dwLastOreRemainSec = 0xFFFFFFFF;
	pTextTail->bHasOreTimerText = false;
	pTextTail->pOreTimerTextInstance = NULL;
#endif
	return pTextTail;
}

void CPythonTextTail::DeleteTextTail(TTextTail * pTextTail)
{
	if (pTextTail->bVisible)
	{
		m_CharacterTextTailList.remove(pTextTail);
		m_ItemTextTailList.remove(pTextTail);
		pTextTail->bVisible = FALSE;
	}

	if (pTextTail->pTextInstance)
	{
		CGraphicTextInstance::Delete(pTextTail->pTextInstance);
		pTextTail->pTextInstance = NULL;
	}
	if (pTextTail->pOwnerTextInstance)
	{
		CGraphicTextInstance::Delete(pTextTail->pOwnerTextInstance);
		pTextTail->pOwnerTextInstance = NULL;
	}
	if (pTextTail->pMarkInstance)
	{
		CGraphicMarkInstance::Delete(pTextTail->pMarkInstance);
		pTextTail->pMarkInstance = NULL;
	}
#ifdef ENABLE_GUILD_ICON_LEADER
	if (pTextTail->pGuildLeaderIconInstance)
	{
		CGraphicImageInstance::Delete(pTextTail->pGuildLeaderIconInstance);
		pTextTail->pGuildLeaderIconInstance = NULL;
	}
#endif
	if (pTextTail->pGuildNameTextInstance)
	{
		CGraphicTextInstance::Delete(pTextTail->pGuildNameTextInstance);
		pTextTail->pGuildNameTextInstance = NULL;
	}
	if (pTextTail->pTitleTextInstance)
	{
		CGraphicTextInstance::Delete(pTextTail->pTitleTextInstance);
		pTextTail->pTitleTextInstance = NULL;
	}
	if (pTextTail->pLevelTextInstance)
	{
		CGraphicTextInstance::Delete(pTextTail->pLevelTextInstance);
		pTextTail->pLevelTextInstance = NULL;
	}
#ifdef ENABLE_CZAS_RUDY
	if (pTextTail->pOreTimerTextInstance)
	{
		CGraphicTextInstance::Delete(pTextTail->pOreTimerTextInstance);
		pTextTail->pOreTimerTextInstance = NULL;
	}
#endif

	m_TextTailPool.Free(pTextTail);
}

int CPythonTextTail::Pick(int ixMouse, int iyMouse)
{
	for (TTextTailMap::iterator itor = m_ItemTextTailMap.begin(); itor != m_ItemTextTailMap.end(); ++itor)
	{
		TTextTail * pTextTail = itor->second;

		if (ixMouse >= pTextTail->x + pTextTail->xStart && ixMouse <= pTextTail->x + pTextTail->xEnd &&
			iyMouse >= pTextTail->y + pTextTail->yStart && iyMouse <= pTextTail->y + pTextTail->yEnd)
		{
			SelectItemName(itor->first);
			return (itor->first);
		}
	}

	return -1;
}

void CPythonTextTail::SelectItemName(DWORD dwVirtualID)
{
	TTextTailMap::iterator itor = m_ItemTextTailMap.find(dwVirtualID);

	if (m_ItemTextTailMap.end() == itor)
		return;

	TTextTail * pTextTail = itor->second;
	pTextTail->pTextInstance->SetColor(0.1f, 0.9f, 0.1f);
}

void CPythonTextTail::AttachTitle(DWORD dwVID, const char * c_szName, const D3DXCOLOR & c_rColor)
{
	if (!bPKTitleEnable)
		return;

	TTextTailMap::iterator itor = m_CharacterTextTailMap.find(dwVID);
	if (m_CharacterTextTailMap.end() == itor)
		return;

	TTextTail * pTextTail = itor->second;

	CGraphicTextInstance *& prTitle = pTextTail->pTitleTextInstance;
	if (!prTitle)
	{
		prTitle = CGraphicTextInstance::New();
		prTitle->SetTextPointer(ms_pFont);
#ifdef ENABLE_TEXT_SHADOW
		ApplyTextTailOutline(prTitle);
#else
		prTitle->SetOutline(true);
#endif
		prTitle->SetHorizonalAlign(CGraphicTextInstance::HORIZONTAL_ALIGN_RIGHT);
		prTitle->SetVerticalAlign(CGraphicTextInstance::VERTICAL_ALIGN_BOTTOM);
	}

	prTitle->SetValue(c_szName);
	prTitle->SetColor(c_rColor.r, c_rColor.g, c_rColor.b);
	prTitle->Update();
}

void CPythonTextTail::DetachTitle(DWORD dwVID)
{
	if (!bPKTitleEnable)
		return;

	TTextTailMap::iterator itor = m_CharacterTextTailMap.find(dwVID);
	if (m_CharacterTextTailMap.end() == itor)
		return;

	TTextTail * pTextTail = itor->second;

	if (pTextTail->pTitleTextInstance)
	{
		CGraphicTextInstance::Delete(pTextTail->pTitleTextInstance);
		pTextTail->pTitleTextInstance = NULL;
	}
}

void CPythonTextTail::EnablePKTitle(BOOL bFlag)
{
	bPKTitleEnable = bFlag;
}

void CPythonTextTail::AttachLevel(DWORD dwVID, const char * c_szText, const D3DXCOLOR & c_rColor)
{
	if (!bPKTitleEnable)
		return;

	TTextTailMap::iterator itor = m_CharacterTextTailMap.find(dwVID);
	if (m_CharacterTextTailMap.end() == itor)
		return;

	TTextTail * pTextTail = itor->second;

	CGraphicTextInstance *& prLevel = pTextTail->pLevelTextInstance;
	if (!prLevel)
	{
		prLevel = CGraphicTextInstance::New();
		prLevel->SetTextPointer(ms_pFont);
#ifdef ENABLE_TEXT_SHADOW
		ApplyTextTailOutline(prLevel);
#else
		prLevel->SetOutline(true);
#endif

		prLevel->SetHorizonalAlign(CGraphicTextInstance::HORIZONTAL_ALIGN_RIGHT);
		prLevel->SetVerticalAlign(CGraphicTextInstance::VERTICAL_ALIGN_BOTTOM);
	}

	prLevel->SetValue(c_szText);
	prLevel->SetColor(c_rColor.r, c_rColor.g, c_rColor.b);
	prLevel->Update();
}

void CPythonTextTail::DetachLevel(DWORD dwVID)
{
	if (!bPKTitleEnable)
		return;

	TTextTailMap::iterator itor = m_CharacterTextTailMap.find(dwVID);
	if (m_CharacterTextTailMap.end() == itor)
		return;

	TTextTail * pTextTail = itor->second;

	if (pTextTail->pLevelTextInstance)
	{
		CGraphicTextInstance::Delete(pTextTail->pLevelTextInstance);
		pTextTail->pLevelTextInstance = NULL;
	}
}

void CPythonTextTail::Initialize()
{
	// DEFAULT_FONT
	//ms_pFont = (CGraphicText *)CResourceManager::Instance().GetTypeResourcePointer(g_strDefaultFontName.c_str());

	CGraphicText* pkDefaultFont = static_cast<CGraphicText*>(DefaultFont_GetResource());
	if (!pkDefaultFont)
	{
		TraceError("CPythonTextTail::Initialize - CANNOT_FIND_DEFAULT_FONT");
		return;
	}

	ms_pFont = pkDefaultFont;
#ifdef NEW_FONT_UI_GAME
	if (!ms_pNPCNameFont)
		ms_pNPCNameFont = ms_pFont;
#endif
#ifdef ENABLE_CZAS_RUDY
	ms_pOreTimerFont = ms_pFont;
	CResource* pkOreTimerFontResource = CResourceManager::Instance().GetTypeResourcePointer("Tahoma:13b.fnt");
	if (pkOreTimerFontResource && pkOreTimerFontResource->IsType(CGraphicText::Type()))
		ms_pOreTimerFont = static_cast<CGraphicText*>(pkOreTimerFontResource);
#endif
	// END_OF_DEFAULT_FONT

}

void CPythonTextTail::Destroy()
{
	m_TextTailPool.Clear();
}

#ifdef NEW_FONT_UI_GAME
void CPythonTextTail::SetNPCNameFont(const char* c_szFontName)
{
	CGraphicText* pkFont = LoadFontTextResource(c_szFontName);
	if (!pkFont)
	{
		TraceError("CPythonTextTail::SetNPCNameFont - Cannot load font %s", c_szFontName ? c_szFontName : "(null)");
		return;
	}

	ms_pNPCNameFont = pkFont;
}

void CPythonTextTail::SetMobNameStyle(DWORD dwMobVnum, const char* c_szFontName, DWORD dwColor)
{
	if (!dwMobVnum)
		return;

	CGraphicText* pkFont = LoadFontTextResource(c_szFontName);
	if (!pkFont)
	{
		TraceError("CPythonTextTail::SetMobNameStyle - Cannot load font %s for mob %u", c_szFontName ? c_szFontName : "(null)", dwMobVnum);
		return;
	}

	TMobNameStyle style;
	style.pFont = pkFont;
	style.dwColor = dwColor;
	ms_mapMobNameStyles[dwMobVnum] = style;
}
#endif

void CPythonTextTail::Clear()
{
	m_CharacterTextTailMap.clear();
	m_CharacterTextTailList.clear();
	m_ItemTextTailMap.clear();
	m_ItemTextTailList.clear();
	m_ItemTextTailCollisionGrid.clear();
	m_iItemTextTailGridColumnCount = 0;
	m_iItemTextTailGridRowCount = 0;
	m_ChatTailMap.clear();

	m_TextTailPool.Clear();
}

CPythonTextTail::CPythonTextTail()
{
#ifdef ENABLE_MEMORY_POOLING
	m_TextTailPool.Create(128);
#endif
	Clear();
}

CPythonTextTail::~CPythonTextTail()
{
	Destroy();
}
//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec
