#include "StdAfx.h"
#include "GrpShaderFX.h"
#include <sys/stat.h>
#include <direct.h>

#ifdef ENABLE_GPU_SKINNING

// Static member initialization
bool GrpShaderFX::ms_bShaderCacheEnabled = true;  // Enabled by default

bool GrpShaderFX::CreateFromFile(LPDIRECT3DDEVICE9 pDevice, const char* szFilename, GrpShaderFXPool* pPool)
{
	if (!pDevice || !szFilename)
		return false;

	Destroy();

	m_pDevice = pDevice;
	m_strFilename = szFilename;

	// Load file
	FILE* fp = fopen(szFilename, "rb");
	if (!fp)
	{
		TraceError("GrpShaderFX::CreateFromFile - File not found: '%s'", szFilename);
		return false;
	}

	fseek(fp, 0, SEEK_END);
	long fileSize = ftell(fp);
	fseek(fp, 0, SEEK_SET);

	if (fileSize <= 0)
	{
		fclose(fp);
		TraceError("GrpShaderFX::CreateFromFile - Empty file: '%s'", szFilename);
		return false;
	}

	char* pData = new char[fileSize];
	fread(pData, 1, fileSize, fp);
	fclose(fp);

	LPD3DXBUFFER pErrors = NULL;
	DWORD dwFlags = 0; // No optimization to preserve all parameters

	LPD3DXEFFECTPOOL pEffectPool = pPool ? pPool->GetEffectPool() : NULL;

	HRESULT hr = D3DXCreateEffect(
		pDevice,
		pData,
		fileSize,
		NULL,
		NULL,
		dwFlags,
		pEffectPool,
		&m_pEffect,
		&pErrors
	);

	delete[] pData;

	if (FAILED(hr))
	{
		if (pErrors)
		{
			TraceError("GrpShaderFX::CreateFromFile - Failed to compile '%s': %s",
				szFilename, (const char*)pErrors->GetBufferPointer());
			pErrors->Release();
		}
		else
		{
			TraceError("GrpShaderFX::CreateFromFile - Failed to load '%s' (hr=0x%08X)", szFilename, hr);
		}
		return false;
	}

	if (pErrors)
	{
		TraceError("GrpShaderFX::CreateFromFile - Warnings for '%s': %s",
			szFilename, (const char*)pErrors->GetBufferPointer());
		pErrors->Release();
	}

	// Verify effect is valid
	if (!m_pEffect)
	{
		TraceError("GrpShaderFX::CreateFromFile - Effect is NULL after successful creation!");
		return false;
	}

	// Debug: Test parameter access immediately
	D3DXHANDLE hTestParam = m_pEffect->GetParameterByName(NULL, "g_matViewProj");
	TraceError("GrpShaderFX: Immediate parameter test 'g_matViewProj': %p (effect=%p)", hTestParam, m_pEffect);

	// Get effect description
	D3DXEFFECT_DESC effectDesc;
	if (SUCCEEDED(m_pEffect->GetDesc(&effectDesc)))
	{
		TraceError("GrpShaderFX: Effect '%s' - %d params, %d techniques", szFilename, effectDesc.Parameters, effectDesc.Techniques);
	}

	Tracef("GrpShaderFX: Loaded shader '%s'\n", szFilename);
	return true;
}

bool GrpShaderFX::CreateFromMemory(LPDIRECT3DDEVICE9 pDevice, const void* pData, UINT dataSize, GrpShaderFXPool* pPool)
{
	if (!pDevice || !pData || dataSize == 0)
		return false;

	Destroy();

	m_pDevice = pDevice;

	LPD3DXBUFFER pErrors = NULL;
	DWORD dwFlags = 0; // No optimization to preserve all parameters

	LPD3DXEFFECTPOOL pEffectPool = pPool ? pPool->GetEffectPool() : NULL;

	HRESULT hr = D3DXCreateEffect(
		pDevice,
		pData,
		dataSize,
		NULL,
		NULL,
		dwFlags,
		pEffectPool,
		&m_pEffect,
		&pErrors
	);

	if (FAILED(hr))
	{
		if (pErrors)
		{
			TraceError("GrpShaderFX::CreateFromMemory - Compile error: %s",
				(const char*)pErrors->GetBufferPointer());
			pErrors->Release();
		}
		else
		{
			TraceError("GrpShaderFX::CreateFromMemory - Failed hr=0x%08X", hr);
		}
		return false;
	}

	if (pErrors)
		pErrors->Release();

	return true;
}

void GrpShaderFX::Destroy()
{
	if (m_pEffect)
	{
		m_pEffect->Release();
		m_pEffect = NULL;
	}
	m_pDevice = NULL;
	m_strFilename.clear();
}

bool GrpShaderFX::BeginTechnique(const char* szTechnique, UINT* pNumPasses)
{
	if (!IsValid())
		return false;

	D3DXHANDLE hTech = m_pEffect->GetTechniqueByName(szTechnique);
	if (!hTech)
		return false;

	if (FAILED(m_pEffect->SetTechnique(hTech)))
		return false;

	return SUCCEEDED(m_pEffect->Begin(pNumPasses, 0));
}

bool GrpShaderFX::BeginPass(UINT pass)
{
	if (!IsValid())
		return false;
	return SUCCEEDED(m_pEffect->BeginPass(pass));
}

bool GrpShaderFX::EndPass()
{
	if (!IsValid())
		return false;
	return SUCCEEDED(m_pEffect->EndPass());
}

bool GrpShaderFX::EndTechnique()
{
	if (!IsValid())
		return false;
	return SUCCEEDED(m_pEffect->End());
}

//////////////////////////////////////////////////////////////////////////
// Shader Caching Implementation
//////////////////////////////////////////////////////////////////////////

bool GrpShaderFX::CreateFromMemoryWithCache(LPDIRECT3DDEVICE9 pDevice, const void* pData, UINT dataSize,
	const char* szCacheFilename, GrpShaderFXPool* pPool)
{
	if (!pDevice || !pData || dataSize == 0)
		return false;

	Destroy();
	m_pDevice = pDevice;

	// If caching is disabled, just compile directly
	if (!ms_bShaderCacheEnabled || !szCacheFilename || szCacheFilename[0] == '\0')
	{
		return CreateFromMemory(pDevice, pData, dataSize, pPool);
	}

	// Try to load from cache first
	if (LoadFromCacheFile(szCacheFilename, pPool))
	{
		Tracef("GrpShaderFX: Loaded shader from cache '%s'\n", szCacheFilename);
		return true;
	}

	// Cache miss or invalid - compile and save to cache
	Tracef("GrpShaderFX: Cache miss for '%s', compiling...\n", szCacheFilename);
	if (!CompileAndCache(pData, dataSize, szCacheFilename, pPool))
	{
		// Fallback to regular compile without caching
		TraceError("GrpShaderFX: Cache compile failed, using direct compile");
		return CreateFromMemory(pDevice, pData, dataSize, pPool);
	}

	return true;
}

bool GrpShaderFX::LoadFromCacheFile(const char* szCacheFilename, GrpShaderFXPool* pPool)
{
	if (!szCacheFilename || !m_pDevice)
		return false;

	// Check if cache file exists
	struct stat fileStat;
	if (stat(szCacheFilename, &fileStat) != 0)
		return false;  // File doesn't exist

	// Open and read the cache file
	FILE* fp = fopen(szCacheFilename, "rb");
	if (!fp)
		return false;

	fseek(fp, 0, SEEK_END);
	long cacheSize = ftell(fp);
	fseek(fp, 0, SEEK_SET);

	if (cacheSize <= 0)
	{
		fclose(fp);
		return false;
	}

	// Allocate buffer and read cached bytecode
	char* pCacheData = new char[cacheSize];
	size_t bytesRead = fread(pCacheData, 1, cacheSize, fp);
	fclose(fp);

	if (bytesRead != (size_t)cacheSize)
	{
		delete[] pCacheData;
		return false;
	}

	// Create effect from cached bytecode
	LPD3DXBUFFER pErrors = NULL;
	LPD3DXEFFECTPOOL pEffectPool = pPool ? pPool->GetEffectPool() : NULL;

	HRESULT hr = D3DXCreateEffect(
		m_pDevice,
		pCacheData,
		cacheSize,
		NULL,
		NULL,
		0,
		pEffectPool,
		&m_pEffect,
		&pErrors
	);

	delete[] pCacheData;

	if (FAILED(hr))
	{
		if (pErrors)
		{
			TraceError("GrpShaderFX: Cache load failed: %s", (const char*)pErrors->GetBufferPointer());
			pErrors->Release();
		}
		return false;
	}

	if (pErrors)
		pErrors->Release();

	return true;
}

bool GrpShaderFX::SaveToCacheFile(const char* szCacheFilename, LPD3DXBUFFER pCompiledEffect)
{
	if (!szCacheFilename || !pCompiledEffect)
		return false;

	// Ensure shadercache directory exists
	_mkdir("shadercache");

	// Write compiled bytecode to cache file
	FILE* fp = fopen(szCacheFilename, "wb");
	if (!fp)
	{
		TraceError("GrpShaderFX: Failed to create cache file '%s'", szCacheFilename);
		return false;
	}

	size_t bytesWritten = fwrite(
		pCompiledEffect->GetBufferPointer(),
		1,
		pCompiledEffect->GetBufferSize(),
		fp
	);

	fclose(fp);

	if (bytesWritten != pCompiledEffect->GetBufferSize())
	{
		TraceError("GrpShaderFX: Failed to write cache file '%s'", szCacheFilename);
		return false;
	}

	Tracef("GrpShaderFX: Saved shader cache to '%s' (%u bytes)\n",
		szCacheFilename, pCompiledEffect->GetBufferSize());

	return true;
}

bool GrpShaderFX::CompileAndCache(const void* pData, UINT dataSize, const char* szCacheFilename, GrpShaderFXPool* pPool)
{
	if (!m_pDevice || !pData || dataSize == 0)
		return false;

	LPD3DXBUFFER pCompiledEffect = NULL;
	LPD3DXBUFFER pErrors = NULL;

	// Compile shader using D3DXCreateEffectCompiler for pre-compilation
	LPD3DXEFFECTCOMPILER pCompiler = NULL;
	DWORD dwFlags = D3DXSHADER_OPTIMIZATION_LEVEL3;  // Full optimization

	HRESULT hr = D3DXCreateEffectCompiler(
		(const char*)pData,
		dataSize,
		NULL,  // No macros
		NULL,  // No includes
		dwFlags,
		&pCompiler,
		&pErrors
	);

	if (FAILED(hr))
	{
		if (pErrors)
		{
			TraceError("GrpShaderFX: Compiler creation failed: %s", (const char*)pErrors->GetBufferPointer());
			pErrors->Release();
		}
		return false;
	}

	if (pErrors)
	{
		pErrors->Release();
		pErrors = NULL;
	}

	// Compile the effect
	hr = pCompiler->CompileEffect(dwFlags, &pCompiledEffect, &pErrors);
	pCompiler->Release();

	if (FAILED(hr))
	{
		if (pErrors)
		{
			TraceError("GrpShaderFX: Effect compilation failed: %s", (const char*)pErrors->GetBufferPointer());
			pErrors->Release();
		}
		return false;
	}

	if (pErrors)
		pErrors->Release();

	// Save compiled effect to cache file
	SaveToCacheFile(szCacheFilename, pCompiledEffect);

	// Create the effect from the compiled bytecode
	LPD3DXEFFECTPOOL pEffectPool = pPool ? pPool->GetEffectPool() : NULL;

	hr = D3DXCreateEffect(
		m_pDevice,
		pCompiledEffect->GetBufferPointer(),
		pCompiledEffect->GetBufferSize(),
		NULL,
		NULL,
		0,
		pEffectPool,
		&m_pEffect,
		&pErrors
	);

	pCompiledEffect->Release();

	if (FAILED(hr))
	{
		if (pErrors)
		{
			TraceError("GrpShaderFX: Effect creation from compiled failed: %s", (const char*)pErrors->GetBufferPointer());
			pErrors->Release();
		}
		return false;
	}

	if (pErrors)
		pErrors->Release();

	return true;
}

#endif // ENABLE_GPU_SKINNING
