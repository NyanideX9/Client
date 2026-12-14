#ifndef __INC_ETERPACK_VFS_RUNTIME_BACKEND_H__
#define __INC_ETERPACK_VFS_RUNTIME_BACKEND_H__

#if defined(ENABLE_VFS_RUNTIME)

#include <memory>
#include <string>

class CEterPackManager;

class CVfsRuntimeBackend
{
public:
	CVfsRuntimeBackend();
	~CVfsRuntimeBackend();
	void SetRunId(const char* c_szRunId);
	bool Initialize(CEterPackManager& packManager);
	void Shutdown();
	const char* GetEffectiveMode() const;
	const char* GetLastError() const;
	bool IsActive() const;
#if defined(ENABLE_VFS_RUNTIME_TEST_SEAM)
	enum ETestFault
	{
		TEST_FAULT_NONE,
		TEST_FAULT_MISSING_MAPPING,
		TEST_FAULT_WRONG_RECORD_ID,
		TEST_FAULT_GENERATION_MISMATCH,
		TEST_FAULT_PAYLOAD_ERROR,
		TEST_FAULT_OVERSIZED_RESOURCE,
		TEST_FAULT_OWNED_COPY_FAILURE
	};
	void SetTestFault(ETestFault eFault);
#endif

private:
	struct SImpl;
	std::unique_ptr<SImpl> m_pkImpl;
};

#endif
#endif
