#ifndef __INC_METIN_II_ZSTD_H__
#define __INC_METIN_II_ZSTD_H__

#include <windows.h>

class CZstdObject
{
public:
	CZstdObject();
	~CZstdObject();

	void Clear();
	bool Decompress(const BYTE* pbData, DWORD dwDataSize);

	BYTE* GetBuffer() const { return m_pbBuffer; }
	DWORD GetSize() const { return m_dwSize; }

private:
	BYTE* m_pbBuffer;
	DWORD m_dwSize;
};

#endif
