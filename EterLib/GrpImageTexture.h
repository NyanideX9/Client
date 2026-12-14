#pragma once

#include "GrpTexture.h"
#include "../eterImageLib/DXTCImage.h"

#ifdef ENABLE_LOADING_SCREEN_PROFILING
class CLoadingScreenProfiler
{
public:
	static bool IsLoadingScreenPath(const char* c_szFileName);
	static unsigned __int64 GetCounter();
	static unsigned __int64 GetElapsedMicroseconds(unsigned __int64 ullStart, unsigned __int64 ullEnd);
	static void Record(const char* c_szEvent, const char* c_szFileName, unsigned int uInputBytes, unsigned int uWidth, unsigned int uHeight, unsigned int uFormat, unsigned int uMipCount, int iCacheHit, int iFallback, long lResult, unsigned __int64 ullElapsedMicroseconds, unsigned __int64 ullExtraMicroseconds = 0);
	static void LoadBegin(const char* c_szFileName);
	static void LoadEnd(const char* c_szFileName, bool bSucceeded);
	static void ImageReady(const char* c_szFileName);
	static void OnPresent();
};
#endif

class CGraphicImageTexture : public CGraphicTexture
{
	public:
		CGraphicImageTexture();
		virtual ~CGraphicImageTexture();

		void		Destroy();

		bool		Create(UINT width, UINT height, D3DFORMAT d3dFmt, DWORD dwFilter = D3DX_FILTER_LINEAR);
		bool		CreateDeviceObjects();

		void		CreateFromTexturePointer(const CGraphicTexture* c_pSrcTexture);
		bool		CreateFromDiskFile(const char* c_szFileName, D3DFORMAT d3dFmt, DWORD dwFilter = D3DX_FILTER_LINEAR);
#ifdef DIRECTX9
		bool		CreateFromMemoryFile(UINT bufSize, const void* c_pvBuf, D3DFORMAT d3dFmt, const char* fileName, DWORD dwFilter = D3DX_FILTER_LINEAR);
		bool		CreateFromMemoryFile(UINT bufSize, const void* c_pvBuf, D3DFORMAT d3dFmt, DWORD dwFilter = D3DX_FILTER_LINEAR);
#else
		bool		CreateFromMemoryFile(UINT bufSize, const void* c_pvBuf, D3DFORMAT d3dFmt, DWORD dwFilter = D3DX_FILTER_LINEAR);
#endif
		bool		CreateDDSTexture(CDXTCImage & image, const BYTE * c_pbBuf);

		void		SetFileName(const char * c_szFileName);

		bool		Lock(int* pRetPitch, void** ppRetPixels, int level=0);
		void		Unlock(int level=0);

	protected:
		void		Initialize();

		D3DFORMAT	m_d3dFmt;
		DWORD		m_dwFilter;

		std::string m_stFileName;
};
//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec
