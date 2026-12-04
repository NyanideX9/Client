/*
 * File Name : PythonBackgroundBlur.cpp
 * Author    : BestStudio
 * Version   : 1.0
 * Date      : 2026-11-13
 */
#include "StdAfx.h"
#include "PythonBackgroundBlur.h"

#ifdef ENABLE_UI_BACKGROUND_BLUR
#include "../EterLib/StateManager.h"
#include "PythonWindowManager.h"
#include <algorithm>

namespace
{
	const int BLUR_PAD = 16;

	struct SBlurVertex
	{
		float x, y, z, rhw;
		float u, v;
	};

	const char* c_szBlurShader =
		"sampler2D s0 : register(s0);\n"
		"float4 texel : register(c0);\n"
		"float4 main(float2 uv : TEXCOORD0) : COLOR0 {\n"
		" float2 t = texel.xy * texel.z;\n"
		" float3 c = tex2D(s0, uv).rgb * 0.25;\n"
		" c += (tex2D(s0, uv + float2(t.x, 0)).rgb + tex2D(s0, uv - float2(t.x, 0)).rgb\n"
		"     + tex2D(s0, uv + float2(0, t.y)).rgb + tex2D(s0, uv - float2(0, t.y)).rgb) * 0.125;\n"
		" c += (tex2D(s0, uv + t).rgb + tex2D(s0, uv - t).rgb\n"
		"     + tex2D(s0, uv + float2(t.x, -t.y)).rgb + tex2D(s0, uv + float2(-t.x, t.y)).rgb) * 0.0625;\n"
		" return float4(c, 1.0);\n"
		"}\n";
}

CPythonBackgroundBlur& CPythonBackgroundBlur::Instance()
{
	static CPythonBackgroundBlur* s_pInstance = new CPythonBackgroundBlur;
	return *s_pInstance;
}

CPythonBackgroundBlur::CPythonBackgroundBlur() :
	m_bEnabled(true), m_bShaderFailed(false), m_uWidth(0), m_uHeight(0), m_format(D3DFMT_UNKNOWN),
	m_pFull(nullptr), m_pHalf(nullptr), m_pQuarter(nullptr), m_pShader(nullptr)
{
}

void CPythonBackgroundBlur::ReleaseResources()
{
	if (m_pFull)	{ m_pFull->Release();		m_pFull = nullptr; }
	if (m_pHalf)	{ m_pHalf->Release();		m_pHalf = nullptr; }
	if (m_pQuarter)	{ m_pQuarter->Release();	m_pQuarter = nullptr; }
	m_uWidth = m_uHeight = 0;
}

bool CPythonBackgroundBlur::CreateResources(UINT uWidth, UINT uHeight, D3DFORMAT format)
{
	ReleaseResources();
	LPDIRECT3DDEVICE9 pDevice = STATEMANAGER.GetDevice();
	if (!pDevice)
		return false;

	if (FAILED(pDevice->CreateTexture(uWidth, uHeight, 1, D3DUSAGE_RENDERTARGET, format, D3DPOOL_DEFAULT, &m_pFull, nullptr))
		|| FAILED(pDevice->CreateTexture((std::max)(1U, uWidth / 2), (std::max)(1U, uHeight / 2), 1, D3DUSAGE_RENDERTARGET, format, D3DPOOL_DEFAULT, &m_pHalf, nullptr))
		|| FAILED(pDevice->CreateTexture((std::max)(1U, uWidth / 4), (std::max)(1U, uHeight / 4), 1, D3DUSAGE_RENDERTARGET, format, D3DPOOL_DEFAULT, &m_pQuarter, nullptr)))
	{
		TraceError("CPythonBackgroundBlur: render targets could not be created (%ux%u)", uWidth, uHeight);
		ReleaseResources();
		return false;
	}

	if (!m_pShader && !m_bShaderFailed)
	{
		LPD3DXBUFFER pCode = nullptr;
		LPD3DXBUFFER pError = nullptr;
		if (SUCCEEDED(D3DXCompileShader(c_szBlurShader, (UINT) strlen(c_szBlurShader), nullptr, nullptr, "main", "ps_2_0", 0, &pCode, &pError, nullptr)) && pCode)
			pDevice->CreatePixelShader(reinterpret_cast<const DWORD*>(pCode->GetBufferPointer()), &m_pShader);
		else
			TraceError("CPythonBackgroundBlur shader: %s", pError ? (const char*) pError->GetBufferPointer() : "?");
		if (pCode)
			pCode->Release();
		if (pError)
			pError->Release();
		m_bShaderFailed = (m_pShader == nullptr);
	}

	m_uWidth = uWidth;
	m_uHeight = uHeight;
	m_format = format;
	return true;
}

void CPythonBackgroundBlur::Draw(const RECT& rcWindow)
{
	if (!m_bEnabled || m_bShaderFailed)
		return;

	LPDIRECT3DDEVICE9 pDevice = STATEMANAGER.GetDevice();
	if (!pDevice)
		return;

	LPDIRECT3DSURFACE9 pTarget = nullptr;
	if (FAILED(pDevice->GetRenderTarget(0, &pTarget)) || !pTarget)
		return;

	D3DSURFACE_DESC kDesc;
	pTarget->GetDesc(&kDesc);
	if (kDesc.Width != m_uWidth || kDesc.Height != m_uHeight || kDesc.Format != m_format || !m_pFull)
	{
		if (!CreateResources(kDesc.Width, kDesc.Height, kDesc.Format) || !m_pShader)
		{
			pTarget->Release();
			return;
		}
	}

	const long lScreenW = UI::CWindowManager::Instance().GetScreenWidth();
	const long lScreenH = UI::CWindowManager::Instance().GetScreenHeight();
	const float fSX = lScreenW > 0 ? float(kDesc.Width) / float(lScreenW) : 1.0f;
	const float fSY = lScreenH > 0 ? float(kDesc.Height) / float(lScreenH) : 1.0f;

	RECT rcDst;
	rcDst.left = (std::max)(0L, long(rcWindow.left * fSX));
	rcDst.top = (std::max)(0L, long(rcWindow.top * fSY));
	rcDst.right = (std::min)(long(kDesc.Width), long(rcWindow.right * fSX));
	rcDst.bottom = (std::min)(long(kDesc.Height), long(rcWindow.bottom * fSY));
	if (rcDst.right - rcDst.left < 4 || rcDst.bottom - rcDst.top < 4)
	{
		pTarget->Release();
		return;
	}

	RECT rcSrc;
	rcSrc.left = (std::max)(0L, rcDst.left - BLUR_PAD);
	rcSrc.top = (std::max)(0L, rcDst.top - BLUR_PAD);
	rcSrc.right = (std::min)(long(kDesc.Width), rcDst.right + BLUR_PAD);
	rcSrc.bottom = (std::min)(long(kDesc.Height), rcDst.bottom + BLUR_PAD);
	const long lW = rcSrc.right - rcSrc.left;
	const long lH = rcSrc.bottom - rcSrc.top;

	LPDIRECT3DSURFACE9 pFull = nullptr, pHalf = nullptr, pQuarter = nullptr;
	m_pFull->GetSurfaceLevel(0, &pFull);
	m_pHalf->GetSurfaceLevel(0, &pHalf);
	m_pQuarter->GetSurfaceLevel(0, &pQuarter);

	RECT rcFull = { 0, 0, lW, lH };
	RECT rcHalf = { 0, 0, (std::max)(1L, lW / 2), (std::max)(1L, lH / 2) };
	RECT rcQuarter = { 0, 0, (std::max)(1L, lW / 4), (std::max)(1L, lH / 4) };

	bool bOk = pFull && pHalf && pQuarter
		&& SUCCEEDED(pDevice->StretchRect(pTarget, &rcSrc, pFull, &rcFull, D3DTEXF_NONE))
		&& SUCCEEDED(pDevice->StretchRect(pFull, &rcFull, pHalf, &rcHalf, D3DTEXF_LINEAR))
		&& SUCCEEDED(pDevice->StretchRect(pHalf, &rcHalf, pQuarter, &rcQuarter, D3DTEXF_LINEAR));

	if (pFull) pFull->Release();
	if (pHalf) pHalf->Release();
	if (pQuarter) pQuarter->Release();
	pTarget->Release();

	if (!bOk)
		return;

	const float fQW = float((std::max)(1U, m_uWidth / 4));
	const float fQH = float((std::max)(1U, m_uHeight / 4));
	const float u0 = (float(rcDst.left - rcSrc.left) / 4.0f) / fQW;
	const float v0 = (float(rcDst.top - rcSrc.top) / 4.0f) / fQH;
	const float u1 = (float(rcDst.right - rcSrc.left) / 4.0f) / fQW;
	const float v1 = (float(rcDst.bottom - rcSrc.top) / 4.0f) / fQH;

	const float x0 = float(rcDst.left) - 0.5f, y0 = float(rcDst.top) - 0.5f;
	const float x1 = float(rcDst.right) - 0.5f, y1 = float(rcDst.bottom) - 0.5f;
	const SBlurVertex aVertex[4] =
	{
		{ x0, y0, 0.0f, 1.0f, u0, v0 },
		{ x1, y0, 0.0f, 1.0f, u1, v0 },
		{ x0, y1, 0.0f, 1.0f, u0, v1 },
		{ x1, y1, 0.0f, 1.0f, u1, v1 },
	};

	STATEMANAGER.SaveRenderState(D3DRS_ZENABLE, FALSE);
	STATEMANAGER.SaveRenderState(D3DRS_ZWRITEENABLE, FALSE);
	STATEMANAGER.SaveRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
	STATEMANAGER.SaveRenderState(D3DRS_ALPHATESTENABLE, FALSE);
	STATEMANAGER.SaveRenderState(D3DRS_FOGENABLE, FALSE);
	STATEMANAGER.SaveRenderState(D3DRS_LIGHTING, FALSE);
	STATEMANAGER.SaveRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
	STATEMANAGER.SaveTexture(0, m_pQuarter);
	STATEMANAGER.SaveTexture(1, nullptr);
	STATEMANAGER.SaveTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
	STATEMANAGER.SaveTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
	STATEMANAGER.SaveTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
	STATEMANAGER.SaveTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
	STATEMANAGER.SaveTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
	STATEMANAGER.SaveSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
	STATEMANAGER.SaveSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
	STATEMANAGER.SaveSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
	STATEMANAGER.SaveSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
	STATEMANAGER.SaveSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
	STATEMANAGER.SaveVertexShader(nullptr);
	STATEMANAGER.SavePixelShader(m_pShader);
	STATEMANAGER.SaveFVF(D3DFVF_XYZRHW | D3DFVF_TEX1);

	const float afTexel[4] = { 1.0f / fQW, 1.0f / fQH, 1.0f, 0.0f };
	pDevice->SetPixelShaderConstantF(0, afTexel, 1);
	STATEMANAGER.DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, aVertex, sizeof(SBlurVertex));

	STATEMANAGER.RestoreFVF();
	STATEMANAGER.RestorePixelShader();
	STATEMANAGER.RestoreVertexShader();
	STATEMANAGER.RestoreSamplerState(0, D3DSAMP_MIPFILTER);
	STATEMANAGER.RestoreSamplerState(0, D3DSAMP_MAGFILTER);
	STATEMANAGER.RestoreSamplerState(0, D3DSAMP_MINFILTER);
	STATEMANAGER.RestoreSamplerState(0, D3DSAMP_ADDRESSV);
	STATEMANAGER.RestoreSamplerState(0, D3DSAMP_ADDRESSU);
	STATEMANAGER.RestoreTextureStageState(1, D3DTSS_COLOROP);
	STATEMANAGER.RestoreTextureStageState(0, D3DTSS_ALPHAARG1);
	STATEMANAGER.RestoreTextureStageState(0, D3DTSS_ALPHAOP);
	STATEMANAGER.RestoreTextureStageState(0, D3DTSS_COLORARG1);
	STATEMANAGER.RestoreTextureStageState(0, D3DTSS_COLOROP);
	STATEMANAGER.RestoreTexture(1);
	STATEMANAGER.RestoreTexture(0);
	STATEMANAGER.RestoreRenderState(D3DRS_CULLMODE);
	STATEMANAGER.RestoreRenderState(D3DRS_LIGHTING);
	STATEMANAGER.RestoreRenderState(D3DRS_FOGENABLE);
	STATEMANAGER.RestoreRenderState(D3DRS_ALPHATESTENABLE);
	STATEMANAGER.RestoreRenderState(D3DRS_ALPHABLENDENABLE);
	STATEMANAGER.RestoreRenderState(D3DRS_ZWRITEENABLE);
	STATEMANAGER.RestoreRenderState(D3DRS_ZENABLE);
}
#endif
