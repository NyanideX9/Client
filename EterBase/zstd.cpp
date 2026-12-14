#include "StdAfx.h"
#include "zstd.h"
#include "Debug.h"

#include <new>

#include <zstd/zstd.h>

#ifndef MAKEFOURCC
#define MAKEFOURCC(ch0, ch1, ch2, ch3) \
	((DWORD)(BYTE)(ch0) | ((DWORD)(BYTE)(ch1) << 8) | \
	((DWORD)(BYTE)(ch2) << 16) | ((DWORD)(BYTE)(ch3) << 24))
#endif

namespace
{
	const DWORD c_dwMcozFourCC = MAKEFOURCC('M', 'C', 'O', 'Z');
	const DWORD c_dwMcozHeaderSize = 16;
	const DWORD c_dwMcozMarkerSize = sizeof(DWORD);
	const DWORD c_dwMcozDataOffset = c_dwMcozHeaderSize + c_dwMcozMarkerSize;
}

CZstdObject::CZstdObject() :
	m_pbBuffer(NULL),
	m_dwSize(0)
{
}

CZstdObject::~CZstdObject()
{
	Clear();
}

void CZstdObject::Clear()
{
	if (m_pbBuffer)
	{
		delete [] m_pbBuffer;
		m_pbBuffer = NULL;
	}

	m_dwSize = 0;
}

bool CZstdObject::Decompress(const BYTE* pbData, DWORD dwDataSize)
{
	Clear();

	if (!pbData || dwDataSize < c_dwMcozDataOffset)
	{
		TraceError("ZSTD: invalid MCOZ buffer");
		return false;
	}

	DWORD dwFourCC;
	DWORD dwEncryptedSize;
	DWORD dwCompressedSize;
	DWORD dwRealSize;
	DWORD dwMarker;

	memcpy(&dwFourCC, pbData, sizeof(dwFourCC));
	memcpy(&dwEncryptedSize, pbData + 4, sizeof(dwEncryptedSize));
	memcpy(&dwCompressedSize, pbData + 8, sizeof(dwCompressedSize));
	memcpy(&dwRealSize, pbData + 12, sizeof(dwRealSize));
	memcpy(&dwMarker, pbData + c_dwMcozHeaderSize, sizeof(dwMarker));

	if (dwFourCC != c_dwMcozFourCC || dwEncryptedSize != 0 || dwMarker != c_dwMcozFourCC)
	{
		TraceError("ZSTD: invalid MCOZ header");
		return false;
	}

	if (dwRealSize > 0x7FFFFFFFUL)
	{
		TraceError("ZSTD: real size exceeds 32-bit client limit");
		return false;
	}

	if (dwCompressedSize > dwDataSize - c_dwMcozDataOffset)
	{
		TraceError("ZSTD: compressed size exceeds MCOZ buffer");
		return false;
	}

	if (dwCompressedSize != dwDataSize - c_dwMcozDataOffset)
	{
		TraceError("ZSTD: MCOZ size differs");
		return false;
	}

	m_pbBuffer = new (std::nothrow) BYTE[dwRealSize ? dwRealSize : 1];
	if (!m_pbBuffer)
	{
		TraceError("ZSTD: cannot allocate %lu bytes", dwRealSize);
		return false;
	}

	const size_t zstdSize = ZSTD_decompress(m_pbBuffer, dwRealSize,
		pbData + c_dwMcozDataOffset, dwCompressedSize);
	if (ZSTD_isError(zstdSize) || zstdSize != dwRealSize)
	{
		TraceError("ZSTD: decompression failed (%s), size %lu/%lu",
			ZSTD_getErrorName(zstdSize), static_cast<unsigned long>(zstdSize),
			static_cast<unsigned long>(dwRealSize));
		Clear();
		return false;
	}

	m_dwSize = dwRealSize;
	return true;
}
