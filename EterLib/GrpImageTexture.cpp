#include "StdAfx.h"
#include "../eterBase/MappedFile.h"
#include "../eterPack/EterPackManager.h"
#include "GrpImageTexture.h"
#include "../UserInterface/Locale_inc.h"

#ifdef ENABLE_LOADING_SCREEN_PROFILING
#include <stdio.h>
#include <ctype.h>

namespace
{
	LARGE_INTEGER s_liLoadingScreenFrequency = { 0 };
	bool s_bLoadingScreenPresentPending = false;
	unsigned __int64 s_ullLoadingScreenReadyCounter = 0;
	char s_szLoadingScreenReadyPath[260] = { 0 };
	unsigned __int64 s_ullLoadingScreenLoadStart = 0;
	char s_szLoadingScreenLoadPath[260] = { 0 };
}

bool CLoadingScreenProfiler::IsLoadingScreenPath(const char* c_szFileName)
{
	if (!c_szFileName || !*c_szFileName)
		return false;
	char szLowerPath[260];
	size_t stLength = strlen(c_szFileName);
	if (stLength >= sizeof(szLowerPath))
		return false;
	for (size_t i = 0; i <= stLength; ++i)
	{
		char c = c_szFileName[i];
		szLowerPath[i] = c == '/' ? '\\' : (char)tolower((unsigned char)c);
	}
	return strstr(szLowerPath, "loading_picture") != NULL;
}

unsigned __int64 CLoadingScreenProfiler::GetCounter()
{
	LARGE_INTEGER liCounter;
	if (!s_liLoadingScreenFrequency.QuadPart)
		QueryPerformanceFrequency(&s_liLoadingScreenFrequency);
	if (!s_liLoadingScreenFrequency.QuadPart || !QueryPerformanceCounter(&liCounter))
		return 0;
	return static_cast<unsigned __int64>(liCounter.QuadPart);
}

unsigned __int64 CLoadingScreenProfiler::GetElapsedMicroseconds(unsigned __int64 ullStart, unsigned __int64 ullEnd)
{
	if (!ullStart || ullEnd < ullStart)
		return 0;
	if (!s_liLoadingScreenFrequency.QuadPart)
		QueryPerformanceFrequency(&s_liLoadingScreenFrequency);
	if (!s_liLoadingScreenFrequency.QuadPart)
		return 0;
	return (ullEnd - ullStart) * 1000000ULL / static_cast<unsigned __int64>(s_liLoadingScreenFrequency.QuadPart);
}

void CLoadingScreenProfiler::Record(const char* c_szEvent, const char* c_szFileName, unsigned int uInputBytes, unsigned int uWidth, unsigned int uHeight, unsigned int uFormat, unsigned int uMipCount, int iCacheHit, int iFallback, long lResult, unsigned __int64 ullElapsedMicroseconds, unsigned __int64 ullExtraMicroseconds)
{
	if (!IsLoadingScreenPath(c_szFileName))
		return;
	FILE* pkFile = NULL;
	if (fopen_s(&pkFile, "loading_screen_profile.txt", "a+") || !pkFile)
		return;
	fseek(pkFile, 0, SEEK_END);
	if (ftell(pkFile) == 0)
		fprintf(pkFile, "timestamp;event;path;input_bytes;width;height;d3d_format;mip_levels;cache_hit;fallback;result_hr;elapsed_us;extra_us\n");
	SYSTEMTIME stTime;
	GetLocalTime(&stTime);
	fprintf(pkFile, "%04u-%02u-%02u %02u:%02u:%02u.%03u;%s;%s;%u;%u;%u;%u;%u;%d;%d;0x%08lX;%I64u;%I64u\n",
		stTime.wYear, stTime.wMonth, stTime.wDay, stTime.wHour, stTime.wMinute, stTime.wSecond, stTime.wMilliseconds,
		c_szEvent ? c_szEvent : "unknown", c_szFileName, uInputBytes, uWidth, uHeight, uFormat, uMipCount, iCacheHit, iFallback, static_cast<unsigned long>(lResult), ullElapsedMicroseconds, ullExtraMicroseconds);
	fclose(pkFile);
}

void CLoadingScreenProfiler::LoadBegin(const char* c_szFileName)
{
	if (!IsLoadingScreenPath(c_szFileName))
		return;
	s_ullLoadingScreenLoadStart = GetCounter();
	strncpy_s(s_szLoadingScreenLoadPath, sizeof(s_szLoadingScreenLoadPath), c_szFileName, _TRUNCATE);
}

void CLoadingScreenProfiler::LoadEnd(const char* c_szFileName, bool bSucceeded)
{
	if (!s_ullLoadingScreenLoadStart || !IsLoadingScreenPath(c_szFileName))
		return;
	Record("python_loadimage_total", s_szLoadingScreenLoadPath, 0, 0, 0, 0, 0, -1, 0, bSucceeded ? 0 : -1, GetElapsedMicroseconds(s_ullLoadingScreenLoadStart, GetCounter()));
	s_ullLoadingScreenLoadStart = 0;
	s_szLoadingScreenLoadPath[0] = '\0';
}

void CLoadingScreenProfiler::ImageReady(const char* c_szFileName)
{
	if (!IsLoadingScreenPath(c_szFileName))
		return;
	s_ullLoadingScreenReadyCounter = GetCounter();
	strncpy_s(s_szLoadingScreenReadyPath, sizeof(s_szLoadingScreenReadyPath), c_szFileName, _TRUNCATE);
	s_bLoadingScreenPresentPending = s_ullLoadingScreenReadyCounter != 0;
}

void CLoadingScreenProfiler::OnPresent()
{
	if (!s_bLoadingScreenPresentPending)
		return;
	const unsigned __int64 ullNow = GetCounter();
	Record("ready_to_present_return", s_szLoadingScreenReadyPath, 0, 0, 0, 0, 0, -1, 0, 0, GetElapsedMicroseconds(s_ullLoadingScreenReadyCounter, ullNow));
	s_bLoadingScreenPresentPending = false;
	s_ullLoadingScreenReadyCounter = 0;
	s_szLoadingScreenReadyPath[0] = '\0';
}
#endif

bool CGraphicImageTexture::Lock(int* pRetPitch, void** ppRetPixels, int level)
{
	D3DLOCKED_RECT lockedRect;
#ifdef DIRECTX9EX
	HRESULT hr = m_lpd3dTexture->LockRect(level, &lockedRect, NULL, 0);
	if (FAILED(hr))
	{
		D3DSURFACE_DESC desc;
		if (SUCCEEDED(m_lpd3dTexture->GetLevelDesc(level, &desc)))
			TraceError("CGraphicImageTexture::LockRect: hr=0x%08X pool=%u format=%u", hr, desc.Pool, desc.Format);
		else
			TraceError("CGraphicImageTexture::LockRect: hr=0x%08X", hr);
		return false;
	}
#else
	if (FAILED(m_lpd3dTexture->LockRect(level, &lockedRect, NULL, 0)))
		return false;
#endif

	*pRetPitch = lockedRect.Pitch;
	*ppRetPixels = (void*)lockedRect.pBits;
	return true;
}

void CGraphicImageTexture::Unlock(int level)
{
	assert(m_lpd3dTexture != NULL);
	m_lpd3dTexture->UnlockRect(level);
}

void CGraphicImageTexture::Initialize()
{
	CGraphicTexture::Initialize();

	m_stFileName = "";

	m_d3dFmt=D3DFMT_UNKNOWN;
	m_dwFilter=0;
}

void CGraphicImageTexture::Destroy()
{
	CGraphicTexture::Destroy();

	Initialize();
}

bool CGraphicImageTexture::CreateDeviceObjects()
{
	assert(ms_lpd3dDevice != NULL);
	assert(m_lpd3dTexture == NULL);

	if (m_stFileName.empty())
	{
	#ifdef DIRECTX9
	#ifdef DIRECTX9EX
		if (FAILED(ms_lpd3dDevice->CreateTexture(m_width, m_height, 1, D3DUSAGE_DYNAMIC, m_d3dFmt, D3DPOOL_DEFAULT, &m_lpd3dTexture, nullptr)))
	#else
		if (FAILED(ms_lpd3dDevice->CreateTexture(m_width, m_height, 1, 0, m_d3dFmt, D3DPOOL_MANAGED, &m_lpd3dTexture, nullptr)))
	#endif //DIRECTX9EX
	#else
		if (FAILED(ms_lpd3dDevice->CreateTexture(m_width, m_height, 1, 0, m_d3dFmt, D3DPOOL_MANAGED, &m_lpd3dTexture)))
	#endif //DIRECTX9EX
			return false;
	}
	else
	{
		CMappedFile	mappedFile;
		LPCVOID		c_pvMap;

		if (!CEterPackManager::Instance().Get(mappedFile, m_stFileName.c_str(), &c_pvMap))
			return false;

		//@fixme002
		if (!CreateFromMemoryFile(mappedFile.Size(), c_pvMap, m_d3dFmt, m_dwFilter))
		{
			TraceError("CGraphicImageTexture::CreateDeviceObjects: CreateFromMemoryFile: texture not found(%s)", m_stFileName.c_str());
			return false;
		}
		return true;
		// return CreateFromMemoryFile(mappedFile.Size(), c_pvMap, m_d3dFmt, m_dwFilter);
	}

	m_bEmpty = false;
	return true;
}

bool CGraphicImageTexture::Create(UINT width, UINT height, D3DFORMAT d3dFmt, DWORD dwFilter)
{
	assert(ms_lpd3dDevice != NULL);
	Destroy();

	m_width = width;
	m_height = height;
	m_d3dFmt = d3dFmt;
	m_dwFilter = dwFilter;

	return CreateDeviceObjects();
}

void CGraphicImageTexture::CreateFromTexturePointer(const CGraphicTexture * c_pSrcTexture)
{
	if (m_lpd3dTexture)
		m_lpd3dTexture->Release();

	m_width = c_pSrcTexture->GetWidth();
	m_height = c_pSrcTexture->GetHeight();
	m_lpd3dTexture = c_pSrcTexture->GetD3DTexture();

	if (m_lpd3dTexture)
		m_lpd3dTexture->AddRef();

	m_bEmpty = false;
}

bool CGraphicImageTexture::CreateDDSTexture(CDXTCImage & image, const BYTE * /*c_pbBuf*/)
{
	int mipmapCount = image.m_dwMipMapCount == 0 ? 1 : image.m_dwMipMapCount;
#ifdef ENABLE_LOADING_SCREEN_PROFILING
	const bool bProfileDds = CLoadingScreenProfiler::IsLoadingScreenPath(m_stFileName.c_str());
	unsigned __int64 ullDdsAllocStart = bProfileDds ? CLoadingScreenProfiler::GetCounter() : 0;
#endif

	D3DFORMAT format;
#ifdef DIRECTX9
#ifdef DIRECTX9EX
	LPDIRECT3DTEXTURE9 lpd3dTexture = NULL;
	LPDIRECT3DTEXTURE9 lpd3dStaging = NULL;
	D3DPOOL pool = D3DPOOL_DEFAULT;
#else
	LPDIRECT3DTEXTURE9 lpd3dTexture;
	D3DPOOL pool = ms_bSupportDXT ? D3DPOOL_MANAGED : D3DPOOL_SCRATCH;;
#endif
#else
	LPDIRECT3DTEXTURE8 lpd3dTexture;
	D3DPOOL pool = ms_bSupportDXT ? D3DPOOL_MANAGED : D3DPOOL_SCRATCH;;
#endif

	if(image.m_CompFormat == PF_DXT5)
		format = D3DFMT_DXT5;
	else if(image.m_CompFormat == PF_DXT3)
		format = D3DFMT_DXT3;
	else
		format = D3DFMT_DXT1;

	UINT uTexBias=0;
	//22.06.2026 edit dx9ex - high quality path keeps original DDS dimensions and full mip chain instead of skipping top mip levels on low-memory heuristics

	UINT uMinMipMapIndex=0;
	if (uTexBias>0)
	{
		if (mipmapCount>uTexBias)
		{
			uMinMipMapIndex=uTexBias;
			image.m_nWidth>>=uTexBias;
			image.m_nHeight>>=uTexBias;
			mipmapCount-=uTexBias;
		}
	}
#ifdef DIRECTX9EX
	HRESULT hrStagingCreate = D3DXCreateTexture(ms_lpd3dDevice, image.m_nWidth, image.m_nHeight,
										mipmapCount, 0, format, D3DPOOL_SYSTEMMEM, &lpd3dStaging);
	if (FAILED(hrStagingCreate))
	{
		TraceError("CreateDDSTexture: Cannot create staging texture hr=0x%08X", hrStagingCreate);
#ifdef ENABLE_LOADING_SCREEN_PROFILING
		if (bProfileDds)
			CLoadingScreenProfiler::Record("dds_staging_create_failed", m_stFileName.c_str(), 0, image.m_nWidth, image.m_nHeight, format, mipmapCount, -1, 0, hrStagingCreate, CLoadingScreenProfiler::GetElapsedMicroseconds(ullDdsAllocStart, CLoadingScreenProfiler::GetCounter()));
#endif
		return false;
	}

	HRESULT hrTextureCreate = D3DXCreateTexture(ms_lpd3dDevice, image.m_nWidth, image.m_nHeight,
									mipmapCount, 0, format, pool, &lpd3dTexture);
	if (FAILED(hrTextureCreate))
	{
		TraceError("CreateDDSTexture: Cannot create texture hr=0x%08X", hrTextureCreate);
#ifdef ENABLE_LOADING_SCREEN_PROFILING
		if (bProfileDds)
			CLoadingScreenProfiler::Record("dds_texture_create_failed", m_stFileName.c_str(), 0, image.m_nWidth, image.m_nHeight, format, mipmapCount, -1, 0, hrTextureCreate, CLoadingScreenProfiler::GetElapsedMicroseconds(ullDdsAllocStart, CLoadingScreenProfiler::GetCounter()));
#endif
		lpd3dStaging->Release();
		return false;
	}

#ifdef ENABLE_LOADING_SCREEN_PROFILING
	if (bProfileDds)
		CLoadingScreenProfiler::Record("dds_texture_alloc", m_stFileName.c_str(), 0, image.m_nWidth, image.m_nHeight, format, mipmapCount, -1, 0, 0, CLoadingScreenProfiler::GetElapsedMicroseconds(ullDdsAllocStart, CLoadingScreenProfiler::GetCounter()));
	const unsigned __int64 ullDdsCopyStart = bProfileDds ? CLoadingScreenProfiler::GetCounter() : 0;
#endif
	for (DWORD i = 0; i < mipmapCount; ++i)
	{
		D3DLOCKED_RECT lockedRect;
		HRESULT hr = lpd3dStaging->LockRect(i, &lockedRect, NULL, 0);
		if (FAILED(hr))
		{
			D3DSURFACE_DESC desc;
			if (SUCCEEDED(lpd3dStaging->GetLevelDesc(i, &desc)))
				TraceError("CreateDDSTexture: LockRect failed hr=0x%08X pool=%u format=%u level=%u", hr, desc.Pool, desc.Format, i);
			else
				TraceError("CreateDDSTexture: LockRect failed hr=0x%08X level=%u", hr, i);
		}
		else
		{
			image.Copy(i+uMinMipMapIndex, (BYTE*)lockedRect.pBits, lockedRect.Pitch);
			lpd3dStaging->UnlockRect(i);
		}
	}
#else
	if (FAILED(D3DXCreateTexture(	ms_lpd3dDevice, image.m_nWidth, image.m_nHeight,
									mipmapCount, 0, format, pool, &lpd3dTexture)))
	{
		TraceError("CreateDDSTexture: Cannot creatre texture");
		return false;
	}

	for (DWORD i = 0; i < mipmapCount; ++i)
	{
		D3DLOCKED_RECT lockedRect;

		if (FAILED(lpd3dTexture->LockRect(i, &lockedRect, NULL, 0)))
		{
			TraceError("CreateDDSTexture: Cannot lock texture");
		}
		else
		{
			image.Copy(i+uMinMipMapIndex, (BYTE*)lockedRect.pBits, lockedRect.Pitch);
			lpd3dTexture->UnlockRect(i);
		}
	}
#endif

#ifdef ENABLE_LOADING_SCREEN_PROFILING
	if (bProfileDds)
		CLoadingScreenProfiler::Record("dds_copy_to_staging", m_stFileName.c_str(), 0, image.m_nWidth, image.m_nHeight, format, mipmapCount, -1, 0, 0, CLoadingScreenProfiler::GetElapsedMicroseconds(ullDdsCopyStart, CLoadingScreenProfiler::GetCounter()));
	const unsigned __int64 ullDdsUpdateStart = bProfileDds ? CLoadingScreenProfiler::GetCounter() : 0;
#endif
#ifdef DIRECTX9EX
	HRESULT hrUpdate = ms_lpd3dDevice->UpdateTexture(lpd3dStaging, lpd3dTexture);
#ifdef ENABLE_LOADING_SCREEN_PROFILING
	if (bProfileDds)
		CLoadingScreenProfiler::Record("dds_update_texture", m_stFileName.c_str(), 0, image.m_nWidth, image.m_nHeight, format, mipmapCount, -1, 0, hrUpdate, CLoadingScreenProfiler::GetElapsedMicroseconds(ullDdsUpdateStart, CLoadingScreenProfiler::GetCounter()));
#endif
	if (FAILED(hrUpdate))
	{
		TraceError("CreateDDSTexture: UpdateTexture failed hr=0x%08X", hrUpdate);
		lpd3dStaging->Release();
		lpd3dTexture->Release();
		return false;
	}

	lpd3dStaging->Release();
#endif

	if(ms_bSupportDXT)
	{
		m_lpd3dTexture = lpd3dTexture;
	}
	else
	{
		format = D3DFMT_A8R8G8B8;
		//22.06.2026 edit dx9ex - when hardware cannot use DXT directly, decompress to 32-bit RGBA instead of legacy 16-bit fallback

		UINT imgWidth=image.m_nWidth;
		UINT imgHeight=image.m_nHeight;

		extern bool GRAPHICS_CAPS_HALF_SIZE_IMAGE;

		if (GRAPHICS_CAPS_HALF_SIZE_IMAGE && uTexBias>0 && mipmapCount==0)
		{
			imgWidth>>=uTexBias;
			imgHeight>>=uTexBias;
		}


#ifdef DIRECTX9EX
		if (FAILED(D3DXCreateTexture(	ms_lpd3dDevice, imgWidth, imgHeight, 
										mipmapCount, 0, format, D3DPOOL_DEFAULT, &m_lpd3dTexture)))
#else
		if (FAILED(D3DXCreateTexture(ms_lpd3dDevice, imgWidth, imgHeight,
										mipmapCount, 0, format, D3DPOOL_MANAGED, &m_lpd3dTexture)))
#endif
		{
				//21.06.2026r fix dx9ex - przy nieudanym fallbacku DDS tymczasowa tekstura zrodlowa nie byla zwalniana, co powodowalo wyciek VRAM/system memory
				lpd3dTexture->Release();
				TraceError("CreateDDSTexture: Cannot creatre texture");
				return false;
		}
	#ifdef DIRECTX9
		IDirect3DTexture9* pkTexSrc=lpd3dTexture;
		IDirect3DTexture9* pkTexDst=m_lpd3dTexture;
	#else
		IDirect3DTexture8* pkTexSrc=lpd3dTexture;
		IDirect3DTexture8* pkTexDst=m_lpd3dTexture;
	#endif
		for(int i=0; i<mipmapCount; ++i)
		{
		#ifdef DIRECTX9
			IDirect3DSurface9* ppsSrc = nullptr;
			IDirect3DSurface9* ppsDst = nullptr;
		#else
			IDirect3DSurface8* ppsSrc = nullptr;
			IDirect3DSurface8* ppsDst = nullptr;
		#endif

			if (SUCCEEDED(pkTexSrc->GetSurfaceLevel(i, &ppsSrc)))
			{
				if (SUCCEEDED(pkTexDst->GetSurfaceLevel(i, &ppsDst)))
				{
					D3DXLoadSurfaceFromSurface(ppsDst, NULL, NULL, ppsSrc, NULL, NULL, D3DX_FILTER_NONE, 0);
					ppsDst->Release();
				}
				ppsSrc->Release();
			}
		}

		lpd3dTexture->Release();
	}

	m_width = image.m_nWidth;
	m_height = image.m_nHeight;
	m_bEmpty = false;

	return true;
}




bool CGraphicImageTexture::CreateFromMemoryFile(UINT bufSize, const void * c_pvBuf, D3DFORMAT d3dFmt, DWORD dwFilter)
{
	assert(ms_lpd3dDevice != NULL);
	assert(m_lpd3dTexture == NULL);

	static CDXTCImage image;
#ifdef ENABLE_LOADING_SCREEN_PROFILING
	const unsigned __int64 ullTextureCreateStart = CLoadingScreenProfiler::IsLoadingScreenPath(m_stFileName.c_str()) ? CLoadingScreenProfiler::GetCounter() : 0;
	const bool bProfileTexture = ullTextureCreateStart != 0;
	unsigned __int64 ullDdsParseTime = 0;
#endif
	DWORD dwResolvedFilter = dwFilter;
	if (dwResolvedFilter == D3DX_DEFAULT || dwResolvedFilter == D3DX_FILTER_LINEAR)
	{
		dwResolvedFilter = D3DX_FILTER_TRIANGLE | D3DX_FILTER_DITHER;
		//22.06.2026 edit dx9ex - load-time filtering switched from legacy linear/default to higher quality triangle+dither resampling
	}

	//21.06.2026r fix dx9ex - parser DDS czytal naglowek bez znajomosci rozmiaru bufora, co oslabialo walidacje uszkodzonych danych z pamieci
#ifdef ENABLE_LOADING_SCREEN_PROFILING
	const unsigned __int64 ullHeaderStart = bProfileTexture ? CLoadingScreenProfiler::GetCounter() : 0;
#endif
	const bool bIsSupportedDds = image.LoadHeaderFromMemory((const BYTE *) c_pvBuf, static_cast<int>(bufSize));
#ifdef ENABLE_LOADING_SCREEN_PROFILING
	const bool bGenericDdsFallback = bProfileTexture && bufSize >= 4 && memcmp(c_pvBuf, "DDS ", 4) == 0 && !bIsSupportedDds;
#endif
#ifdef ENABLE_LOADING_SCREEN_PROFILING
	if (bProfileTexture)
		ullDdsParseTime = CLoadingScreenProfiler::GetElapsedMicroseconds(ullHeaderStart, CLoadingScreenProfiler::GetCounter());
#endif
	if (bIsSupportedDds)
	{
		const bool bDdsResult = CreateDDSTexture(image, (const BYTE *) c_pvBuf);
#ifdef ENABLE_LOADING_SCREEN_PROFILING
		if (bProfileTexture)
		{
			D3DSURFACE_DESC desc = {};
			if (m_lpd3dTexture)
				m_lpd3dTexture->GetLevelDesc(0, &desc);
			CLoadingScreenProfiler::Record("dds_total", m_stFileName.c_str(), bufSize, m_width, m_height, desc.Format, m_lpd3dTexture ? m_lpd3dTexture->GetLevelCount() : 0, -1, ms_bSupportDXT ? 0 : 1, bDdsResult ? 0 : -1, CLoadingScreenProfiler::GetElapsedMicroseconds(ullTextureCreateStart, CLoadingScreenProfiler::GetCounter()), ullDdsParseTime);
		}
#endif
		return bDdsResult;
	}
	else
	{
		D3DXIMAGE_INFO imageInfo;
		HRESULT hrTextureLoad = S_OK;
	#ifdef DIRECTX9EX
		if (FAILED(hrTextureLoad = D3DXCreateTextureFromFileInMemoryEx(
					ms_lpd3dDevice,
					c_pvBuf,
					bufSize,
					D3DX_DEFAULT_NONPOW2,
					D3DX_DEFAULT_NONPOW2,
					D3DX_DEFAULT,
					0,
					d3dFmt,
					D3DPOOL_DEFAULT,
					dwResolvedFilter,
					dwResolvedFilter,
					0xffff00ff,
					& imageInfo,
					NULL,
					& m_lpd3dTexture)))
	#else
		if (FAILED(hrTextureLoad = D3DXCreateTextureFromFileInMemoryEx(
					ms_lpd3dDevice,
					c_pvBuf,
					bufSize,
					D3DX_DEFAULT,
					D3DX_DEFAULT,
					D3DX_DEFAULT,
					0,
					d3dFmt,
					D3DPOOL_MANAGED,
					dwResolvedFilter,
					dwResolvedFilter,
					0xffff00ff,
					& imageInfo,
					NULL,
					& m_lpd3dTexture)))
	#endif
		{
			TraceError("CreateFromMemoryFile: Cannot create texture");
#ifdef ENABLE_LOADING_SCREEN_PROFILING
			if (bProfileTexture)
				CLoadingScreenProfiler::Record("d3dx_create", m_stFileName.c_str(), bufSize, 0, 0, 0, 0, -1, bGenericDdsFallback ? 1 : 0, hrTextureLoad, CLoadingScreenProfiler::GetElapsedMicroseconds(ullTextureCreateStart, CLoadingScreenProfiler::GetCounter()), ullDdsParseTime);
#endif
			return false;
		}

		m_width = imageInfo.Width;
		m_height = imageInfo.Height;
#ifdef ENABLE_LOADING_SCREEN_PROFILING
		if (bProfileTexture)
		{
			D3DSURFACE_DESC desc = {};
			if (m_lpd3dTexture)
				m_lpd3dTexture->GetLevelDesc(0, &desc);
			CLoadingScreenProfiler::Record("d3dx_decode_allocate_upload", m_stFileName.c_str(), bufSize, imageInfo.Width, imageInfo.Height, desc.Format, m_lpd3dTexture ? m_lpd3dTexture->GetLevelCount() : 0, -1, bGenericDdsFallback ? 1 : 0, hrTextureLoad, CLoadingScreenProfiler::GetElapsedMicroseconds(ullTextureCreateStart, CLoadingScreenProfiler::GetCounter()), ullDdsParseTime);
		}
#endif
		//22.06.2026 edit dx9ex - non-DDS textures keep original size, mip chain and runtime-selected format instead of forced low-memory half-size / 16-bit downgrade
	}

	m_bEmpty = false;
	return true;
}

#ifdef DIRECTX9
bool CGraphicImageTexture::CreateFromMemoryFile(UINT bufSize, const void* c_pvBuf, D3DFORMAT d3dFmt, const char* /*fileName*/, DWORD dwFilter)
{
	return CreateFromMemoryFile(bufSize, c_pvBuf, d3dFmt, dwFilter);
}
#endif


void CGraphicImageTexture::SetFileName(const char * c_szFileName)
{
	m_stFileName=c_szFileName;
}

bool CGraphicImageTexture::CreateFromDiskFile(const char * c_szFileName, D3DFORMAT d3dFmt, DWORD dwFilter)
{
	Destroy();

	SetFileName(c_szFileName);

	m_d3dFmt = d3dFmt;
	m_dwFilter = dwFilter;
	return CreateDeviceObjects();
}

CGraphicImageTexture::CGraphicImageTexture()
{
	Initialize();
}

CGraphicImageTexture::~CGraphicImageTexture()
{
	Destroy();
}
//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec
