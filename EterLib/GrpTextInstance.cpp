#include "StdAfx.h"
#include "GrpTextInstance.h"
#include "StateManager.h"
#include "IME.h"
#include "TextTag.h"
#include "../EterLocale/StringCodec.h"
#include "../EterBase/Utils.h"
#include "../EterLocale/Arabic.h"
#include "ResourceManager.h"
#include "../UserInterface/Locale_inc.h"

#ifdef ENABLE_EMOJI_SYSTEM
#include "ResourceManager.h"
#include <array>
#include <filesystem>
#include <fmt/fmt.h>
#endif

#ifdef ENABLE_BATCHED_TEXT_RENDERING
	#include <vector>
#endif

extern DWORD GetDefaultCodePage();

float g_fEmojiOffsetX = 0.0f;
float g_fEmojiOffsetY = 0.0f;
float g_fEmojiSpacing = 0.0f;

const float c_fFontFeather = 0.5f;

CDynamicPool<CGraphicTextInstance>		CGraphicTextInstance::ms_kPool;

static int gs_mx = 0;
static int gs_my = 0;

static std::wstring gs_hyperlinkText;

namespace
{
	constexpr float kFontQuadEndCorrection = 0.5f;

	bool SetTextPDTStream(SPDTVertex* pVertices, UINT uVtxCount)
	{
#ifdef TEXTLINE_OPTIMIZATION
		return CGraphicBase::SetPDTTextLineStream((SPDTVertexRaw*)pVertices, uVtxCount);
#else
		return CGraphicBase::SetPDTStream(pVertices, uVtxCount);
#endif
	}
}

#ifdef ENABLE_BATCHED_TEXT_RENDERING
namespace
{
	struct TTextVertexBatch
	{
		LPDIRECT3DTEXTURE8	pTexture;
		std::vector<SVertex>	vtxBatch;
	};

	typedef std::vector<TTextVertexBatch> TTextVertexBatchVector;

	std::vector<SVertex>& GetTextVertexBatch(TTextVertexBatchVector& rBatchVector, LPDIRECT3DTEXTURE8 pTexture)
	{
		if (rBatchVector.empty() || rBatchVector.back().pTexture != pTexture)
		{
			// DEV: nowy batch powstaje tylko po zmianie atlasu, aby zachować kolejność mieszania alfa glifów.
			rBatchVector.emplace_back();
			rBatchVector.back().pTexture = pTexture;
		}

		return rBatchVector.back().vtxBatch;
	}

	void AppendQuadAsTriangleList(std::vector<SVertex>& vtxBatch, const SVertex (&akVertex)[4])
	{
		vtxBatch.push_back(akVertex[0]);
		vtxBatch.push_back(akVertex[1]);
		vtxBatch.push_back(akVertex[2]);
		vtxBatch.push_back(akVertex[2]);
		vtxBatch.push_back(akVertex[1]);
		vtxBatch.push_back(akVertex[3]);
	}

#ifdef TEXTLINE_OPTIMIZATION
	bool DrawTextVertexBatch(const std::vector<SVertex>& vtxBatch)
	{
		if (vtxBatch.empty())
			return true;

		const UINT kMaxBatchVertices = (1024 * 10) - 1;
		UINT uBegin = 0;
		const UINT uVertexCount = static_cast<UINT>(vtxBatch.size());

		while (uBegin < uVertexCount)
		{
			UINT uDrawCount = std::min<UINT>(kMaxBatchVertices, uVertexCount - uBegin);
			uDrawCount -= uDrawCount % 3;

			if (!uDrawCount)
				break;

			if (!CGraphicBase::SetPDTTextLineStream((SPDTVertexRaw*)&vtxBatch[uBegin], uDrawCount))
				return false;

			STATEMANAGER.DrawPrimitive(D3DPT_TRIANGLELIST, 0, uDrawCount / 3);
			uBegin += uDrawCount;
		}

		return true;
	}
#endif
}
#endif


#ifdef ENABLE_DYNAMIC_FONTS
static CGraphicText* pkDefaultFont_RELOAD = NULL;

typedef std::list < CGraphicTextInstance * > t_GraphicTextInstances;
static t_GraphicTextInstances GraphicTextInstances;
static t_GraphicTextInstances DynamicGraphicTextInstances;

static void __GraphicTextInstancesErase(t_GraphicTextInstances& rInstances, CGraphicTextInstance* t)
{
	t_GraphicTextInstances::iterator it = std::find(rInstances.begin(), rInstances.end(), t);
	if (it != rInstances.end())
		rInstances.erase(it);
}

static void __GraphicTextInstancesSync(CGraphicTextInstance* t)
{
	if (!t)
		return;

	if (GraphicTextInstances.end() == std::find(GraphicTextInstances.begin(), GraphicTextInstances.end(), t))
		GraphicTextInstances.push_back(t);

	if (t->GetDynamicFontOff())
	{
		__GraphicTextInstancesErase(DynamicGraphicTextInstances, t);
		return;
	}

	if (DynamicGraphicTextInstances.end() == std::find(DynamicGraphicTextInstances.begin(), DynamicGraphicTextInstances.end(), t))
		DynamicGraphicTextInstances.push_back(t);
}

extern void GraphicTextInstancesReload(CGraphicText* pkDefaultFont)
{
	pkDefaultFont_RELOAD = pkDefaultFont;

	t_GraphicTextInstances::iterator it = DynamicGraphicTextInstances.begin();
	for (; it != DynamicGraphicTextInstances.end(); ++it)
	{
		CGraphicTextInstance * t = *it;
		if (!t)
		{
			continue;
		}

		if (pkDefaultFont_RELOAD)
			t->SetTextPointer(pkDefaultFont_RELOAD);

		t->DisableUpdate();
		t->Update();
	}
}

extern void GraphicTextInstancesReloadAll(CGraphicText* pkDefaultFont)
{
	pkDefaultFont_RELOAD = pkDefaultFont;

	t_GraphicTextInstances::iterator it = GraphicTextInstances.begin();
	for (; it != GraphicTextInstances.end(); ++it)
	{
		CGraphicTextInstance* t = *it;
		if (!t)
			continue;

		if (pkDefaultFont_RELOAD && !t->GetDynamicFontOff())
			t->SetTextPointer(pkDefaultFont_RELOAD);

		t->DisableUpdate();
		t->Update();
	}
}

void __GraphicTextInstancesList(CGraphicTextInstance * t, bool add = true)
{
	if (!t)
	{
		return;
	}

	if (add)
	{
		__GraphicTextInstancesSync(t);
		return;
	}

	__GraphicTextInstancesErase(GraphicTextInstances, t);
	__GraphicTextInstancesErase(DynamicGraphicTextInstances, t);
}
#endif

void CGraphicTextInstance::Hyperlink_UpdateMousePos(int x, int y)
{
	gs_mx = x;
	gs_my = y;
	gs_hyperlinkText = L"";
}

int CGraphicTextInstance::Hyperlink_GetText(char* buf, int len)
{
	if (gs_hyperlinkText.empty())
		return 0;

	int codePage = GetDefaultCodePage();

	return Ymir_WideCharToMultiByte(codePage, 0, gs_hyperlinkText.c_str(), gs_hyperlinkText.length(), buf, len, NULL, NULL);
}

int CGraphicTextInstance::__DrawCharacter(CGraphicFontTexture * pFontTexture, WORD codePage, wchar_t text, DWORD dwColor)
{
	CGraphicFontTexture::TCharacterInfomation* pInsCharInfo = pFontTexture->GetCharacterInfomation(codePage, text);

	if (pInsCharInfo)
	{
		m_dwColorInfoVector.push_back(dwColor);
		m_pCharInfoVector.push_back(pInsCharInfo);

		m_textWidth += pInsCharInfo->advance;
		m_textHeight = std::max<WORD>(pInsCharInfo->lineHeight, m_textHeight);
		return pInsCharInfo->advance;
	}

	return 0;
}

void CGraphicTextInstance::__GetTextPos(DWORD index, float* x, float* y)
{
	index = std::min<DWORD>(index, m_pCharInfoVector.size());

	float sx = 0;
	float sy = 0;
	float fFontMaxHeight = 0;

	for(DWORD i=0; i<index; ++i)
	{
		if (sx+float(m_pCharInfoVector[i]->width) > m_fLimitWidth)
		{
			sx = 0;
			sy += fFontMaxHeight;
			fFontMaxHeight = 0.0f;
		}

		sx += float(m_pCharInfoVector[i]->advance);
		fFontMaxHeight = std::max<float>(float(m_pCharInfoVector[i]->lineHeight), fFontMaxHeight);
	}

	*x = sx;
	*y = sy;
}

bool isNumberic(const char chr)
{
	if (chr >= '0' && chr <= '9')
		return true;
	return false;
}

bool IsValidToken(const char* iter)
{
	return	iter[0]=='@' &&
		isNumberic(iter[1]) &&
		isNumberic(iter[2]) &&
		isNumberic(iter[3]) &&
		isNumberic(iter[4]);
}

const char* FindToken(const char* begin, const char* end)
{
	while(begin < end)
	{
		begin = std::find(begin, end, '@');

		if(end-begin>5 && IsValidToken(begin))
		{
			return begin;
		}
		else
		{
			++begin;
		}
	}

	return end;
}

int ReadToken(const char* token)
{
	int nRet = (token[1]-'0')*1000 + (token[2]-'0')*100 + (token[3]-'0')*10 + (token[4]-'0');
	if (nRet == 9999)
		return CP_UTF8;
	return nRet;
}

bool CGraphicTextInstance::EmojiPathProcess(const std::wstring& emojiBuffer, SEmoji & kEmoji, int & x, CGraphicFontTexture::TCharacterInfomation*&pSpaceInfo, CGraphicFontTexture* &pFontTexture, const UINT & dataCodePage, const DWORD & dwColor)
{
	char retBuf[1024];
	const int retLen = Ymir_WideCharToMultiByte(GetDefaultCodePage(), 0, emojiBuffer.c_str(), emojiBuffer.length(), retBuf, sizeof(retBuf) - 1, nullptr, nullptr);
	retBuf[retLen] = '\0';

	// list of available paths (they should end with /)
	const static std::array pathList{ "icon/", "icon/emoji/", "" };
	// list of available extensions (they should start with .)
	const static std::array extList{ ".png", ".tga" };
	// get extension path and if it has one
	const auto extPath = std::filesystem::path(retBuf).extension();
	const auto hasExt = std::find(std::begin(extList), std::end(extList), extPath) != std::end(extList);
	// process for paths
	std::string emojiPath;
	for (const auto& pathElem : pathList)
	{
		if (hasExt) // process for known ext
		{
			const auto& tmpPath = fmt::format("{}{}", pathElem, retBuf);
			if (!CResourceManager::Instance().IsFileExist(tmpPath.c_str()))
				continue;
			emojiPath = tmpPath;
		}
		else // otherwise for available extensions
		{
			for (const auto& extElem : extList)
			{
				const auto& tmpPath = fmt::format("{}{}{}", pathElem, retBuf, extElem);
				if (!CResourceManager::Instance().IsFileExist(tmpPath.c_str()))
					continue;
				emojiPath = tmpPath;
			}
		}
		// skip if no path is found
		if (emojiPath.empty())
			continue;

		{
			auto pImage = (CGraphicImage*)CResourceManager::Instance().GetResourcePointer(emojiPath.c_str());
			kEmoji.pInstance = CGraphicImageInstance::New();
			kEmoji.pInstance->SetImagePointer(pImage);

			m_emojiVector.push_back(kEmoji);
			memset(&kEmoji, 0, sizeof(SEmoji));

			const int spaceAdvance = pSpaceInfo ? std::max<int>(1, static_cast<int>(pSpaceInfo->advance)) : 1;
			for (int i = 0; i < pImage->GetWidth() / spaceAdvance; ++i)
				x += __DrawCharacter(pFontTexture, dataCodePage, ' ', dwColor);
			if (pImage->GetWidth() % spaceAdvance > 1)
				x += __DrawCharacter(pFontTexture, dataCodePage, ' ', dwColor);
			break;
		}
	}
	return true;
}

void CGraphicTextInstance::Update()
{
	if (m_isUpdate)
		return;

	if (m_roText.IsNull())
	{
		Tracef("CGraphicTextInstance::Update - Font has not been set\n");
		return;
	}

	if (m_roText->IsEmpty())
		return;

	CGraphicFontTexture* pFontTexture = m_roText->GetFontTexturePointer();
	if (!pFontTexture)
		return;

	UINT defCodePage = GetDefaultCodePage();

	UINT dataCodePage = defCodePage;

	CGraphicFontTexture::TCharacterInfomation* pSpaceInfo = pFontTexture->GetCharacterInfomation(dataCodePage, ' ');

	int spaceHeight = pSpaceInfo ? pSpaceInfo->lineHeight : 12;

	m_pCharInfoVector.clear();
	m_dwColorInfoVector.clear();
	m_hyperlinkVector.clear();
#ifdef ENABLE_EMOJI_SYSTEM
	for (auto& rEmo : m_emojiVector)
	{
		if (rEmo.pInstance)
			CGraphicImageInstance::Delete(rEmo.pInstance);
	}
	m_emojiVector.clear();
#endif

	m_textWidth = 0;
	m_textHeight = spaceHeight;

	/* wstring begin */

	const char* begin = m_stText.c_str();
	const char* end = begin + m_stText.length();

	int wTextMax = (end - begin) * 2;
	auto wText = (wchar_t*)_alloca(sizeof(wchar_t)*wTextMax);

	DWORD dwColor = m_dwTextColor;

	/* wstring end */
	while (begin < end)
	{
		const char * token = FindToken(begin, end);

		int wTextLen = Ymir_MultiByteToWideChar(dataCodePage, 0, begin, token - begin, wText, wTextMax);

		if (m_isSecret)
		{
			for(int i=0; i<wTextLen; ++i)
				__DrawCharacter(pFontTexture, dataCodePage, '*', dwColor);
		}
		else
		{
			if (defCodePage == CP_ARABIC) // ARABIC
			{
				auto wArabicText = (wchar_t*)_alloca(sizeof(wchar_t) * wTextLen);
				int wArabicTextLen = Arabic_MakeShape(wText, wTextLen, wArabicText, wTextLen);

				bool isEnglish = true;
				int nEnglishBase = wArabicTextLen - 1;

				int x = 0;

				int len;
				int hyperlinkStep = 0;
				SHyperlink kHyperlink;
				std::wstring hyperlinkBuffer;
				#ifdef ENABLE_EMOJI_SYSTEM
				SEmoji kEmoji;
				int emojiStep = 0;
				std::wstring emojiBuffer;
				#endif
				int no_hyperlink = 0;

				if (Arabic_IsInSymbol(wArabicText[wArabicTextLen - 1]))
				{
					isEnglish = false;
				}

				int i = 0;
				for (i = wArabicTextLen - 1 ; i >= 0; --i)
				{
					wchar_t wArabicChar = wArabicText[i];

					if (isEnglish)
					{
						//	(2)
						//		or

						if (Arabic_IsInSymbol(wArabicChar) && (
								(i == 0) ||
								(i > 0 &&
									!(Arabic_HasPresentation(wArabicText, i - 1) || Arabic_IsInPresentation(wArabicText[i + 1]))  &&
									wArabicText[i+1] != '|'
								) ||
								wArabicText[i] == '|'
							))//if end.
						{
							// pass
							int temptest = 1;
						}
						else if (Arabic_IsInPresentation(wArabicChar) || Arabic_IsInSymbol(wArabicChar))
						{
							for (int e = i + 1; e <= nEnglishBase;) {
								int ret = GetTextTag(&wArabicText[e], wArabicTextLen - e, len, hyperlinkBuffer);

								if (ret == TEXT_TAG_PLAIN || ret == TEXT_TAG_TAG)
								{
									if (hyperlinkStep == 1)
										hyperlinkBuffer.append(1, wArabicText[e]);
									#ifdef ENABLE_EMOJI_SYSTEM
									else if (emojiStep == 1)
										emojiBuffer.append(1, wArabicText[e]);
									#endif
									else
									{
										int charWidth = __DrawCharacter(pFontTexture, dataCodePage, wArabicText[e], dwColor);
										kHyperlink.ex += charWidth;
										//x += charWidth;

										for (int j = 1; j <= no_hyperlink; j++)
										{
											if(m_hyperlinkVector.size() < j)
												break;

											SHyperlink & tempLink = m_hyperlinkVector[m_hyperlinkVector.size() - j];
											tempLink.ex += charWidth;
											tempLink.sx += charWidth;
										}
									}
								}
								else
								{
									if (ret == TEXT_TAG_COLOR)
										dwColor = htoi(hyperlinkBuffer.c_str(), 8);
									else if (ret == TEXT_TAG_RESTORE_COLOR)
										dwColor = m_dwTextColor;
									else if (ret == TEXT_TAG_HYPERLINK_START)
									{
										hyperlinkStep = 1;
										hyperlinkBuffer = L"";
									}
									else if (ret == TEXT_TAG_HYPERLINK_END)
									{
										if (hyperlinkStep == 1)
										{
											++hyperlinkStep;
											kHyperlink.ex = kHyperlink.sx = 0;
										}
										else
										{
											kHyperlink.text = hyperlinkBuffer;
											m_hyperlinkVector.push_back(kHyperlink);
											no_hyperlink++;

											hyperlinkStep = 0;
											hyperlinkBuffer = L"";
										}
									}
									#ifdef ENABLE_EMOJI_SYSTEM
									else if (ret == TEXT_TAG_EMOJI_START)
									{
										emojiStep = 1;
										emojiBuffer = L"";
									}

									else if (ret == TEXT_TAG_EMOJI_END)
									{
										kEmoji.x = kHyperlink.ex+x;

										EmojiPathProcess(emojiBuffer, kEmoji, x, pSpaceInfo, pFontTexture, dataCodePage, dwColor);

										emojiStep = 0;
										emojiBuffer = L"";
									}
									#endif
								}
								e += len;
							}

							int charWidth = __DrawCharacter(pFontTexture, dataCodePage, Arabic_ConvSymbol(wArabicText[i]), dwColor);
							kHyperlink.ex += charWidth;

							for (int j = 1; j <= no_hyperlink; j++)
							{
								if(m_hyperlinkVector.size() < j)
									break;

								SHyperlink & tempLink = m_hyperlinkVector[m_hyperlinkVector.size() - j];
								tempLink.ex += charWidth;
								tempLink.sx += charWidth;
							}

							isEnglish = false;
						}
					}
					else
					{
						if (Arabic_IsInPresentation(wArabicChar) || Arabic_IsInSymbol(wArabicChar))
						{
							int charWidth = __DrawCharacter(pFontTexture, dataCodePage, Arabic_ConvSymbol(wArabicText[i]), dwColor);
							kHyperlink.ex += charWidth;
							x += charWidth;

							for (int j = 1; j <= no_hyperlink; j++)
							{
								if(m_hyperlinkVector.size() < j)
									break;

								SHyperlink & tempLink = m_hyperlinkVector[m_hyperlinkVector.size() - j];
								tempLink.ex += charWidth;
								tempLink.sx += charWidth;
							}
						}
						else
						{
							nEnglishBase = i;
							isEnglish = true;
						}
					}
				}

				if (isEnglish)
				{
					for (int e = i + 1; e <= nEnglishBase;) {
						int ret = GetTextTag(&wArabicText[e], wArabicTextLen - e, len, hyperlinkBuffer);

						if (ret == TEXT_TAG_PLAIN || ret == TEXT_TAG_TAG)
						{
							if (hyperlinkStep == 1)
								hyperlinkBuffer.append(1, wArabicText[e]);
							#ifdef ENABLE_EMOJI_SYSTEM
							else if (emojiStep == 1)
								emojiBuffer.append(1, wArabicText[e]);
							#endif
							else
							{
								int charWidth = __DrawCharacter(pFontTexture, dataCodePage, wArabicText[e], dwColor);
								kHyperlink.ex += charWidth;

								for (int j = 1; j <= no_hyperlink; j++)
								{
									if(m_hyperlinkVector.size() < j)
										break;

									SHyperlink & tempLink = m_hyperlinkVector[m_hyperlinkVector.size() - j];
									tempLink.ex += charWidth;
									tempLink.sx += charWidth;
								}
							}
						}
						else
						{
							if (ret == TEXT_TAG_COLOR)
								dwColor = htoi(hyperlinkBuffer.c_str(), 8);
							else if (ret == TEXT_TAG_RESTORE_COLOR)
								dwColor = m_dwTextColor;
							else if (ret == TEXT_TAG_HYPERLINK_START)
							{
								hyperlinkStep = 1;
								hyperlinkBuffer = L"";
							}
							else if (ret == TEXT_TAG_HYPERLINK_END)
							{
								if (hyperlinkStep == 1)
								{
									++hyperlinkStep;
									kHyperlink.ex = kHyperlink.sx = 0;
								}
								else
								{
									kHyperlink.text = hyperlinkBuffer;
									m_hyperlinkVector.push_back(kHyperlink);
									no_hyperlink++;

									hyperlinkStep = 0;
									hyperlinkBuffer = L"";
								}
							}
							#ifdef ENABLE_EMOJI_SYSTEM
							else if (ret == TEXT_TAG_EMOJI_START)
							{
								emojiStep = 1;
								emojiBuffer = L"";
							}

							else if (ret == TEXT_TAG_EMOJI_END)
							{
								kEmoji.x = kHyperlink.ex+x;

								EmojiPathProcess(emojiBuffer, kEmoji, x, pSpaceInfo, pFontTexture, dataCodePage, dwColor);

								emojiStep = 0;
								emojiBuffer = L"";
							}
						#endif
						}
						e += len;
					}

				}
			}
			else
			{
				int x = 0;
				int len;
				int hyperlinkStep = 0;
				SHyperlink kHyperlink;
				std::wstring hyperlinkBuffer;
#ifdef ENABLE_EMOJI_SYSTEM
				SEmoji kEmoji;
				int emojiStep = 0;
				std::wstring emojiBuffer;
#endif

				for (int i = 0; i < wTextLen; )
				{
					int ret = GetTextTag(&wText[i], wTextLen - i, len, hyperlinkBuffer);

					if (ret == TEXT_TAG_PLAIN || ret == TEXT_TAG_TAG)
					{
						if (hyperlinkStep == 1)
							hyperlinkBuffer.append(1, wText[i]);
#ifdef ENABLE_EMOJI_SYSTEM
						else if (emojiStep == 1)
							emojiBuffer.append(1, wText[i]);
#endif
						else
						{
							int charWidth = __DrawCharacter(pFontTexture, dataCodePage, wText[i], dwColor);
							kHyperlink.ex += charWidth;
							x += charWidth;
						}
					}
					else
					{
						if (ret == TEXT_TAG_COLOR)
							dwColor = htoi(hyperlinkBuffer.c_str(), 8);
						else if (ret == TEXT_TAG_RESTORE_COLOR)
							dwColor = m_dwTextColor;
						else if (ret == TEXT_TAG_HYPERLINK_START)
						{
							hyperlinkStep = 1;
							hyperlinkBuffer = L"";
						}
						else if (ret == TEXT_TAG_HYPERLINK_END)
						{
							if (hyperlinkStep == 1)
							{
								++hyperlinkStep;
								kHyperlink.ex = kHyperlink.sx = x;
							}
							else
							{
								kHyperlink.text = hyperlinkBuffer;
								m_hyperlinkVector.push_back(kHyperlink);

								hyperlinkStep = 0;
								hyperlinkBuffer = L"";
							}
						}
#ifdef ENABLE_EMOJI_SYSTEM
						else if (ret == TEXT_TAG_EMOJI_START)
						{
							emojiStep = 1;
							emojiBuffer = L"";
						}

						else if (ret == TEXT_TAG_EMOJI_END)
						{
							kEmoji.x = x;

							EmojiPathProcess(emojiBuffer, kEmoji, x, pSpaceInfo, pFontTexture, dataCodePage, dwColor);

							emojiStep = 0;
							emojiBuffer = L"";
						}
#endif
					}
					i += len;
				}
			}
		}

		if (token < end)
		{
			int newCodePage = ReadToken(token);
			dataCodePage = newCodePage;
			begin = token + 5;
		}
		else
		{
			begin = token;
		}
	}

	pFontTexture->UpdateTexture();

	m_isUpdate = true;
}

void CGraphicTextInstance::Render(RECT * pClipRect)
{
	if (!m_isUpdate)
		return;

	CGraphicText* pkText=m_roText.GetPointer();
	if (!pkText)
		return;

	CGraphicFontTexture* pFontTexture = pkText->GetFontTexturePointer();
	if (!pFontTexture)
		return;

	float fStanX = m_v3Position.x;
	float fStanY = m_v3Position.y + 1.0f;

	UINT defCodePage = GetDefaultCodePage();

	if (defCodePage == CP_ARABIC)
	{
		switch (m_hAlign)
		{
			case HORIZONTAL_ALIGN_LEFT:
				fStanX -= m_textWidth;
				break;

			case HORIZONTAL_ALIGN_CENTER:
				fStanX -= float(m_textWidth / 2);
				break;
		}
	}
	else
	{
		switch (m_hAlign)
		{
			case HORIZONTAL_ALIGN_RIGHT:
				fStanX -= m_textWidth;
				break;

			case HORIZONTAL_ALIGN_CENTER:
				fStanX -= float(m_textWidth / 2);
				break;
		}
	}

	switch (m_vAlign)
	{
		case VERTICAL_ALIGN_BOTTOM:
			fStanY -= m_textHeight;
			break;

		case VERTICAL_ALIGN_CENTER:
			fStanY -= float(m_textHeight) / 2.0f;
			break;
	}

#ifdef ENABLE_BATCHED_TEXT_RENDERING
	TTextVertexBatchVector vtxBatches;
#endif

	STATEMANAGER.SaveRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
	STATEMANAGER.SaveRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
	DWORD dwFogEnable = STATEMANAGER.GetRenderState(D3DRS_FOGENABLE);
	DWORD dwLighting = STATEMANAGER.GetRenderState(D3DRS_LIGHTING);
	STATEMANAGER.SetRenderState(D3DRS_FOGENABLE, FALSE);
	STATEMANAGER.SetRenderState(D3DRS_LIGHTING, FALSE);

#ifdef DIRECTX9
	STATEMANAGER.SetFVF(D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1);
#else
	STATEMANAGER.SetVertexShader(D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1);
#endif
	STATEMANAGER.SetTextureStageState(0, D3DTSS_COLORARG1,	D3DTA_TEXTURE);
	STATEMANAGER.SetTextureStageState(0, D3DTSS_COLORARG2,	D3DTA_DIFFUSE);
	STATEMANAGER.SetTextureStageState(0, D3DTSS_COLOROP,	D3DTOP_MODULATE);
	STATEMANAGER.SetTextureStageState(0, D3DTSS_ALPHAARG1,	D3DTA_TEXTURE);
	STATEMANAGER.SetTextureStageState(0, D3DTSS_ALPHAARG2,	D3DTA_DIFFUSE);
	STATEMANAGER.SetTextureStageState(0, D3DTSS_ALPHAOP,	D3DTOP_MODULATE);

	{
		const float fFontHalfWeight=1.0f;

		float fCurX;
		float fCurY;

		float fFontSx;
		float fFontSy;
		float fFontEx;
		float fFontEy;
		float fFontWidth;
		float fFontHeight;
		float fFontMaxHeight;
		float fFontAdvance;
		float fFontOffsetX;
		float fFontOffsetY;
		float fFontLineHeight;

		SVertex akVertex[4];
		akVertex[0].z=m_v3Position.z;
		akVertex[1].z=m_v3Position.z;
		akVertex[2].z=m_v3Position.z;
		akVertex[3].z=m_v3Position.z;

		CGraphicFontTexture::TCharacterInfomation* pCurCharInfo;

		if (m_isOutline)
		{
			fCurX=fStanX;
			fCurY=fStanY;
			fFontMaxHeight=0.0f;

			CGraphicFontTexture::TPCharacterInfomationVector::iterator i;
			for (i=m_pCharInfoVector.begin(); i!=m_pCharInfoVector.end(); ++i)
			{
				pCurCharInfo = *i;

				fFontWidth=float(pCurCharInfo->width);
				fFontHeight=float(pCurCharInfo->height);
				fFontAdvance=float(pCurCharInfo->advance);
				fFontOffsetX=float(pCurCharInfo->xOffset);
				fFontOffsetY=float(pCurCharInfo->yOffset);
				fFontLineHeight=float(pCurCharInfo->lineHeight);

				if ((fCurX+fFontOffsetX+fFontWidth)-m_v3Position.x > m_fLimitWidth)
				{
					if (m_isMultiLine)
					{
						fCurX=fStanX;
						fCurY+=fFontMaxHeight;
						fFontMaxHeight=0.0f;
					}
					else
					{
						break;
					}
				}

				if (pClipRect)
				{
					if (fCurY <= pClipRect->top)
					{
						fCurX += fFontAdvance;
						continue;
					}
				}

				fFontSx = fCurX + fFontOffsetX - 0.5f;
				fFontSy = fCurY + fFontOffsetY - 0.5f;
				fFontEx = fFontSx + fFontWidth;
				fFontEy = fFontSy + fFontHeight;

				pFontTexture->SelectTexture(pCurCharInfo->index);
				#ifdef ENABLE_BATCHED_TEXT_RENDERING
					std::vector<SVertex>& vtxBatch = GetTextVertexBatch(vtxBatches, pFontTexture->GetD3DTexture());
				#else
					STATEMANAGER.SetTexture(0, pFontTexture->GetD3DTexture());
				#endif

				akVertex[0].u=pCurCharInfo->left;
				akVertex[0].v=pCurCharInfo->top;
				akVertex[1].u=pCurCharInfo->left;
				akVertex[1].v=pCurCharInfo->bottom;
				akVertex[2].u=pCurCharInfo->right;
				akVertex[2].v=pCurCharInfo->top;
				akVertex[3].u=pCurCharInfo->right;
				akVertex[3].v=pCurCharInfo->bottom;

				akVertex[3].color = akVertex[2].color = akVertex[1].color = akVertex[0].color = m_dwOutLineColor;

				float feather = 0.0f; // m_fFontFeather

				akVertex[0].y=fFontSy-feather;
				akVertex[1].y=fFontEy+feather;
				akVertex[2].y=fFontSy-feather;
				akVertex[3].y=fFontEy+feather-kFontQuadEndCorrection;

				akVertex[0].x=fFontSx-fFontHalfWeight-feather;
				akVertex[1].x=fFontSx-fFontHalfWeight-feather;
				akVertex[2].x=fFontEx-fFontHalfWeight+feather-kFontQuadEndCorrection;
				akVertex[3].x=fFontEx-fFontHalfWeight+feather-kFontQuadEndCorrection;

#ifdef ENABLE_BATCHED_TEXT_RENDERING
					AppendQuadAsTriangleList(vtxBatch, akVertex);
#else
					if (SetTextPDTStream((SPDTVertex*)akVertex, 4))
						STATEMANAGER.DrawPrimitive(D3DPT_TRIANGLESTRIP, 0, 2);
#endif

				akVertex[0].x=fFontSx+fFontHalfWeight-feather;
				akVertex[1].x=fFontSx+fFontHalfWeight-feather;
				akVertex[2].x=fFontEx+fFontHalfWeight+feather-kFontQuadEndCorrection;
				akVertex[3].x=fFontEx+fFontHalfWeight+feather-kFontQuadEndCorrection;

#ifdef ENABLE_BATCHED_TEXT_RENDERING
					AppendQuadAsTriangleList(vtxBatch, akVertex);
#else
					if (SetTextPDTStream((SPDTVertex*)akVertex, 4))
						STATEMANAGER.DrawPrimitive(D3DPT_TRIANGLESTRIP, 0, 2);
#endif

				akVertex[0].x=fFontSx-feather;
				akVertex[1].x=fFontSx-feather;
				akVertex[2].x=fFontEx+feather-kFontQuadEndCorrection;
				akVertex[3].x=fFontEx+feather-kFontQuadEndCorrection;

				akVertex[0].y=fFontSy-fFontHalfWeight-feather;
				akVertex[1].y=fFontEy-fFontHalfWeight+feather;
				akVertex[2].y=fFontSy-fFontHalfWeight-feather;
				akVertex[3].y=fFontEy-fFontHalfWeight+feather-kFontQuadEndCorrection;

#ifdef ENABLE_BATCHED_TEXT_RENDERING
					AppendQuadAsTriangleList(vtxBatch, akVertex);
#else
					// 20041216.myevan.DrawPrimitiveUP
					if (SetTextPDTStream((SPDTVertex*)akVertex, 4))
						STATEMANAGER.DrawPrimitive(D3DPT_TRIANGLESTRIP, 0, 2);
#endif

				akVertex[0].y=fFontSy+fFontHalfWeight-feather;
				akVertex[1].y=fFontEy+fFontHalfWeight+feather;
				akVertex[2].y=fFontSy+fFontHalfWeight-feather;
				akVertex[3].y=fFontEy+fFontHalfWeight+feather-kFontQuadEndCorrection;

#ifdef ENABLE_BATCHED_TEXT_RENDERING
					AppendQuadAsTriangleList(vtxBatch, akVertex);
#else
					// 20041216.myevan.DrawPrimitiveUP
					if (SetTextPDTStream((SPDTVertex*)akVertex, 4))
						STATEMANAGER.DrawPrimitive(D3DPT_TRIANGLESTRIP, 0, 2);
#endif

				fFontMaxHeight=std::max<float>(fFontMaxHeight, fFontLineHeight);
				fCurX += fFontAdvance;
			}
		}

		fCurX=fStanX;
		fCurY=fStanY;
		fFontMaxHeight=0.0f;

		for (int i = 0; i < m_pCharInfoVector.size(); ++i)
		{
			pCurCharInfo = m_pCharInfoVector[i];

			fFontWidth=float(pCurCharInfo->width);
			fFontHeight=float(pCurCharInfo->height);
			fFontAdvance=float(pCurCharInfo->advance);
			fFontOffsetX=float(pCurCharInfo->xOffset);
			fFontOffsetY=float(pCurCharInfo->yOffset);
			fFontLineHeight=float(pCurCharInfo->lineHeight);

			if ((fCurX+fFontOffsetX+fFontWidth)-m_v3Position.x > m_fLimitWidth)
			{
				if (m_isMultiLine)
				{
					fCurX=fStanX;
					fCurY+=fFontMaxHeight;
					fFontMaxHeight=0.0f;
				}
				else
				{
					break;
				}
			}

			if (pClipRect)
			{
				if (fCurY <= pClipRect->top)
				{
					fCurX += fFontAdvance;
					continue;
				}
			}

			fFontSx = fCurX+fFontOffsetX-0.5f;
			fFontSy = fCurY+fFontOffsetY-0.5f;
			fFontEx = fFontSx + fFontWidth;
			fFontEy = fFontSy + fFontHeight;

			pFontTexture->SelectTexture(pCurCharInfo->index);
#ifdef ENABLE_BATCHED_TEXT_RENDERING
				std::vector<SVertex>& vtxBatch = GetTextVertexBatch(vtxBatches, pFontTexture->GetD3DTexture());
#else
				STATEMANAGER.SetTexture(0, pFontTexture->GetD3DTexture());
#endif

			akVertex[0].x=fFontSx;
			akVertex[0].y=fFontSy;
			akVertex[0].u=pCurCharInfo->left;
			akVertex[0].v=pCurCharInfo->top;

			akVertex[1].x=fFontSx;
			akVertex[1].y=fFontEy;
			akVertex[1].u=pCurCharInfo->left;
			akVertex[1].v=pCurCharInfo->bottom;

			akVertex[2].x=fFontEx-kFontQuadEndCorrection;
			akVertex[2].y=fFontSy-kFontQuadEndCorrection;
			akVertex[2].u=pCurCharInfo->right;
			akVertex[2].v=pCurCharInfo->top;

			akVertex[3].x=fFontEx-kFontQuadEndCorrection;
			akVertex[3].y=fFontEy-kFontQuadEndCorrection;
			akVertex[3].u=pCurCharInfo->right;
			akVertex[3].v=pCurCharInfo->bottom;

			akVertex[0].color = akVertex[1].color = akVertex[2].color = akVertex[3].color = m_dwColorInfoVector[i];

#ifdef ENABLE_BATCHED_TEXT_RENDERING
					AppendQuadAsTriangleList(vtxBatch, akVertex);
#else
					if (SetTextPDTStream((SPDTVertex*)akVertex, 4))
						STATEMANAGER.DrawPrimitive(D3DPT_TRIANGLESTRIP, 0, 2);
#endif

			fFontMaxHeight=std::max<float>(fFontMaxHeight, fFontLineHeight);
			fCurX += fFontAdvance;
		}
	}


#ifdef ENABLE_BATCHED_TEXT_RENDERING
	for (TTextVertexBatchVector::const_iterator it = vtxBatches.begin(); it != vtxBatches.end(); ++it)
	{
		const TTextVertexBatch& c_rBatch = *it;
		const std::vector<SVertex>& c_rvtxBatch = c_rBatch.vtxBatch;
		if (c_rvtxBatch.empty())
			continue;

		STATEMANAGER.SetTexture(0, c_rBatch.pTexture);
#ifdef TEXTLINE_OPTIMIZATION
		if (!DrawTextVertexBatch(c_rvtxBatch))
		{
			// DEV: po błędzie blokady bufora przerywamy tylko bieżący tekst; stany DirectX zostaną odtworzone poniżej.
			break;
		}
#else
		if (FAILED(STATEMANAGER.DrawPrimitiveUP(D3DPT_TRIANGLELIST, c_rvtxBatch.size() / 3, c_rvtxBatch.data(), sizeof(SVertex))))
		{
			// DEV: błąd rysowania nie może przejść dalej z nieaktualnym stanem tekstury.
			break;
		}
#endif
	}
#endif

	if (m_isCursor)
	{
		// Draw Cursor
		float sx, sy, ex, ey;
		TDiffuse diffuse;

		int curpos = CIME::GetCurPos();
		int compend = curpos + CIME::GetCompLen();

		__GetTextPos(curpos, &sx, &sy);

		// If Composition
		if(curpos<compend)
		{
			diffuse = 0x7fffffff;
			__GetTextPos(compend, &ex, &sy);
		}
		else
		{
			diffuse = 0xffffffff;
			ex = sx + 2;
		}

		// FOR_ARABIC_ALIGN
		if (defCodePage == CP_ARABIC)
		{
			sx += m_v3Position.x - m_textWidth;
			ex += m_v3Position.x - m_textWidth;
			sy += m_v3Position.y;
			ey = sy + m_textHeight;
		}
		else
		{
			sx += m_v3Position.x;
			sy += m_v3Position.y;
			ex += m_v3Position.x;
			ey = sy + m_textHeight;
		}

		switch (m_vAlign)
		{
			case VERTICAL_ALIGN_BOTTOM:
				sy -= m_textHeight;
				break;

			case VERTICAL_ALIGN_CENTER:
				sy -= float(m_textHeight) / 2.0f;
				break;
		}

		TPDTVertex vertices[4];
		vertices[0].diffuse = diffuse;
		vertices[1].diffuse = diffuse;
		vertices[2].diffuse = diffuse;
		vertices[3].diffuse = diffuse;
		vertices[0].position = TPosition(sx, sy, 0.0f);
		vertices[1].position = TPosition(ex, sy, 0.0f);
		vertices[2].position = TPosition(sx, ey, 0.0f);
		vertices[3].position = TPosition(ex, ey, 0.0f);

		STATEMANAGER.SetTexture(0, NULL);

		CGraphicBase::SetDefaultIndexBuffer(CGraphicBase::DEFAULT_IB_FILL_RECT);
		if (SetTextPDTStream(vertices, 4))
			STATEMANAGER.DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, 4, 0, 2);

		int ulbegin = CIME::GetULBegin();
		int ulend = CIME::GetULEnd();

		if(ulbegin < ulend)
		{
			__GetTextPos(curpos+ulbegin, &sx, &sy);
			__GetTextPos(curpos+ulend, &ex, &sy);

			sx += m_v3Position.x;
			sy += m_v3Position.y + m_textHeight;
			ex += m_v3Position.x;
			ey = sy + 2;

			vertices[0].diffuse = 0xFFFF0000;
			vertices[1].diffuse = 0xFFFF0000;
			vertices[2].diffuse = 0xFFFF0000;
			vertices[3].diffuse = 0xFFFF0000;
			vertices[0].position = TPosition(sx, sy, 0.0f);
			vertices[1].position = TPosition(ex, sy, 0.0f);
			vertices[2].position = TPosition(sx, ey, 0.0f);
			vertices[3].position = TPosition(ex, ey, 0.0f);

			STATEMANAGER.DrawIndexedPrimitiveUP(D3DPT_TRIANGLELIST, 0, 4, 2, c_FillRectIndices, D3DFMT_INDEX16, vertices, sizeof(TPDTVertex));
		}
	}

	STATEMANAGER.RestoreRenderState(D3DRS_SRCBLEND);
	STATEMANAGER.RestoreRenderState(D3DRS_DESTBLEND);

	STATEMANAGER.SetRenderState(D3DRS_FOGENABLE, dwFogEnable);
	STATEMANAGER.SetRenderState(D3DRS_LIGHTING, dwLighting);

	if (!m_hyperlinkVector.empty())
	{
		int lx = gs_mx - m_v3Position.x;
		int ly = gs_my - m_v3Position.y;

		if (GetDefaultCodePage() == CP_ARABIC)
		{
			lx = -lx;
			ly = -ly + m_textHeight;
		}

		if (lx >= 0 && ly >= 0 && lx < m_textWidth && ly < m_textHeight)
		{
			auto it = m_hyperlinkVector.begin();

			while (it != m_hyperlinkVector.end())
			{
				SHyperlink & link = *it++;
				if (lx >= link.sx && lx < link.ex)
				{
					gs_hyperlinkText = link.text;
					/*
					OutputDebugStringW(link.text.c_str());
					OutputDebugStringW(L"\n");
					*/
					break;
				}
			}
		}
	}

#ifdef ENABLE_EMOJI_SYSTEM
	if (m_emojiVector.empty() == false)
	{
		for(auto& rEmo : m_emojiVector)
		{
			if (rEmo.pInstance)
			{
				rEmo.pInstance->SetPosition(fStanX + rEmo.x, (fStanY + 7.0) - (rEmo.pInstance->GetHeight() / 2));
				rEmo.pInstance->Render();
			}
		}
	}
#endif
}

void CGraphicTextInstance::CreateSystem(UINT uCapacity)
{
	ms_kPool.Create(uCapacity);
}

void CGraphicTextInstance::DestroySystem()
{
	ms_kPool.Destroy();
}

CGraphicTextInstance* CGraphicTextInstance::New()
{
#ifdef ENABLE_DYNAMIC_FONTS
	CGraphicTextInstance* t = ms_kPool.Alloc();
	__GraphicTextInstancesList(t);
	return t;
#else
	return ms_kPool.Alloc();
#endif
}

void CGraphicTextInstance::Delete(CGraphicTextInstance* pkInst)
{
#ifdef ENABLE_DYNAMIC_FONTS
	__GraphicTextInstancesList(pkInst, false);
#endif

	pkInst->Destroy();
	ms_kPool.Free(pkInst);
}

void CGraphicTextInstance::ShowCursor()
{
	m_isCursor = true;
}

void CGraphicTextInstance::HideCursor()
{
	m_isCursor = false;
}

void CGraphicTextInstance::ShowOutLine()
{
	m_isOutline = true;
}

void CGraphicTextInstance::HideOutLine()
{
	m_isOutline = false;
}

void CGraphicTextInstance::SetColor(DWORD color)
{
	if (m_dwTextColor != color)
	{
		for (int i = 0; i < m_pCharInfoVector.size(); ++i)
			if (m_dwColorInfoVector[i] == m_dwTextColor)
				m_dwColorInfoVector[i] = color;

		m_dwTextColor = color;
	}
}

void CGraphicTextInstance::SetColor(float r, float g, float b, float a)
{
	SetColor(D3DXCOLOR(r, g, b, a));
}

void CGraphicTextInstance::SetOutLineColor(DWORD color)
{
	m_dwOutLineColor=color;
}

void CGraphicTextInstance::SetOutLineColor(float r, float g, float b, float a)
{
	m_dwOutLineColor=D3DXCOLOR(r, g, b, a);
}

void CGraphicTextInstance::SetSecret(bool Value)
{
	m_isSecret = Value;
}

void CGraphicTextInstance::SetOutline(bool Value)
{
	m_isOutline = Value;
}

void CGraphicTextInstance::SetFeather(bool Value)
{
	if (Value)
	{
		m_fFontFeather = c_fFontFeather;
	}
	else
	{
		m_fFontFeather = 0.0f;
	}
}

void CGraphicTextInstance::SetMultiLine(bool Value)
{
	m_isMultiLine = Value;
}

void CGraphicTextInstance::SetHorizonalAlign(int hAlign)
{
	m_hAlign = hAlign;
}

void CGraphicTextInstance::SetVerticalAlign(int vAlign)
{
	m_vAlign = vAlign;
}

void CGraphicTextInstance::SetMax(int iMax)
{
	m_iMax = iMax;
}

void CGraphicTextInstance::SetLimitWidth(float fWidth)
{
	m_fLimitWidth = fWidth;
}

void CGraphicTextInstance::SetValueString(const string& c_stValue)
{
	if (0 == m_stText.compare(c_stValue))
		return;

	m_stText = c_stValue;
	m_isUpdate = false;
}

void CGraphicTextInstance::SetValue(const char* c_szText, size_t len)
{
	if (0 == m_stText.compare(c_szText))
		return;

	m_stText = c_szText;
	m_isUpdate = false;
}

#ifdef ENABLE_DYNAMIC_FONTS
void CGraphicTextInstance::SetDynamicFont(bool f)
{
	dynamic_font_off = f;
	__GraphicTextInstancesList(this);
}
#endif

void CGraphicTextInstance::SetPosition(float fx, float fy, float fz)
{
	m_v3Position.x = fx;
	m_v3Position.y = fy;
	m_v3Position.z = fz;
}

void CGraphicTextInstance::SetTextPointer(CGraphicText* pText)
{
#ifdef ENABLE_DYNAMIC_FONTS
	if (pkDefaultFont_RELOAD && !dynamic_font_off)
	{
		m_roText = pkDefaultFont_RELOAD;
		return;
	}
#endif

	m_roText = pText;
    m_isUpdate = false;
    Update();

}

CGraphicText* CGraphicTextInstance::GetTextPointer() const
{
	return m_roText.GetPointer();
}

const std::string & CGraphicTextInstance::GetValueStringReference()
{
	return m_stText;
}

WORD CGraphicTextInstance::GetTextLineCount()
{
	CGraphicFontTexture::TCharacterInfomation* pCurCharInfo;
	CGraphicFontTexture::TPCharacterInfomationVector::iterator itor;

	float fx = 0.0f;
	WORD wLineCount = 1;
	for (itor=m_pCharInfoVector.begin(); itor!=m_pCharInfoVector.end(); ++itor)
	{
		pCurCharInfo = *itor;

		float fFontWidth=float(pCurCharInfo->width);
		float fFontOffsetX=float(pCurCharInfo->xOffset);
		float fFontAdvance=float(pCurCharInfo->advance);
		//float fFontHeight=float(pCurCharInfo->height);

		if (fx+fFontOffsetX+fFontWidth > m_fLimitWidth)
		{
			fx = 0.0f;
			++wLineCount;
		}

		fx += fFontAdvance;
	}

	return wLineCount;
}

void CGraphicTextInstance::GetTextSize(int* pRetWidth, int* pRetHeight)
{
	*pRetWidth = m_textWidth;
	*pRetHeight = m_textHeight;
}

int CGraphicTextInstance::PixelPositionToCharacterPosition(int iPixelPosition)
{
	int icurPosition = 0;
	for (int i = 0; i < (int)m_pCharInfoVector.size(); ++i)
	{
		CGraphicFontTexture::TCharacterInfomation* pCurCharInfo = m_pCharInfoVector[i];
		icurPosition += pCurCharInfo->advance;

		if (iPixelPosition < icurPosition)
			return i;
	}

	return -1;
}

int CGraphicTextInstance::GetHorizontalAlign()
{
	return m_hAlign;
}

#ifdef ENABLE_NEW_EVENT_STRUCT
WORD CGraphicTextInstance::GetLineHeight() const
{
	return m_textHeight;
}
#endif

void CGraphicTextInstance::__Initialize()
{
	m_roText = NULL;

	m_hAlign = HORIZONTAL_ALIGN_LEFT;
	m_vAlign = VERTICAL_ALIGN_TOP;

	m_iMax = 0;
	m_fLimitWidth = 1600.0f;

	m_isCursor = false;
	m_isSecret = false;
	m_isMultiLine = false;

	m_isOutline = false;
	m_fFontFeather = c_fFontFeather;

	m_isUpdate = false;

	m_textWidth = 0;
	m_textHeight = 0;

	m_v3Position.x = m_v3Position.y = m_v3Position.z = 0.0f;
	m_dwOutLineColor=0xff000000;
#ifdef ENABLE_DYNAMIC_FONTS
	dynamic_font_off = false;
#endif
}

void CGraphicTextInstance::Destroy()
{
	m_stText="";
	m_pCharInfoVector.clear();
	m_dwColorInfoVector.clear();
	m_hyperlinkVector.clear();
#ifdef ENABLE_DYNAMIC_FONTS
	__GraphicTextInstancesList(this, false);
#endif

#ifdef ENABLE_EMOJI_SYSTEM
	for (auto & rEmo : m_emojiVector)
	{
		if (rEmo.pInstance)
			CGraphicImageInstance::Delete(rEmo.pInstance);
	}
	m_emojiVector.clear();
#endif

	__Initialize();
}

CGraphicTextInstance::CGraphicTextInstance()
{
	__Initialize();
#ifdef ENABLE_DYNAMIC_FONTS
	__GraphicTextInstancesList(this);
#endif
}

CGraphicTextInstance::~CGraphicTextInstance()
{
	Destroy();
}
//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec
