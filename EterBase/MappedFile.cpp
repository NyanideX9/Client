#include "StdAfx.h"
#include "MappedFile.h"
#include "Debug.h"

#include <new>
#include <cstdint>

#if defined(ENABLE_VFS_SHADOW_VALIDATION) || defined(ENABLE_VFS_RUNTIME)
static unsigned long g_ulCMappedFileVfsAllocations = 0;
static unsigned long g_ulCMappedFileVfsTransfers = 0;
static unsigned long g_ulCMappedFileVfsReleases = 0;

extern "C" void VfsResetCMappedFileOwnershipCounters()
{
	g_ulCMappedFileVfsAllocations = 0;
	g_ulCMappedFileVfsTransfers = 0;
	g_ulCMappedFileVfsReleases = 0;
}

extern "C" void VfsGetCMappedFileOwnershipCounters(unsigned long* pulAllocations,
	unsigned long* pulTransfers, unsigned long* pulReleases)
{
	if (pulAllocations) *pulAllocations = g_ulCMappedFileVfsAllocations;
	if (pulTransfers) *pulTransfers = g_ulCMappedFileVfsTransfers;
	if (pulReleases) *pulReleases = g_ulCMappedFileVfsReleases;
}
#endif

CMappedFile::CMappedFile() :
m_hFM(NULL),
m_lpMapData(NULL),
m_dataOffset(0),
m_mapSize(0),
m_seekPosition(0),
m_pLZObj(NULL),
m_pbBufLinkData(NULL),
m_dwBufLinkSize(0),
m_pbOwnedVfsBuffer(NULL),
m_dwOwnedVfsBufferSize(0),
m_pbAppendResultDataBlock(NULL),
m_dwAppendResultDataSize(0),
m_lpData(NULL)
{
}

CMappedFile::~CMappedFile()
{
	Destroy();
}

BOOL CMappedFile::Create(const char * filename)
{
	Destroy();
	return CFileBase::Create(filename, FILEMODE_READ);
}

BOOL CMappedFile::Create(const char * filename, const void** dest, int offset, int size)
{
	if (!CMappedFile::Create(filename))
		return NULL;

	int ret = Map(dest, offset, size);
	return (ret) > 0;
}

LPCVOID CMappedFile::Get()
{
	return m_lpData;
}

void CMappedFile::Link(DWORD dwBufSize, const void* c_pvBufData)
{
	bool bKeepOwnedBuffer = false;
	if (m_pbOwnedVfsBuffer && c_pvBufData)
	{
		const std::uintptr_t uBegin = reinterpret_cast<std::uintptr_t>(m_pbOwnedVfsBuffer);
		const std::uintptr_t uData = reinterpret_cast<std::uintptr_t>(c_pvBufData);
		const std::uintptr_t uMax = static_cast<std::uintptr_t>(-1);
		if (uBegin <= uMax - m_dwOwnedVfsBufferSize)
		{
			const std::uintptr_t uEnd = uBegin + m_dwOwnedVfsBufferSize;
			if (uData >= uBegin && uData <= uEnd)
			{
				if (dwBufSize > uEnd - uData)
					return;
				bKeepOwnedBuffer = true;
			}
		}
	}
	if (m_pbOwnedVfsBuffer && !bKeepOwnedBuffer)
	{
		delete [] m_pbOwnedVfsBuffer;
		m_pbOwnedVfsBuffer = NULL;
		m_dwOwnedVfsBufferSize = 0;
		#if defined(ENABLE_VFS_SHADOW_VALIDATION) || defined(ENABLE_VFS_RUNTIME)
		++g_ulCMappedFileVfsReleases;
		#endif
	}
	m_dwBufLinkSize = dwBufSize;
	m_pbBufLinkData = (BYTE*)c_pvBufData;
	m_lpData = (LPVOID)c_pvBufData;
	m_seekPosition = 0;
}

BOOL CMappedFile::LinkOwnedCopy(DWORD dwBufSize, const void* c_pvBufData, const void** dest)
{
	if (!dest || (dwBufSize != 0 && !c_pvBufData))
		return FALSE;

	BYTE* pOwnedBuffer = NULL;
	if (dwBufSize != 0)
	{
		pOwnedBuffer = new (std::nothrow) BYTE[dwBufSize];
		if (!pOwnedBuffer)
			return FALSE;
		memcpy(pOwnedBuffer, c_pvBufData, dwBufSize);
	}

	Destroy();
	m_pbOwnedVfsBuffer = pOwnedBuffer;
	m_dwOwnedVfsBufferSize = dwBufSize;
	m_pbBufLinkData = pOwnedBuffer;
	m_dwBufLinkSize = dwBufSize;
	m_lpData = pOwnedBuffer;
	*dest = pOwnedBuffer;
	#if defined(ENABLE_VFS_SHADOW_VALIDATION) || defined(ENABLE_VFS_RUNTIME)
	if (pOwnedBuffer)
		++g_ulCMappedFileVfsAllocations;
	++g_ulCMappedFileVfsTransfers;
	#endif
	return TRUE;
}

void CMappedFile::Unlink()
{
	BYTE* pOldLinkData = m_pbBufLinkData;
	if (m_pbOwnedVfsBuffer)
	{
		m_lpData = NULL;
		delete [] m_pbOwnedVfsBuffer;
		m_pbOwnedVfsBuffer = NULL;
		m_dwOwnedVfsBufferSize = 0;
		#if defined(ENABLE_VFS_SHADOW_VALIDATION) || defined(ENABLE_VFS_RUNTIME)
		++g_ulCMappedFileVfsReleases;
		#endif
	}
	if (m_lpData == pOldLinkData)
		m_lpData = NULL;
	m_pbBufLinkData = NULL;
	m_dwBufLinkSize = 0;
	m_seekPosition = 0;
}

void CMappedFile::BindLZObject(CLZObject * pLZObj)
{
	assert(m_pLZObj == NULL);
	m_pLZObj = pLZObj;

	Link(m_pLZObj->GetSize(), m_pLZObj->GetBuffer());
}

void CMappedFile::BindLZObjectWithBufferedSize(CLZObject * pLZObj)
{
	assert(m_pLZObj == NULL);
	m_pLZObj = pLZObj;

	Link(m_pLZObj->GetBufferSize(), m_pLZObj->GetBuffer());
}

BYTE* CMappedFile::AppendDataBlock( const void* pBlock, DWORD dwBlockSize )
{
	if (dwBlockSize != 0 && !pBlock)
		return NULL;

	if (dwBlockSize > 0xFFFFFFFFu - m_dwBufLinkSize)
		return NULL;

	if (m_dwBufLinkSize != 0 && !m_pbBufLinkData)
		return NULL;

	const DWORD dwNewSize = m_dwBufLinkSize + dwBlockSize;
	BYTE* pNewData = NULL;
	if (dwNewSize != 0)
	{
		pNewData = new (std::nothrow) BYTE[dwNewSize];
		if (!pNewData)
			return NULL;

		if (m_dwBufLinkSize != 0)
			memcpy(pNewData, m_pbBufLinkData, m_dwBufLinkSize);
		if (dwBlockSize != 0)
			memcpy(pNewData + m_dwBufLinkSize, pBlock, dwBlockSize);
	}

	BYTE* pOldAppendData = m_pbAppendResultDataBlock;
	m_pbAppendResultDataBlock = pNewData;
	m_dwAppendResultDataSize = dwNewSize;
	Link(dwNewSize, pNewData);

	if (pOldAppendData)
		delete [] pOldAppendData;

	return pNewData;
}

void CMappedFile::Destroy()
{
	if (m_pLZObj)
	{
		delete m_pLZObj;
		m_pLZObj = NULL;
	}

	if (NULL != m_lpMapData)
	{
		Unmap(m_lpMapData);
		m_lpMapData = NULL;
	}

	if (NULL != m_hFM)
	{
		CloseHandle(m_hFM);
		m_hFM = NULL;
	}

	if( m_pbAppendResultDataBlock )
	{
		delete []m_pbAppendResultDataBlock;
		m_pbAppendResultDataBlock = NULL;
	}

	if (m_pbOwnedVfsBuffer)
	{
		delete [] m_pbOwnedVfsBuffer;
		m_pbOwnedVfsBuffer = NULL;
		m_dwOwnedVfsBufferSize = 0;
		#if defined(ENABLE_VFS_SHADOW_VALIDATION) || defined(ENABLE_VFS_RUNTIME)
		++g_ulCMappedFileVfsReleases;
		#endif
	}

	m_dwAppendResultDataSize = 0;

	m_pbBufLinkData = NULL;
	m_dwBufLinkSize = 0;
	m_lpData = NULL;

	m_seekPosition = 0;
	m_dataOffset = 0;
	m_mapSize = 0;

	CFileBase::Destroy();
}

int CMappedFile::Seek(DWORD offset, int iSeekType)
{
	const DWORD dwLogicalSize = Size();
	switch (iSeekType)
	{
		case SEEK_TYPE_BEGIN:
			if (offset > dwLogicalSize)
				offset = dwLogicalSize;

			m_seekPosition = offset;
			break;

		case SEEK_TYPE_CURRENT:
			m_seekPosition = offset > dwLogicalSize - min(m_seekPosition, dwLogicalSize)
				? dwLogicalSize : m_seekPosition + offset;
			break;

		case SEEK_TYPE_END:
			m_seekPosition = offset > dwLogicalSize ? 0 : dwLogicalSize - offset;
			break;
	}

	return m_seekPosition;
}

//DWORD g_dwCount=0;

int CMappedFile::Map(const void **dest, int offset, int size)
{
	if (!dest || offset < 0 || size < 0)
		return 0;
	m_dataOffset = offset;

	if (size == 0)
		m_mapSize = m_dwSize;
	else
		m_mapSize = size;

	if (static_cast<unsigned long long>(m_dataOffset) + m_mapSize > m_dwSize)
		return NULL;

	SYSTEM_INFO SysInfo;
	GetSystemInfo(&SysInfo);
	DWORD dwSysGran = SysInfo.dwAllocationGranularity;
	DWORD dwFileMapStart = (m_dataOffset / dwSysGran) * dwSysGran;
	DWORD dwMapViewSize = (m_dataOffset % dwSysGran) + m_mapSize;
	INT iViewDelta = m_dataOffset - dwFileMapStart;

	m_hFM = CreateFileMapping(m_hFile,				// handle
							  NULL,					// security
							  PAGE_READONLY,		// flProtect
							  0,					// high
							  m_dataOffset + m_mapSize,	// low
							  NULL);				// name

	if (!m_hFM)
	{
		OutputDebugString("CMappedFile::Map !m_hFM\n");
		return NULL;
	}

	m_lpMapData = MapViewOfFile(m_hFM,
								FILE_MAP_READ,
								0,
								dwFileMapStart,
								dwMapViewSize);

	if (!m_lpMapData) // Success
	{
		TraceError("CMappedFile::Map !m_lpMapData %lu", GetLastError());
		return 0;
	}

	//g_dwCount++;
	//Tracenf("MAPFILE %d", g_dwCount);

	m_lpData = (char*) m_lpMapData + iViewDelta;
	*dest = (char*) m_lpData;
	m_seekPosition = 0;

	Link(m_mapSize, m_lpData);

	return (m_mapSize);
}

BYTE * CMappedFile::GetCurrentSeekPoint()
{
	if (!m_pbBufLinkData || m_seekPosition > m_dwBufLinkSize)
		return NULL;
	return m_pbBufLinkData + m_seekPosition;
	//return m_pLZObj ? m_pLZObj->GetBuffer() + m_seekPosition : (BYTE *) m_lpData + m_seekPosition;
}

DWORD CMappedFile::Size()
{
	return m_dwBufLinkSize;
	/*
	if (m_pLZObj)
		return m_pLZObj->GetSize();

	return (m_mapSize);
	*/
}

DWORD CMappedFile::GetPosition()
{
	return m_dataOffset;
}

BOOL CMappedFile::Read(void * dest, int bytes)
{
	if (bytes < 0 || m_seekPosition > Size() || static_cast<DWORD>(bytes) > Size() - m_seekPosition)
		return FALSE;
	if (bytes == 0)
		return TRUE;
	if (!dest || !GetCurrentSeekPoint())
		return FALSE;

	memcpy(dest, GetCurrentSeekPoint(), bytes);
	m_seekPosition += bytes;
	return TRUE;
}

DWORD CMappedFile::GetSeekPosition(void)
{
	return m_seekPosition;
}

void CMappedFile::Unmap(LPCVOID data)
{
	if (UnmapViewOfFile(data))
	{
		//g_dwCount--;
		//Tracenf("UNMAPFILE %d", g_dwCount);
	}
	else
	{
		TraceError("CMappedFile::Unmap - Error");
	}
	m_lpData = NULL;
}
//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec
