#include "StdAfx.h"

#if defined(ENABLE_VFS_RUNTIME)

#include "VfsRuntimeBackend.h"
#include "EterPackManager.h"
#include "vfs/vfs.h"

#include <windows.h>
#include <bcrypt.h>
#include <psapi.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <vector>

extern "C" void VfsGetCMappedFileOwnershipCounters(unsigned long*, unsigned long*, unsigned long*);
extern "C" void VfsGetFinderLockTicks(LONG64*, LONG64*);
extern "C" void VfsResetFilesystemProbeCounters();
extern "C" void VfsGetFilesystemProbeCounters(unsigned long*, unsigned long*, unsigned long*, unsigned long*, unsigned long*, unsigned long*);

namespace
{
struct SMapRecord
{
	DWORD dwLegacyRecordId;
	std::string stLegacyHex;
	std::string stCanonical;
	std::string stSha256;
	std::uint64_t qwLogicalSize;
	vfs::FileMetadata metadata;
};

struct SRuntimeCounters
{
	volatile LONG64 legacyReads = 0;
	volatile LONG64 vfsReads = 0;
	volatile LONG64 vfsBytes = 0;
	volatile LONG64 pilotLogicalBytes = 0;
	volatile LONG64 coveredRequests = 0;
	volatile LONG64 shadowMatches = 0;
	volatile LONG64 sourceMismatches = 0;
	volatile LONG64 payloadMismatches = 0;
	volatile LONG64 legacyBypasses = 0;
	volatile LONG64 rejectedRequests = 0;
	volatile LONG64 vfsErrors = 0;
	volatile LONG64 payloadErrors = 0;
	volatile LONG64 lookupUs = 0;
	volatile LONG64 readUs = 0;
	volatile LONG64 decodeUs = 0;
	volatile LONG64 checksumUs = 0;
	volatile LONG64 copyBytes = 0;
	volatile LONG64 copyUs = 0;
	volatile LONG64 ownedAllocations = 0;
	volatile LONG64 ownedReleases = 0;
	volatile LONG64 storedBytesRead = 0;
	volatile LONG64 rawReads = 0;
	volatile LONG64 lz4Reads = 0;
	volatile LONG64 zstdReads = 0;
	volatile LONG64 successfulPayloadReads = 0;
	volatile LONG64 pilotResourcesDelivered = 0;
	volatile LONG64 pilotDeliveryErrors = 0;
	volatile LONG64 shadowComparisonsCompleted = 0;
	volatile LONG64 shadowMismatches = 0;
	volatile LONG64 activeDecodedBytes = 0;
	volatile LONG64 peakDecodedBytes = 0;
	volatile LONG64 temporaryBufferBytes = 0;
	volatile LONG64 peakTemporaryBufferBytes = 0;
	volatile LONG64 legacyBypassUncoveredSource = 0;
	volatile LONG64 legacyBypassMissingMapping = 0;
	volatile LONG64 legacyBypassRecordMismatch = 0;
	volatile LONG64 sourceGenerationMismatches = 0;
	volatile LONG64 invalidSelectedInputs = 0;
};

const std::uint64_t kMaxVfsRuntimeResourceBytes = 64ULL * 1024ULL * 1024ULL;

LONGLONG QpcNow()
{
	LARGE_INTEGER value;
	QueryPerformanceCounter(&value);
	return value.QuadPart;
}

LONGLONG QpcToUs(LONGLONG ticks)
{
	LARGE_INTEGER frequency;
	QueryPerformanceFrequency(&frequency);
	return frequency.QuadPart ? (ticks * 1000000LL) / frequency.QuadPart : 0;
}

void Add(volatile LONG64* value, LONGLONG amount)
{
	InterlockedExchangeAdd64(value, amount);
}

std::string Hex(const unsigned char* bytes, std::size_t count)
{
	static const char digits[] = "0123456789ABCDEF";
	std::string result;
	result.reserve(count * 2);
	for (std::size_t i = 0; i < count; ++i)
	{
		result.push_back(digits[bytes[i] >> 4]);
		result.push_back(digits[bytes[i] & 15]);
	}
	return result;
}

std::vector<unsigned char> Unhex(const std::string& value)
{
	if ((value.size() & 1) != 0)
		throw std::runtime_error("odd length HEX");
	std::vector<unsigned char> result;
	result.reserve(value.size() / 2);
	for (std::size_t i = 0; i < value.size(); i += 2)
	{
		auto digit = [](char c) -> int {
			if (c >= '0' && c <= '9') return c - '0';
			if (c >= 'A' && c <= 'F') return c - 'A' + 10;
			if (c >= 'a' && c <= 'f') return c - 'a' + 10;
			return -1;
		};
		const int high = digit(value[i]);
		const int low = digit(value[i + 1]);
		if (high < 0 || low < 0)
			throw std::runtime_error("invalid HEX");
		result.push_back(static_cast<unsigned char>((high << 4) | low));
	}
	return result;
}

std::string Sha256File(const std::string& path)
{
	std::ifstream input(path.c_str(), std::ios::binary);
	if (!input)
		throw std::runtime_error("cannot open identity input");
	struct SAlgorithmGuard
	{
		BCRYPT_ALG_HANDLE handle;
		~SAlgorithmGuard()
		{
			if (handle)
				BCryptCloseAlgorithmProvider(handle, 0);
		}
	} algorithm = { NULL };
	DWORD objectSize = 0, bytes = 0;
	if (BCryptOpenAlgorithmProvider(&algorithm.handle, BCRYPT_SHA256_ALGORITHM, NULL, 0) != 0)
		throw std::runtime_error("SHA-256 provider unavailable");
	if (BCryptGetProperty(algorithm.handle, BCRYPT_OBJECT_LENGTH, reinterpret_cast<PUCHAR>(&objectSize), sizeof(objectSize), &bytes, 0) != 0)
		throw std::runtime_error("SHA-256 object size unavailable");
	std::vector<unsigned char> object(objectSize);
	struct SHashGuard
	{
		BCRYPT_HASH_HANDLE handle;
		~SHashGuard()
		{
			if (handle)
				BCryptDestroyHash(handle);
		}
	} hash = { NULL };
	unsigned char digest[32] = {};
	if (BCryptCreateHash(algorithm.handle, &hash.handle, object.data(), objectSize, NULL, 0, 0) != 0)
		throw std::runtime_error("SHA-256 initialization failed");
	char buffer[65536];
	while (input)
	{
		input.read(buffer, sizeof(buffer));
		const std::streamsize count = input.gcount();
		if (count > 0 && BCryptHashData(hash.handle, reinterpret_cast<PUCHAR>(buffer), static_cast<ULONG>(count), 0) != 0)
			throw std::runtime_error("SHA-256 update failed");
	}
	if (input.bad() || (input.fail() && !input.eof()))
		throw std::runtime_error("SHA-256 input read failed");
	const NTSTATUS status = BCryptFinishHash(hash.handle, digest, sizeof(digest), 0);
	if (status != 0)
		throw std::runtime_error("SHA-256 finalization failed");
	return Hex(digest, sizeof(digest));
}

#if defined(ENABLE_VFS_RUNTIME_TEST_SEAM)
extern "C" int VfsRuntimeTestSha256File(const char* c_szPath, char* c_szOutput, unsigned long ulOutputCapacity)
{
	if (!c_szPath || !c_szOutput || ulOutputCapacity < 65)
		return 0;
	try
	{
		const std::string value = Sha256File(c_szPath);
		memcpy(c_szOutput, value.c_str(), value.size() + 1);
		return 1;
	}
	catch (...)
	{
		c_szOutput[0] = '\0';
		return 0;
	}
}
#endif

std::string ExeDirectory()
{
	char path[MAX_PATH + 1] = {};
	const DWORD length = GetModuleFileNameA(NULL, path, MAX_PATH);
	if (!length || length >= MAX_PATH)
		throw std::runtime_error("cannot resolve executable directory");
	char* slash = strrchr(path, '\\');
	if (!slash)
		throw std::runtime_error("executable path has no directory");
	*slash = '\0';
	return path;
}

std::string ModulePath()
{
	char path[MAX_PATH + 1] = {};
	const DWORD length = GetModuleFileNameA(NULL, path, MAX_PATH);
	if (!length || length >= MAX_PATH)
		throw std::runtime_error("cannot resolve executable path");
	return path;
}

std::string TimestampNow()
{
	SYSTEMTIME time = {};
	GetLocalTime(&time);
	char value[64] = {};
	_snprintf_s(value, sizeof(value), _TRUNCATE,
		"%04u-%02u-%02uT%02u:%02u:%02u.%03u",
		time.wYear, time.wMonth, time.wDay, time.wHour, time.wMinute,
		time.wSecond, time.wMilliseconds);
	return value;
}

std::vector<std::string> Split(const std::string& value, char delimiter)
{
	std::vector<std::string> parts;
	std::istringstream input(value);
	std::string part;
	while (std::getline(input, part, delimiter))
		parts.push_back(part);
	return parts;
}
}

struct CVfsRuntimeBackend::SImpl
{
	struct SMount
	{
		std::string name;
		CEterPack* pack = NULL;
		DWORD generation = 0;
		std::unique_ptr<vfs::ArchiveReader> archive;
		std::map<std::string, SMapRecord> records;
		std::set<std::string> uniquePaths;
		std::map<std::string, std::set<DWORD> > pathRecordIds;
		vfs::BufferLease shadowLease;
		bool shadowPending = false;
		LONGLONG archiveId = 0;
		volatile LONG64 runtimeRequests = 0;
		volatile LONG64 successfulPayloadReads = 0;
		volatile LONG64 successfulDeliveries = 0;
		volatile LONG64 logicalBytes = 0;
		volatile LONG64 storedBytes = 0;
		volatile LONG64 deliveryErrors = 0;
	};

	CEterPackManager* manager = NULL;
	std::map<CEterPack*, std::unique_ptr<SMount> > mounts;
	SRuntimeCounters counters;
	std::string requestedMode;
	std::string effectiveMode = "LEGACY";
	std::string lastError;
	std::string runtimeDirectory;
	std::string runDirectory;
	std::string runId;
	std::string executablePath;
	std::string buildId;
	std::string startupTimestamp;
	std::string shutdownTimestamp;
	std::uint64_t metadataBytes = 0;
	std::uint64_t mountedArchiveCount = 0;
	std::uint64_t uniqueCoveredPathCount = 0;
	std::uint64_t validatedRecords = 0;
	std::uint64_t startupUs = 0;
	bool callbackRegistered = false;
	bool callbackWasRegistered = false;
	bool active = false;
	bool shuttingDown = false;
	#if defined(ENABLE_VFS_RUNTIME_TEST_SEAM)
	CVfsRuntimeBackend::ETestFault testFault = CVfsRuntimeBackend::TEST_FAULT_NONE;
	#endif
	volatile LONG startupRuntimeReadWritten = 0;
	volatile LONG pilotDeliveryStatusWritten = 0;
	std::uint64_t openArchiveHandlesCurrent = 0;

	void WriteStartupStatus(const char* event, const char* detail)
	{
		if (runDirectory.empty())
			return;
		const std::string path = runDirectory + "\\vfs_runtime_startup_status.txt";
		HANDLE file = CreateFileA(path.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE,
			NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
		if (file == INVALID_HANDLE_VALUE)
			return;
		SYSTEMTIME time = {};
		GetLocalTime(&time);
		char line[1024] = {};
		const int length = _snprintf_s(line, sizeof(line), _TRUNCATE,
			"%04u-%02u-%02u %02u:%02u:%02u.%03u pid=%lu run_id=%s mode=%s event=%s detail=%s\r\n",
			time.wYear, time.wMonth, time.wDay, time.wHour, time.wMinute, time.wSecond,
			time.wMilliseconds, GetCurrentProcessId(), runId.c_str(), requestedMode.c_str(),
			event ? event : "unknown", detail ? detail : "");
		if (length > 0)
		{
			DWORD written = 0;
			WriteFile(file, line, static_cast<DWORD>(length), &written, NULL);
			FlushFileBuffers(file);
		}
		CloseHandle(file);
	}

	static int SelectedRead(CEterPack* pack, DWORD generation, TEterPackIndex* index,
		const char* normalizedName, CMappedFile& mapped, LPCVOID* data, void* context)
	{
		SImpl* self = static_cast<SImpl*>(context);
		if (!self || self->shuttingDown)
			return CEterPackManager::VFS_SELECTED_READ_NOT_HANDLED;
		try
		{
			return self->ReadSelected(pack, generation, index, normalizedName, mapped, data);
		}
		catch (...)
		{
			Add(&self->counters.payloadErrors, 1);
			if (self->effectiveMode == "PILOT")
				Add(&self->counters.rejectedRequests, 1);
			Add(&self->counters.vfsErrors, 1);
			return self->effectiveMode == "PILOT" ? CEterPackManager::VFS_SELECTED_READ_ERROR : CEterPackManager::VFS_SELECTED_READ_NOT_HANDLED;
		}
	}

	static void ReadComplete(CEterPack* pack, DWORD generation, TEterPackIndex* index,
		const char* normalizedName, CMappedFile& mapped, LPCVOID data, bool legacyOk, void* context)
	{
		SImpl* self = static_cast<SImpl*>(context);
		if (!self || self->shuttingDown)
			return;
		try
		{
			self->CompleteSelected(pack, generation, index, normalizedName, mapped, data, legacyOk);
		}
		catch (...)
		{
			Add(&self->counters.vfsErrors, 1);
		}
	}

	int ReadSelected(CEterPack* pack, DWORD generation, TEterPackIndex* index,
		const char* normalizedName, CMappedFile& mapped, LPCVOID* data)
	{
		const LONGLONG start = QpcNow();
		auto it = mounts.find(pack);
		Add(&counters.lookupUs, QpcToUs(QpcNow() - start));
		if (it == mounts.end())
		{
			Add(&counters.legacyBypasses, 1);
			Add(&counters.legacyBypassUncoveredSource, 1);
			return CEterPackManager::VFS_SELECTED_READ_NOT_HANDLED;
		}
		SMount& mount = *it->second;
		Add(&mount.runtimeRequests, 1);
		#if defined(ENABLE_VFS_RUNTIME_TEST_SEAM)
		if (testFault != CVfsRuntimeBackend::TEST_FAULT_NONE)
		{
			const CVfsRuntimeBackend::ETestFault fault = testFault;
			testFault = CVfsRuntimeBackend::TEST_FAULT_NONE;
			if (fault == CVfsRuntimeBackend::TEST_FAULT_MISSING_MAPPING ||
				fault == CVfsRuntimeBackend::TEST_FAULT_WRONG_RECORD_ID ||
				fault == CVfsRuntimeBackend::TEST_FAULT_GENERATION_MISMATCH)
			{
				Add(&counters.sourceMismatches, 1);
				Add(&counters.vfsErrors, 1);
				if (fault == CVfsRuntimeBackend::TEST_FAULT_GENERATION_MISMATCH)
					Add(&counters.sourceGenerationMismatches, 1);
				if (effectiveMode == "SHADOW")
				{
					Add(&counters.legacyBypasses, 1);
					if (fault == CVfsRuntimeBackend::TEST_FAULT_MISSING_MAPPING)
						Add(&counters.legacyBypassMissingMapping, 1);
					else
						Add(&counters.legacyBypassRecordMismatch, 1);
				}
				else
				{
					Add(&counters.rejectedRequests, 1);
					Add(&counters.pilotDeliveryErrors, 1);
				}
				return effectiveMode == "PILOT" ? CEterPackManager::VFS_SELECTED_READ_ERROR : CEterPackManager::VFS_SELECTED_READ_NOT_HANDLED;
			}
			if (fault == CVfsRuntimeBackend::TEST_FAULT_PAYLOAD_ERROR ||
				fault == CVfsRuntimeBackend::TEST_FAULT_OVERSIZED_RESOURCE ||
				fault == CVfsRuntimeBackend::TEST_FAULT_OWNED_COPY_FAILURE)
			{
				Add(&mount.deliveryErrors, 1);
				Add(&counters.payloadErrors, 1);
				Add(&counters.payloadMismatches, 1);
				Add(&counters.vfsErrors, 1);
				if (effectiveMode == "SHADOW")
				{
					Add(&counters.legacyBypasses, 1);
					return CEterPackManager::VFS_SELECTED_READ_NOT_HANDLED;
				}
				Add(&counters.rejectedRequests, 1);
				Add(&counters.pilotDeliveryErrors, 1);
				return CEterPackManager::VFS_SELECTED_READ_ERROR;
			}
		}
		#endif
		if (mount.generation != generation || !index || index->id < 0 || !normalizedName)
		{
			Add(&counters.sourceMismatches, 1);
			Add(&counters.vfsErrors, 1);
			if (mount.generation != generation)
				Add(&counters.sourceGenerationMismatches, 1);
			else
				Add(&counters.invalidSelectedInputs, 1);
			if (effectiveMode == "PILOT")
				Add(&counters.rejectedRequests, 1);
			return effectiveMode == "PILOT" ? CEterPackManager::VFS_SELECTED_READ_ERROR : CEterPackManager::VFS_SELECTED_READ_NOT_HANDLED;
		}
		std::size_t length = 0;
		while (length <= FILENAME_MAX_LEN && normalizedName[length]) ++length;
		if (length > FILENAME_MAX_LEN)
		{
			Add(&counters.sourceMismatches, 1);
			Add(&counters.vfsErrors, 1);
			Add(&counters.invalidSelectedInputs, 1);
			if (effectiveMode == "PILOT")
				Add(&counters.rejectedRequests, 1);
			return effectiveMode == "PILOT" ? CEterPackManager::VFS_SELECTED_READ_ERROR : CEterPackManager::VFS_SELECTED_READ_NOT_HANDLED;
		}
		const std::string legacyHex = Hex(reinterpret_cast<const unsigned char*>(normalizedName), length);
		std::ostringstream key;
		key << static_cast<DWORD>(index->id) << ':' << legacyHex;
		auto recordIt = mount.records.find(key.str());
		if (recordIt == mount.records.end())
		{
			if (mount.pathRecordIds.find(legacyHex) != mount.pathRecordIds.end())
			{
				Add(&counters.sourceMismatches, 1);
				Add(&counters.vfsErrors, 1);
				if (effectiveMode != "PILOT")
				{
					Add(&counters.legacyBypasses, 1);
					Add(&counters.legacyBypassRecordMismatch, 1);
				}
			}
			else
			{
				Add(&counters.sourceMismatches, 1);
				Add(&counters.vfsErrors, 1);
				if (effectiveMode != "PILOT")
				{
					Add(&counters.legacyBypasses, 1);
					Add(&counters.legacyBypassMissingMapping, 1);
				}
			}
			if (effectiveMode == "PILOT")
			{
				Add(&counters.rejectedRequests, 1);
				Add(&counters.pilotDeliveryErrors, 1);
				Add(&counters.vfsErrors, 1);
				return CEterPackManager::VFS_SELECTED_READ_ERROR;
			}
			return CEterPackManager::VFS_SELECTED_READ_NOT_HANDLED;
		}
		SMapRecord& record = recordIt->second;
		if (record.dwLegacyRecordId != static_cast<DWORD>(index->id))
		{
			Add(&counters.sourceMismatches, 1);
			Add(&counters.vfsErrors, 1);
			if (effectiveMode != "PILOT")
			{
				Add(&counters.legacyBypasses, 1);
				Add(&counters.legacyBypassRecordMismatch, 1);
			}
			else
				Add(&counters.rejectedRequests, 1);
			return effectiveMode == "PILOT" ? CEterPackManager::VFS_SELECTED_READ_ERROR : CEterPackManager::VFS_SELECTED_READ_NOT_HANDLED;
		}
		if (record.metadata.payload.logicalSize > kMaxVfsRuntimeResourceBytes ||
			record.metadata.payload.storedSize > kMaxVfsRuntimeResourceBytes ||
			record.qwLogicalSize > kMaxVfsRuntimeResourceBytes)
		{
			Add(&mount.deliveryErrors, 1);
			Add(&counters.pilotDeliveryErrors, 1);
			Add(&counters.rejectedRequests, 1);
			Add(&counters.vfsErrors, 1);
			return effectiveMode == "PILOT" ? CEterPackManager::VFS_SELECTED_READ_ERROR : CEterPackManager::VFS_SELECTED_READ_NOT_HANDLED;
		}
		const LONGLONG readStart = QpcNow();
		vfs::SourceIdentity identity;
		identity.mountId = reinterpret_cast<std::uintptr_t>(pack);
		identity.archiveId = static_cast<std::uint64_t>(mount.archive->Info().archiveId);
		identity.generation = generation;
		identity.fileRecordId = record.metadata.fileRecordId;
		identity.payloadId = record.metadata.payloadId;
		identity.contentHash = record.metadata.payload.contentHash;
		identity.normalizedPath = record.stCanonical;
		identity.searchMode = vfs::SearchMode::SearchPackFirst;
		vfs::BufferLease lease = mount.archive->ReadPayload(record.metadata.payloadId, identity);
		Add(&counters.readUs, QpcToUs(QpcNow() - readStart));
		if (lease.Size() != record.qwLogicalSize)
		{
			Add(&counters.payloadErrors, 1);
			Add(&counters.payloadMismatches, 1);
			if (effectiveMode == "PILOT")
				Add(&counters.rejectedRequests, 1);
			Add(&counters.vfsErrors, 1);
			return effectiveMode == "PILOT" ? CEterPackManager::VFS_SELECTED_READ_ERROR : CEterPackManager::VFS_SELECTED_READ_NOT_HANDLED;
		}
		Add(&counters.storedBytesRead, record.metadata.payload.storedSize);
		Add(&counters.vfsBytes, lease.Size());
		Add(&counters.successfulPayloadReads, 1);
		Add(&mount.successfulPayloadReads, 1);
		Add(&mount.logicalBytes, lease.Size());
		Add(&mount.storedBytes, record.metadata.payload.storedSize);
		Add(&counters.coveredRequests, 1);
		Add(&counters.vfsReads, 1);
		if (InterlockedCompareExchange(&startupRuntimeReadWritten, 1, 0) == 0)
			WriteStartupStatus("first_runtime_resource_read", mount.name.c_str());
		Add(&counters.activeDecodedBytes, lease.Size());
		LONG64 activeBytes = InterlockedCompareExchange64(&counters.activeDecodedBytes, 0, 0);
		LONG64 peak = InterlockedCompareExchange64(&counters.peakDecodedBytes, 0, 0);
		while (activeBytes > peak && InterlockedCompareExchange64(&counters.peakDecodedBytes, activeBytes, peak) != peak)
			peak = InterlockedCompareExchange64(&counters.peakDecodedBytes, 0, 0);
		switch (record.metadata.payload.algorithm)
		{
		case vfs::CodecId::Raw: Add(&counters.rawReads, 1); break;
		case vfs::CodecId::Lz4: Add(&counters.lz4Reads, 1); break;
		case vfs::CodecId::Zstd: Add(&counters.zstdReads, 1); break;
		default: break;
		}
		if (effectiveMode == "SHADOW")
		{
			mount.shadowLease = std::move(lease);
			mount.shadowPending = true;
			return CEterPackManager::VFS_SELECTED_READ_NOT_HANDLED;
		}
		const LONGLONG copyStart = QpcNow();
		const DWORD size = static_cast<DWORD>(lease.Size());
		const void* ownedData = NULL;
		if (lease.Size() > kMaxVfsRuntimeResourceBytes || !mapped.LinkOwnedCopy(size, lease.Data(), &ownedData))
		{
			Add(&mount.deliveryErrors, 1);
			Add(&counters.pilotDeliveryErrors, 1);
			Add(&counters.payloadErrors, 1);
			Add(&counters.rejectedRequests, 1);
			Add(&counters.vfsErrors, 1);
			Add(&counters.activeDecodedBytes, -static_cast<LONGLONG>(lease.Size()));
			return CEterPackManager::VFS_SELECTED_READ_ERROR;
		}
		if (data) *data = ownedData;
		Add(&counters.copyUs, QpcToUs(QpcNow() - copyStart));
		Add(&counters.copyBytes, size);
		Add(&counters.ownedAllocations, size ? 1 : 0);
		Add(&counters.pilotResourcesDelivered, 1);
		Add(&mount.successfulDeliveries, 1);
		Add(&counters.pilotLogicalBytes, size);
		Add(&counters.activeDecodedBytes, -static_cast<LONGLONG>(lease.Size()));
		if (effectiveMode == "PILOT" && InterlockedCompareExchange(&pilotDeliveryStatusWritten, 1, 0) == 0)
			WriteStartupStatus("pilot_resource_delivered", mount.name.c_str());
		return CEterPackManager::VFS_SELECTED_READ_HANDLED;
	}

	void CompleteSelected(CEterPack* pack, DWORD generation, TEterPackIndex* index,
		const char* normalizedName, CMappedFile& mapped, LPCVOID data, bool legacyOk)
	{
		auto it = mounts.find(pack);
		if (it == mounts.end())
			return;
		SMount& mount = *it->second;
		if (!mount.shadowPending)
			return;
		vfs::BufferLease& lease = mount.shadowLease;
		const LPCVOID legacyData = data ? data : mapped.Get();
		const bool match = generation == mount.generation && index && normalizedName && legacyOk &&
			mapped.Size() == lease.Size() && (lease.Size() == 0 || (legacyData && std::memcmp(legacyData, lease.Data(), lease.Size()) == 0));
		Add(&counters.shadowComparisonsCompleted, 1);
		if (match)
			Add(&counters.shadowMatches, 1);
		else
		{
			Add(&counters.shadowMismatches, 1);
			Add(&counters.payloadMismatches, 1);
		}
		Add(&counters.legacyReads, 1);
		Add(&counters.activeDecodedBytes, -static_cast<LONGLONG>(lease.Size()));
		mount.shadowLease = vfs::BufferLease();
		mount.shadowPending = false;
	}

	bool LoadConfig(CEterPackManager& packManager)
	{
#if defined(VFS_RUNTIME_MODE_PILOT)
		requestedMode = "PILOT";
#elif defined(VFS_RUNTIME_MODE_SHADOW)
		requestedMode = "SHADOW";
#else
		return false;
#endif
		runtimeDirectory = ExeDirectory() + "\\vfs_runtime";
		std::ifstream config((runtimeDirectory + "\\config.ini").c_str(), std::ios::binary);
		if (!config)
			throw std::runtime_error("explicit vfs_runtime\\config.ini is missing");
		WriteStartupStatus("configuration_read", "config.ini opened");
		std::string line;
		bool modeSeen = false;
		std::vector<std::string> names;
		std::map<std::string, std::vector<std::string> > pins;
		std::map<std::string, std::uint64_t> expectedRecordCounts;
		while (std::getline(config, line))
		{
			if (!line.empty() && line.back() == '\r')
				line.pop_back();
			if (line.empty() || line[0] == '#') continue;
			if (line.compare(0, 5, "mode=") == 0)
			{
				if (modeSeen || line.substr(5) != requestedMode) throw std::runtime_error("requested mode/config mismatch");
				modeSeen = true;
			}
			else if (line.compare(0, 6, "mount=") == 0)
			{
				const std::vector<std::string> fields = Split(line.substr(6), '|');
				if (fields.size() != 7) throw std::runtime_error("malformed mount pin");
				if (fields[0] != "special_patch_ex" && fields[0] != "textureset" &&
					fields[0] != "special_patch_hair" && fields[0] != "special_patch_animation" &&
					fields[0] != "special_patch_common" && fields[0] != "sound" &&
					fields[0] != "icon" && fields[0] != "yw_npc_mount" &&
					fields[0] != "yw_npc_pet" && fields[0] != "yw_npc2" &&
					fields[0] != "yw_npc" && fields[0] != "yw_monster" &&
					fields[0] != "yw_monster2" && fields[0] != "yw_pc2" &&
					fields[0] != "yw_pc" && fields[0] != "season" &&
					fields[0] != "yw_etc" && fields[0] != "maps" &&
					fields[0] != "yw_zone" && fields[0] != "root" &&
					fields[0] != "locale" && fields[0] != "property")
					throw std::runtime_error("mount is outside pilot allowlist");
				if (pins.find(fields[0]) != pins.end()) throw std::runtime_error("duplicate mount pin");
				pins[fields[0]] = fields;
				names.push_back(fields[0]);
			}
			else if (line.compare(0, 13, "record_count=") == 0)
			{
				const std::vector<std::string> fields = Split(line.substr(13), '|');
				if (fields.size() != 2 || fields[0].empty()) throw std::runtime_error("malformed record count");
				if (expectedRecordCounts.find(fields[0]) != expectedRecordCounts.end())
					throw std::runtime_error("duplicate record count");
				if (fields[0] != "special_patch_ex" && fields[0] != "textureset" &&
					fields[0] != "special_patch_hair" && fields[0] != "special_patch_animation" &&
					fields[0] != "special_patch_common" && fields[0] != "sound" &&
					fields[0] != "icon" && fields[0] != "yw_npc_mount" &&
					fields[0] != "yw_npc_pet" && fields[0] != "yw_npc2" &&
					fields[0] != "yw_npc" && fields[0] != "yw_monster" &&
					fields[0] != "yw_monster2" && fields[0] != "yw_pc2" &&
					fields[0] != "yw_pc" && fields[0] != "season" &&
					fields[0] != "yw_etc" && fields[0] != "maps" &&
					fields[0] != "yw_zone" && fields[0] != "root" &&
					fields[0] != "locale" && fields[0] != "property")
					throw std::runtime_error("record count is outside pilot allowlist");
				expectedRecordCounts[fields[0]] = std::stoull(fields[1]);
			}
			else throw std::runtime_error("unknown VFS runtime configuration option");
		}
		const std::vector<std::string> group1 = { "special_patch_ex", "textureset", "special_patch_hair", "special_patch_animation", "special_patch_common", "sound", "icon" };
		const std::vector<std::string> set2 = { "special_patch_ex", "textureset" };
		const std::vector<std::string> set3 = { "special_patch_ex", "textureset", "special_patch_hair" };
		const std::vector<std::string> set4 = { "special_patch_ex", "textureset", "special_patch_hair", "special_patch_animation" };
		const std::vector<std::string> set5 = { "special_patch_ex", "textureset", "special_patch_hair", "special_patch_animation", "special_patch_common" };
		const std::vector<std::string> set6 = { "special_patch_ex", "textureset", "special_patch_hair", "special_patch_animation", "special_patch_common", "sound" };
		const std::vector<std::string> group2 = { "special_patch_ex", "textureset", "special_patch_hair", "special_patch_animation", "special_patch_common", "sound", "icon", "yw_npc_mount", "yw_npc_pet", "yw_npc2", "yw_npc", "yw_monster", "yw_monster2" };
		const std::vector<std::string> group3 = { "special_patch_ex", "textureset", "special_patch_hair", "special_patch_animation", "special_patch_common", "sound", "icon", "yw_npc_mount", "yw_npc_pet", "yw_npc2", "yw_npc", "yw_monster", "yw_monster2", "yw_pc2", "yw_pc", "season", "yw_etc" };
		const std::vector<std::string> group4 = { "special_patch_ex", "textureset", "special_patch_hair", "special_patch_animation", "special_patch_common", "sound", "icon", "yw_npc_mount", "yw_npc_pet", "yw_npc2", "yw_npc", "yw_monster", "yw_monster2", "yw_pc2", "yw_pc", "season", "yw_etc", "maps", "yw_zone" };
		const std::vector<std::string> group5 = { "special_patch_ex", "textureset", "special_patch_hair", "special_patch_animation", "special_patch_common", "sound", "icon", "yw_npc_mount", "yw_npc_pet", "yw_npc2", "yw_npc", "yw_monster", "yw_monster2", "yw_pc2", "yw_pc", "season", "yw_etc", "maps", "yw_zone", "root", "locale", "property" };
		std::vector<std::string> expectedNames;
		if (names == set2 || names == set3 || names == set4 || names == set5 || names == set6 ||
			names == group1 || names == group2 || names == group3 || names == group4 || names == group5)
			expectedNames = names;
		if (!modeSeen || expectedNames.empty())
			throw std::runtime_error("configuration must explicitly pin one approved ordered archive set");
		if (expectedNames.size() > 2 && expectedRecordCounts.size() != expectedNames.size())
			throw std::runtime_error("extended archive set requires record_count for every mount");
		const LONGLONG startupStart = QpcNow();
		for (const std::string& name : names)
		{
			const std::vector<std::string>& pin = pins[name];
			const std::string base = runtimeDirectory + "\\" + name;
			const std::string sourceBase = "pack\\" + name;
			if (Sha256File(sourceBase + ".eix") != pin[1] || Sha256File(sourceBase + ".epk") != pin[2] ||
				Sha256File(base + ".vfs") != pin[3] || Sha256File(base + ".map") != pin[4])
				throw std::runtime_error("source/archive/map SHA-256 pin mismatch: " + name);
			std::unique_ptr<SMount> mount(new SMount);
			mount->name = name;
			mount->pack = packManager.GetRegisteredPack(("pack/" + name).c_str());
			if (!mount->pack) throw std::runtime_error("allowlisted pack is not registered: " + name);
			mount->generation = packManager.GetPackGeneration(mount->pack);
			if (!mount->generation) throw std::runtime_error("pack generation is unavailable: " + name);
			mount->archive.reset(new vfs::ArchiveReader);
			mount->archive->Open(base + ".vfs");
			mount->archive->Verify(true);
			const vfs::ArchiveInfo& info = mount->archive->Info();
			if (info.archiveId != std::stoull(pin[5], nullptr, 16) || info.manifestHash != std::stoull(pin[6], nullptr, 16))
				throw std::runtime_error("VFS archive identity pin mismatch: " + name);
			std::ifstream mapFile((base + ".map").c_str(), std::ios::binary);
			if (!mapFile) throw std::runtime_error("mapping file missing: " + name);
			std::string row;
			std::uint64_t rowCount = 0;
			while (std::getline(mapFile, row))
			{
				const std::vector<std::string> fields = Split(row, '\t');
				if (fields.size() != 5) throw std::runtime_error("malformed mapping row: " + name);
				SMapRecord record;
				record.dwLegacyRecordId = static_cast<DWORD>(std::stoul(fields[0]));
				record.stLegacyHex = fields[1];
				const std::vector<unsigned char> canonical = Unhex(fields[2]);
				record.stCanonical.assign(reinterpret_cast<const char*>(canonical.data()), canonical.size());
				record.stSha256 = fields[3];
				record.qwLogicalSize = std::stoull(fields[4]);
				record.metadata = mount->archive->GetMetadata(record.stCanonical);
				if (record.metadata.payload.logicalSize != record.qwLogicalSize)
					throw std::runtime_error("mapping logical size mismatch: " + name);
				std::ostringstream key;
				key << record.dwLegacyRecordId << ':' << record.stLegacyHex;
				if (!mount->records.insert(std::make_pair(key.str(), record)).second)
					throw std::runtime_error("duplicate legacy mapping key: " + name);
				mount->uniquePaths.insert(record.stCanonical);
				mount->pathRecordIds[record.stLegacyHex].insert(record.dwLegacyRecordId);
				++rowCount;
			}
			if (rowCount != info.fileCount) throw std::runtime_error("mapping count differs from VFS file count: " + name);
			auto expectedCount = expectedRecordCounts.find(name);
			if (expectedCount != expectedRecordCounts.end() && expectedCount->second != rowCount)
				throw std::runtime_error("configured record count differs from mapping count: " + name);
			WriteStartupStatus("mount_validated", name.c_str());
			validatedRecords += rowCount;
			metadataBytes += mount->records.size() * sizeof(SMapRecord);
			if (!mounts.insert(std::make_pair(mount->pack, std::move(mount))).second)
				throw std::runtime_error("same CEterPack object selected for multiple pilot mounts");
		}
		startupUs = static_cast<std::uint64_t>(QpcToUs(QpcNow() - startupStart));
		mountedArchiveCount = mounts.size();
		openArchiveHandlesCurrent = mountedArchiveCount;
		for (const auto& mount : mounts)
			uniqueCoveredPathCount += mount.second->uniquePaths.size();
		effectiveMode = requestedMode;
		active = true;
		return true;
	}

	void WriteProfile(bool callbackRemoved)
	{
		const std::string path = runDirectory + "\\vfs_runtime_profile.txt";
		std::ofstream out(path.c_str(), std::ios::binary | std::ios::trunc);
		if (!out) return;
		PROCESS_MEMORY_COUNTERS_EX memory = {};
		memory.cb = sizeof(memory);
		const bool memoryAvailable = GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&memory), sizeof(memory)) != FALSE;
		out << "run_id=" << runId << "\n";
		out << "executable_path=" << executablePath << "\n";
		out << "pid=" << GetCurrentProcessId() << "\n";
		out << "build_id=" << buildId << "\n";
		out << "startup_timestamp=" << startupTimestamp << "\n";
		out << "shutdown_timestamp=" << shutdownTimestamp << "\n";
		out << "requested_mode=" << requestedMode << "\n";
		out << "effective_mode=" << effectiveMode << "\n";
		out << "callback_registered=" << (callbackWasRegistered ? "true" : "false") << "\n";
		out << "callback_registered_current=" << (callbackRegistered ? "true" : "false") << "\n";
		out << "callback_removed=" << (callbackRemoved ? "true" : "false") << "\n";
		out << "shutdown_state=CLOSED\n";
		out << "mounted_archives=" << mountedArchiveCount << "\nvalidated_records=" << validatedRecords << "\n";
		out << "startup_validation_us=" << startupUs << "\nmetadata_bytes=" << metadataBytes << "\n";
		out << "vfs_metadata_bytes=" << metadataBytes << "\nvfs_metadata_bytes_status=map_and_record_estimate\n";
		out << "process_working_set_bytes=" << (memoryAvailable ? memory.WorkingSetSize : 0) << "\n";
		out << "process_private_bytes=" << (memoryAvailable ? memory.PrivateUsage : 0) << "\n";
		out << "process_memory_sample=shutdown\n";
		out << "process_memory_status=" << (memoryAvailable ? "shutdown_snapshot_partial_process_total" : "NOT_AVAILABLE") << "\n";
		out << "peak_working_set_bytes=NOT_AVAILABLE\npeak_working_set_status=NOT_SAMPLED\n";
#define VFS_PROFILE(name, field) out << name "=" << InterlockedCompareExchange64(&counters.field, 0, 0) << "\n"
		VFS_PROFILE("legacy_reads", legacyReads); VFS_PROFILE("vfs_reads", vfsReads); VFS_PROFILE("vfs_bytes", vfsBytes);
		VFS_PROFILE("covered_requests", coveredRequests); VFS_PROFILE("shadow_matches", shadowMatches);
		VFS_PROFILE("source_mismatches", sourceMismatches); VFS_PROFILE("payload_mismatches", payloadMismatches);
		VFS_PROFILE("legacy_bypasses", legacyBypasses); VFS_PROFILE("vfs_rejected_requests", rejectedRequests);
		VFS_PROFILE("vfs_errors", vfsErrors); VFS_PROFILE("vfs_payload_errors", payloadErrors);
		VFS_PROFILE("lookup_us", lookupUs); VFS_PROFILE("read_us", readUs); VFS_PROFILE("copy_us", copyUs);
		VFS_PROFILE("copy_bytes", copyBytes); VFS_PROFILE("stored_bytes_read", storedBytesRead);
		VFS_PROFILE("raw_reads", rawReads); VFS_PROFILE("lz4_reads", lz4Reads); VFS_PROFILE("zstd_reads", zstdReads);
		VFS_PROFILE("vfs_payload_reads_successful", successfulPayloadReads);
		VFS_PROFILE("pilot_resources_delivered", pilotResourcesDelivered);
		VFS_PROFILE("pilot_delivery_errors", pilotDeliveryErrors);
		VFS_PROFILE("shadow_comparisons_completed", shadowComparisonsCompleted);
		VFS_PROFILE("shadow_mismatches", shadowMismatches);
		VFS_PROFILE("active_decoded_bytes", activeDecodedBytes); VFS_PROFILE("peak_decoded_bytes", peakDecodedBytes);
		VFS_PROFILE("temporary_buffer_bytes", temporaryBufferBytes); VFS_PROFILE("peak_temporary_buffer_bytes", peakTemporaryBufferBytes);
#undef VFS_PROFILE
		out << "vfs_decode_us=NOT_AVAILABLE\nvfs_checksum_us=NOT_AVAILABLE\n";
		out << "vfs_read_time_semantics=ArchiveReader_ReadPayload_total_including_decode_and_integrity\n";
		out << "external_codec_allocation_status=NOT_AVAILABLE\n";
		out << "vfs_active_decoded_bytes=" << InterlockedCompareExchange64(&counters.activeDecodedBytes, 0, 0) << "\n";
		out << "vfs_peak_decoded_bytes=" << InterlockedCompareExchange64(&counters.peakDecodedBytes, 0, 0) << "\n";
		out << "vfs_temporary_buffer_bytes=NOT_AVAILABLE\nvfs_peak_temporary_buffer_bytes=NOT_AVAILABLE\n";
		out << "vfs_temporary_buffer_status=ArchiveReader_temporary_allocations_not_exposed\n";
		unsigned long allocations = 0, transfers = 0, releases = 0;
		VfsGetCMappedFileOwnershipCounters(&allocations, &transfers, &releases);
		out << "owned_buffer_allocations=" << allocations << "\nowned_buffer_releases=" << releases << "\n";
		out << "outstanding_owned_buffers=" << (allocations >= releases ? allocations - releases : 0) << "\n";
		out << "owned_buffer_transfers=" << transfers << "\n";
		out << "open_archive_handles_current=" << openArchiveHandlesCurrent << "\n";
		out << "vfs_open_archive_handles=" << openArchiveHandlesCurrent << "\n";
		out << "vfs_open_archive_handles_peak=" << mountedArchiveCount << "\n";
		out << "unique_covered_paths=" << uniqueCoveredPathCount << "\n";
		out << "vfs_read_calls=" << InterlockedCompareExchange64(&counters.vfsReads, 0, 0) << "\n";
		out << "vfs_logical_bytes_returned=" << InterlockedCompareExchange64(&counters.pilotLogicalBytes, 0, 0) << "\n";
		out << "vfs_stored_bytes_read=" << InterlockedCompareExchange64(&counters.storedBytesRead, 0, 0) << "\n";
		out << "vfs_logical_bytes_read=" << InterlockedCompareExchange64(&counters.vfsBytes, 0, 0) << "\n";
		out << "vfs_raw_reads=" << InterlockedCompareExchange64(&counters.rawReads, 0, 0) << "\n";
		out << "vfs_lz4_reads=" << InterlockedCompareExchange64(&counters.lz4Reads, 0, 0) << "\n";
		out << "vfs_zstd_reads=" << InterlockedCompareExchange64(&counters.zstdReads, 0, 0) << "\n";
		out << "vfs_owned_copy_bytes=" << InterlockedCompareExchange64(&counters.copyBytes, 0, 0) << "\n";
		out << "vfs_owned_copy_us=" << InterlockedCompareExchange64(&counters.copyUs, 0, 0) << "\n";
		out << "vfs_decode_checksum_time_status=combined_in_read_us\n";
		out << "vfs_selected_source=" << (InterlockedCompareExchange64(&counters.vfsReads, 0, 0) ?
			(requestedMode == "PILOT" ? "vfs_for_covered_sources" : "legacy_return_vfs_shadow_validation") : "legacy_only_or_no_runtime_reads") << "\n";
		out << "legacy_bypasses_uncovered_source=" << InterlockedCompareExchange64(&counters.legacyBypassUncoveredSource, 0, 0) << "\n";
		out << "legacy_bypasses_missing_mapping=" << InterlockedCompareExchange64(&counters.legacyBypassMissingMapping, 0, 0) << "\n";
		out << "legacy_bypasses_record_mismatch=" << InterlockedCompareExchange64(&counters.legacyBypassRecordMismatch, 0, 0) << "\n";
		out << "source_generation_mismatches=" << InterlockedCompareExchange64(&counters.sourceGenerationMismatches, 0, 0) << "\n";
		out << "invalid_selected_inputs=" << InterlockedCompareExchange64(&counters.invalidSelectedInputs, 0, 0) << "\n";
		LONG64 waitTicks = 0, holdTicks = 0;
		VfsGetFinderLockTicks(&waitTicks, &holdTicks);
		out << "vfs_lock_wait_us=" << QpcToUs(waitTicks) << "\n";
		out << "vfs_lock_hold_us=" << QpcToUs(holdTicks) << "\n";
		unsigned long getFromFile = 0, access = 0, metadata = 0, denied = 0, cacheHits = 0, cacheBypasses = 0;
		VfsGetFilesystemProbeCounters(&getFromFile, &access, &metadata, &denied, &cacheHits, &cacheBypasses);
		out << "legacy_bypasses_crc_cache_hit=" << cacheHits << "\n";
		out << "legacy_crc_cache_bypasses_source_aware=" << cacheBypasses << "\n";
		out << "denied_loose_fallback=" << denied << "\n";
		for (const auto& pair : mounts)
		{
			SMount& mount = *pair.second;
			out << "mount." << mount.name << ".runtime_requests=" << InterlockedCompareExchange64(&mount.runtimeRequests, 0, 0) << "\n";
			out << "mount." << mount.name << ".successful_payload_reads=" << InterlockedCompareExchange64(&mount.successfulPayloadReads, 0, 0) << "\n";
			out << "mount." << mount.name << ".successful_deliveries=" << InterlockedCompareExchange64(&mount.successfulDeliveries, 0, 0) << "\n";
			out << "mount." << mount.name << ".logical_bytes=" << InterlockedCompareExchange64(&mount.logicalBytes, 0, 0) << "\n";
			out << "mount." << mount.name << ".stored_bytes=" << InterlockedCompareExchange64(&mount.storedBytes, 0, 0) << "\n";
			out << "mount." << mount.name << ".delivery_errors=" << InterlockedCompareExchange64(&mount.deliveryErrors, 0, 0) << "\n";
		}
		out << "filesystem_probe_counters_status=diagnostic_cumulative\n";
		out << "runtime_resource_reads_exclude_startup_validation=true\n";
	}
};

CVfsRuntimeBackend::CVfsRuntimeBackend() : m_pkImpl(new SImpl)
{
}

CVfsRuntimeBackend::~CVfsRuntimeBackend()
{
	Shutdown();
}

void CVfsRuntimeBackend::SetRunId(const char* c_szRunId)
{
	if (!m_pkImpl || m_pkImpl->active || m_pkImpl->shuttingDown || !c_szRunId || !*c_szRunId)
		return;
	m_pkImpl->runId = c_szRunId;
}

bool CVfsRuntimeBackend::Initialize(CEterPackManager& packManager)
{
	if (!m_pkImpl || m_pkImpl->active)
		return false;
	try
	{
		m_pkImpl->runtimeDirectory = ExeDirectory() + "\\vfs_runtime";
		m_pkImpl->executablePath = ModulePath();
		m_pkImpl->buildId = "VFS_RUNTIME_BUILD_ID_UNAVAILABLE";
		try
		{
			m_pkImpl->buildId = Sha256File(m_pkImpl->executablePath);
		}
		catch (...)
		{
		}
		m_pkImpl->startupTimestamp = TimestampNow();
		if (m_pkImpl->runId.empty())
		{
			std::ostringstream runIdStream;
			runIdStream << "run_" << GetCurrentProcessId() << "_" << QpcNow();
			m_pkImpl->runId = runIdStream.str();
		}
		m_pkImpl->runDirectory = m_pkImpl->runtimeDirectory + "\\runs\\" + m_pkImpl->runId;
		CreateDirectoryA(m_pkImpl->runtimeDirectory.c_str(), NULL);
		CreateDirectoryA((m_pkImpl->runtimeDirectory + "\\runs").c_str(), NULL);
		const DWORD dwAlreadyExists = 183L;
		if (!CreateDirectoryA(m_pkImpl->runDirectory.c_str(), NULL) && ::GetLastError() != dwAlreadyExists)
			throw std::runtime_error("cannot create VFS runtime run directory");
		VfsResetFilesystemProbeCounters();
		m_pkImpl->WriteStartupStatus("bootstrap_begin", "VfsRuntimeBackend::Initialize");
	}
	catch (const std::exception& error)
	{
		m_pkImpl->effectiveMode = "INACTIVE_ERROR";
		m_pkImpl->lastError = error.what();
		return false;
	}
	catch (...)
	{
		m_pkImpl->effectiveMode = "INACTIVE_ERROR";
		m_pkImpl->lastError = "cannot resolve executable directory for VFS runtime status";
		return false;
	}
	m_pkImpl->manager = &packManager;
	try
	{
		if (!m_pkImpl->LoadConfig(packManager))
		{
			m_pkImpl->WriteStartupStatus("initialization_inactive", "runtime mode is not compiled in");
			return false;
		}
		packManager.SetVfsSelectedReadCallback(SImpl::SelectedRead, SImpl::ReadComplete, m_pkImpl.get());
		m_pkImpl->callbackRegistered = true;
		m_pkImpl->callbackWasRegistered = true;
		m_pkImpl->WriteStartupStatus("callback_registered", m_pkImpl->requestedMode.c_str());
		m_pkImpl->WriteStartupStatus("initialization_complete", m_pkImpl->effectiveMode.c_str());
		return true;
	}
	catch (const std::exception& error)
	{
		m_pkImpl->effectiveMode = "INACTIVE_ERROR";
		m_pkImpl->lastError = error.what();
		m_pkImpl->WriteStartupStatus("initialization_error", m_pkImpl->lastError.c_str());
		if (m_pkImpl->callbackRegistered && m_pkImpl->manager)
		{
			m_pkImpl->manager->SetVfsSelectedReadCallback(NULL, NULL, NULL);
			m_pkImpl->callbackRegistered = false;
		}
		m_pkImpl->mounts.clear();
		return false;
	}
	catch (...)
	{
		m_pkImpl->effectiveMode = "INACTIVE_ERROR";
		m_pkImpl->lastError = "unknown VFS runtime initialization failure";
		m_pkImpl->WriteStartupStatus("initialization_error", m_pkImpl->lastError.c_str());
		if (m_pkImpl->callbackRegistered && m_pkImpl->manager)
		{
			m_pkImpl->manager->SetVfsSelectedReadCallback(NULL, NULL, NULL);
			m_pkImpl->callbackRegistered = false;
		}
		m_pkImpl->mounts.clear();
		return false;
	}
}

void CVfsRuntimeBackend::Shutdown()
{
	if (!m_pkImpl || m_pkImpl->shuttingDown)
		return;
	bool removed = false;
	if (m_pkImpl->callbackRegistered && m_pkImpl->manager)
	{
		m_pkImpl->manager->SetVfsSelectedReadCallback(NULL, NULL, NULL);
		m_pkImpl->callbackRegistered = false;
		removed = true;
	}
	m_pkImpl->shuttingDown = true;
	for (auto& pair : m_pkImpl->mounts)
		pair.second->archive->Close();
	m_pkImpl->openArchiveHandlesCurrent = 0;
	m_pkImpl->shutdownTimestamp = TimestampNow();
	if (!m_pkImpl->runDirectory.empty()) m_pkImpl->WriteProfile(removed);
	m_pkImpl->mounts.clear();
	m_pkImpl->active = false;
	m_pkImpl->effectiveMode = "CLOSED";
}

const char* CVfsRuntimeBackend::GetEffectiveMode() const
{
	return m_pkImpl ? m_pkImpl->effectiveMode.c_str() : "INACTIVE";
}

const char* CVfsRuntimeBackend::GetLastError() const
{
	return m_pkImpl ? m_pkImpl->lastError.c_str() : "backend unavailable";
}

bool CVfsRuntimeBackend::IsActive() const
{
	return m_pkImpl && m_pkImpl->active && m_pkImpl->callbackRegistered;
}

#if defined(ENABLE_VFS_RUNTIME_TEST_SEAM)
void CVfsRuntimeBackend::SetTestFault(ETestFault eFault)
{
	if (!m_pkImpl || !m_pkImpl->active || m_pkImpl->shuttingDown)
		return;
	m_pkImpl->testFault = eFault;
}
#endif

#endif
