#pragma once

/**
 * GrpShaderFX.h
 * D3DXEffect wrapper for HLSL shader management
 * Part of GPU Skinning System
 */

#include "../UserInterface/Locale_inc.h"

#ifdef ENABLE_GPU_SKINNING

#include "GrpBase.h"
#include <string>

//////////////////////////////////////////////////////////////////////////
// GrpShaderConstant - Shader parameter wrapper with dirty flag caching
//////////////////////////////////////////////////////////////////////////
class GrpShaderConstant
{
public:
	GrpShaderConstant() : m_pEffect(NULL), m_hParam(NULL), m_bInitialized(false)
	{
		memset(&m_cachedValue, 0, sizeof(m_cachedValue));
		m_pCachedTexture = NULL;
	}
	GrpShaderConstant(LPD3DXEFFECT pEffect, D3DXHANDLE hParam) : m_pEffect(pEffect), m_hParam(hParam), m_bInitialized(false)
	{
		memset(&m_cachedValue, 0, sizeof(m_cachedValue));
		m_pCachedTexture = NULL;
	}

	bool IsValid() const { return m_pEffect != NULL && m_hParam != NULL; }

	void SetFloat(float fValue)
	{
		if (IsValid())
		{
			if (m_bInitialized && m_cachedValue.fValue == fValue)
				return;
			m_cachedValue.fValue = fValue;
			m_bInitialized = true;
			m_pEffect->SetFloat(m_hParam, fValue);
		}
	}

	void SetInt(int iValue)
	{
		if (IsValid())
		{
			if (m_bInitialized && m_cachedValue.iValue == iValue)
				return;
			m_cachedValue.iValue = iValue;
			m_bInitialized = true;
			m_pEffect->SetInt(m_hParam, iValue);
		}
	}

	void SetBool(BOOL bValue)
	{
		if (IsValid())
		{
			if (m_bInitialized && m_cachedValue.bValue == bValue)
				return;
			m_cachedValue.bValue = bValue;
			m_bInitialized = true;
			m_pEffect->SetBool(m_hParam, bValue);
		}
	}

	void SetVector3(float x, float y, float z)
	{
		if (IsValid())
		{
			D3DXVECTOR4 v(x, y, z, 0.0f);
			if (m_bInitialized && IsSameVector4(v))
				return;
			m_cachedValue.v4[0] = x;
			m_cachedValue.v4[1] = y;
			m_cachedValue.v4[2] = z;
			m_cachedValue.v4[3] = 0.0f;
			m_bInitialized = true;
			m_pEffect->SetVector(m_hParam, &v);
		}
	}

	void SetVector3(const D3DXVECTOR3& v)
	{
		SetVector3(v.x, v.y, v.z);
	}

	void SetVector4(float x, float y, float z, float w)
	{
		if (IsValid())
		{
			D3DXVECTOR4 v(x, y, z, w);
			if (m_bInitialized && IsSameVector4(v))
				return;
			m_cachedValue.v4[0] = x;
			m_cachedValue.v4[1] = y;
			m_cachedValue.v4[2] = z;
			m_cachedValue.v4[3] = w;
			m_bInitialized = true;
			m_pEffect->SetVector(m_hParam, &v);
		}
	}

	void SetVector4(const D3DXVECTOR4& v)
	{
		if (IsValid())
		{
			if (m_bInitialized && IsSameVector4(v))
				return;
			m_cachedValue.v4[0] = v.x;
			m_cachedValue.v4[1] = v.y;
			m_cachedValue.v4[2] = v.z;
			m_cachedValue.v4[3] = v.w;
			m_bInitialized = true;
			m_pEffect->SetVector(m_hParam, &v);
		}
	}

	void SetMatrix(const D3DXMATRIX& mat)
	{
		if (IsValid())
		{
			// Matrices change frequently (world/bone transforms), skip caching
			m_pEffect->SetMatrix(m_hParam, &mat);
		}
	}

	void SetMatrixTranspose(const D3DXMATRIX& mat)
	{
		if (IsValid())
		{
			// Matrices change frequently, skip caching
			m_pEffect->SetMatrixTranspose(m_hParam, &mat);
		}
	}

	void SetMatrixArray(const D3DXMATRIX* pMatrices, UINT count)
	{
		if (IsValid())
		{
			// Bone arrays always change per model, skip caching
			m_pEffect->SetMatrixArray(m_hParam, pMatrices, count);
		}
	}

	void SetMatrixTransposeArray(const D3DXMATRIX* pMatrices, UINT count)
	{
		if (IsValid())
		{
			// Bone arrays always change per model, skip caching
			m_pEffect->SetMatrixTransposeArray(m_hParam, pMatrices, count);
		}
	}

	void SetFloatArray(const float* pData, UINT count)
	{
		if (IsValid())
		{
			// Arrays typically change, skip caching
			m_pEffect->SetFloatArray(m_hParam, pData, count);
		}
	}

	void SetTexture(LPDIRECT3DBASETEXTURE9 pTexture)
	{
		if (IsValid())
		{
			if (m_bInitialized && m_pCachedTexture == pTexture)
				return;
			m_pCachedTexture = pTexture;
			m_bInitialized = true;
			m_pEffect->SetTexture(m_hParam, pTexture);
		}
	}

	// Force set without dirty check (use for initialization)
	void ForceSetFloat(float fValue)
	{
		if (IsValid())
		{
			m_cachedValue.fValue = fValue;
			m_bInitialized = true;
			m_pEffect->SetFloat(m_hParam, fValue);
		}
	}

	void ForceSetBool(BOOL bValue)
	{
		if (IsValid())
		{
			m_cachedValue.bValue = bValue;
			m_bInitialized = true;
			m_pEffect->SetBool(m_hParam, bValue);
		}
	}

	// Reset cache (call on device reset)
	void ResetCache()
	{
		m_bInitialized = false;
		memset(&m_cachedValue, 0, sizeof(m_cachedValue));
		m_pCachedTexture = NULL;
	}

private:
	bool IsSameVector4(const D3DXVECTOR4& v) const
	{
		return m_cachedValue.v4[0] == v.x &&
		       m_cachedValue.v4[1] == v.y &&
		       m_cachedValue.v4[2] == v.z &&
		       m_cachedValue.v4[3] == v.w;
	}

	LPD3DXEFFECT m_pEffect;
	D3DXHANDLE m_hParam;
	bool m_bInitialized;

	// Cached values union for different types (using plain floats to avoid non-trivial constructors)
	union CachedValue
	{
		float fValue;
		int iValue;
		BOOL bValue;
		float v4[4];  // x, y, z, w as plain floats
	} m_cachedValue;

	LPDIRECT3DBASETEXTURE9 m_pCachedTexture;
};

//////////////////////////////////////////////////////////////////////////
// GrpTechnique - Technique wrapper
//////////////////////////////////////////////////////////////////////////
class GrpTechnique
{
public:
	GrpTechnique() : m_pEffect(NULL), m_hTechnique(NULL) {}
	GrpTechnique(LPD3DXEFFECT pEffect, D3DXHANDLE hTech) : m_pEffect(pEffect), m_hTechnique(hTech) {}

	bool IsValid() const { return m_pEffect != NULL && m_hTechnique != NULL; }

	bool Begin(UINT* pNumPasses, DWORD dwFlags = 0)
	{
		if (!IsValid())
			return false;
		if (FAILED(m_pEffect->SetTechnique(m_hTechnique)))
			return false;
		return SUCCEEDED(m_pEffect->Begin(pNumPasses, dwFlags));
	}

	bool BeginPass(UINT pass)
	{
		if (!IsValid())
			return false;
		return SUCCEEDED(m_pEffect->BeginPass(pass));
	}

	bool EndPass()
	{
		if (!IsValid())
			return false;
		return SUCCEEDED(m_pEffect->EndPass());
	}

	bool End()
	{
		if (!IsValid())
			return false;
		return SUCCEEDED(m_pEffect->End());
	}

private:
	LPD3DXEFFECT m_pEffect;
	D3DXHANDLE m_hTechnique;
};

//////////////////////////////////////////////////////////////////////////
// GrpShaderFXPool - Effect pool for shared parameters
//////////////////////////////////////////////////////////////////////////
class GrpShaderFXPool
{
public:
	GrpShaderFXPool() : m_pEffectPool(NULL)
	{
		D3DXCreateEffectPool(&m_pEffectPool);
	}

	~GrpShaderFXPool()
	{
		if (m_pEffectPool)
		{
			m_pEffectPool->Release();
			m_pEffectPool = NULL;
		}
	}

	LPD3DXEFFECTPOOL GetEffectPool() { return m_pEffectPool; }

private:
	LPD3DXEFFECTPOOL m_pEffectPool;
};

//////////////////////////////////////////////////////////////////////////
// GrpShaderFX - Main shader wrapper with optional shader caching
//////////////////////////////////////////////////////////////////////////
class GrpShaderFX
{
public:
	GrpShaderFX() : m_pEffect(NULL), m_pDevice(NULL) {}
	~GrpShaderFX() { Destroy(); }

	bool CreateFromFile(LPDIRECT3DDEVICE9 pDevice, const char* szFilename, GrpShaderFXPool* pPool = NULL);
	bool CreateFromMemory(LPDIRECT3DDEVICE9 pDevice, const void* pData, UINT dataSize, GrpShaderFXPool* pPool = NULL);

	// Shader caching - compiles shader and saves bytecode to cache file for faster loading
	bool CreateFromMemoryWithCache(LPDIRECT3DDEVICE9 pDevice, const void* pData, UINT dataSize,
		const char* szCacheFilename, GrpShaderFXPool* pPool = NULL);

	// Global shader cache enable/disable
	static void SetShaderCacheEnabled(bool bEnabled) { ms_bShaderCacheEnabled = bEnabled; }
	static bool IsShaderCacheEnabled() { return ms_bShaderCacheEnabled; }

	void Destroy();

	bool IsValid() const { return m_pEffect != NULL; }
	LPD3DXEFFECT GetEffect() const { return m_pEffect; }

	GrpShaderConstant GetConstant(const char* szName)
	{
		if (!IsValid() || !szName)
			return GrpShaderConstant();
		D3DXHANDLE hParam = m_pEffect->GetParameterByName(NULL, szName);
		if (!hParam)
			return GrpShaderConstant();
		return GrpShaderConstant(m_pEffect, hParam);
	}

	GrpTechnique GetTechnique(const char* szName)
	{
		if (!IsValid() || !szName)
			return GrpTechnique();
		D3DXHANDLE hTech = m_pEffect->GetTechniqueByName(szName);
		if (!hTech)
			return GrpTechnique();
		return GrpTechnique(m_pEffect, hTech);
	}

	bool CommitChanges()
	{
		if (!IsValid())
			return false;
		return SUCCEEDED(m_pEffect->CommitChanges());
	}

	void OnLostDevice()
	{
		if (m_pEffect)
			m_pEffect->OnLostDevice();
	}

	void OnResetDevice()
	{
		if (m_pEffect)
			m_pEffect->OnResetDevice();
	}

	bool BeginTechnique(const char* szTechnique, UINT* pNumPasses);
	bool BeginPass(UINT pass);
	bool EndPass();
	bool EndTechnique();

private:
	bool LoadFromCacheFile(const char* szCacheFilename, GrpShaderFXPool* pPool);
	bool SaveToCacheFile(const char* szCacheFilename, LPD3DXBUFFER pCompiledEffect);
	bool CompileAndCache(const void* pData, UINT dataSize, const char* szCacheFilename, GrpShaderFXPool* pPool);

	LPD3DXEFFECT m_pEffect;
	LPDIRECT3DDEVICE9 m_pDevice;
	std::string m_strFilename;

	static bool ms_bShaderCacheEnabled;
};

#endif // ENABLE_GPU_SKINNING
