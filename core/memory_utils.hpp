#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <Windows.h>
#include <TlHelp32.h>
#include <Psapi.h>

#include <cstdint>
#include <cstddef>

class Memory
{
public:
	std::uintptr_t processId = 0;
	void* processHandle = nullptr;

	Memory() = default;
	~Memory() { detach(); }

	Memory(const Memory&) = delete;
	Memory& operator=(const Memory&) = delete;

	void detach() noexcept {
		if (processHandle != nullptr && ownsHandle)
			::CloseHandle(processHandle);
		processHandle = nullptr;
		ownsHandle = false;
		processId = 0;
	}



	bool attachProcessId(DWORD pid) noexcept {
		detach();
		if (pid == 0)
			return false;

		processId = pid;
		if (pid == ::GetCurrentProcessId()) {
			processHandle = ::GetCurrentProcess();
			ownsHandle = false;
			return true;
		}

		processHandle = ::OpenProcess(
			PROCESS_VM_READ | PROCESS_VM_OPERATION | PROCESS_QUERY_INFORMATION,
			FALSE, pid);
		if (processHandle == nullptr) {

			processHandle = ::OpenProcess(
				PROCESS_VM_READ | PROCESS_QUERY_INFORMATION,
				FALSE, pid);
		}
		ownsHandle = processHandle != nullptr;
		if (!ownsHandle) {
			processId = 0;
			return false;
		}
		return true;
	}



	bool attachProcess(const wchar_t* processName) noexcept {
		detach();

		HANDLE snapshot = ::CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
		if (snapshot == INVALID_HANDLE_VALUE)
			return false;

		PROCESSENTRY32W entry{};
		entry.dwSize = sizeof(entry);

		DWORD selfPid = 0;
		DWORD candidatePid = 0;
		if (::Process32FirstW(snapshot, &entry)) {
			do {
				if (_wcsicmp(entry.szExeFile, processName) != 0)
					continue;
				if (entry.th32ProcessID == ::GetCurrentProcessId()) {
					selfPid = entry.th32ProcessID;
					break;
				}
				if (candidatePid == 0)
					candidatePid = entry.th32ProcessID;
			} while (::Process32NextW(snapshot, &entry));
		}

		::CloseHandle(snapshot);

		return attachProcessId(selfPid != 0 ? selfPid : candidatePid);
	}

	bool attached() const noexcept {
		return processHandle != nullptr && processId != 0;
	}

	std::uintptr_t GetModuleAddress(const wchar_t* moduleName) const noexcept {
		if (!attached() || moduleName == nullptr) {
			LogRave("GetModuleAddress: not attached or null name");
			return 0;
		}

		const bool inProcess = processId == ::GetCurrentProcessId();
		LogRave(std::string("GetModuleAddress inProcess=") + std::to_string(inProcess ? 1 : 0));


		if (inProcess) {
			const HMODULE module = ::GetModuleHandleW(moduleName);
			if (module != nullptr) {
				LogRave("GetModuleHandleW found module");
				return reinterpret_cast<std::uintptr_t>(module);
			}
			LogRave("GetModuleHandleW failed for module");
		}


		HANDLE snapshot = ::CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, static_cast<DWORD>(processId));
		if (snapshot != INVALID_HANDLE_VALUE) {
			MODULEENTRY32W entry{};
			entry.dwSize = sizeof(entry);

			std::uintptr_t result = 0;
			std::uintptr_t fallback = 0;
			int moduleCount = 0;
			if (::Module32FirstW(snapshot, &entry)) {
				do {
					moduleCount++;
					if (_wcsicmp(entry.szModule, moduleName) == 0) {
						result = reinterpret_cast<std::uintptr_t>(entry.modBaseAddr);
						LogRave("Toolhelp exact match found");
						break;
					}
					if (fallback == 0 && wcsstr(entry.szModule, L"client") != nullptr) {
						fallback = reinterpret_cast<std::uintptr_t>(entry.modBaseAddr);
						LogRave("Toolhelp client fallback found");
					}
				} while (::Module32NextW(snapshot, &entry));
			}
			LogRave(std::string("Toolhelp scanned ") + std::to_string(moduleCount) + " modules");

			::CloseHandle(snapshot);
			if (result != 0)
				return result;
			if (fallback != 0)
				return fallback;
		}
		else {
			LogRave(std::string("CreateToolhelp32Snapshot failed err=") + std::to_string(GetLastError()));
		}


		HMODULE modules[1024]{};
		DWORD needed = 0;
		if (::EnumProcessModulesEx(processHandle, modules, sizeof(modules), &needed, LIST_MODULES_ALL)) {
			const DWORD count = needed / sizeof(HMODULE);
			std::uintptr_t fallback = 0;
			for (DWORD i = 0; i < count && i < 1024; ++i) {
				wchar_t name[MAX_PATH]{};
				if (::GetModuleBaseNameW(processHandle, modules[i], name, MAX_PATH) == 0)
					continue;
				if (_wcsicmp(name, moduleName) == 0) {
					LogRave("EnumProcessModules exact match found");
					return reinterpret_cast<std::uintptr_t>(modules[i]);
				}
				if (fallback == 0 && wcsstr(name, L"client") != nullptr) {
					fallback = reinterpret_cast<std::uintptr_t>(modules[i]);
					LogRave("EnumProcessModules client fallback found");
				}
			}
			if (fallback != 0)
				return fallback;
		}
		else {
			LogRave(std::string("EnumProcessModulesEx failed err=") + std::to_string(GetLastError()));
		}

		LogRave("GetModuleAddress: NOT FOUND module");
		return 0;
	}

	bool ReadRaw(const std::uintptr_t address, void* buffer, std::size_t size) const noexcept {
		if (processHandle == nullptr || address == 0 || buffer == nullptr || size == 0)
			return false;
		SIZE_T bytesRead = 0;
		return ::ReadProcessMemory(processHandle, reinterpret_cast<const void*>(address), buffer, size, &bytesRead) != FALSE
			&& bytesRead == size;
	}

	template <typename T>
	T Read(const std::uintptr_t address) const noexcept {
		T value{};
		ReadRaw(address, &value, sizeof(T));
		return value;
	}

	template <typename T>
	bool TryRead(const std::uintptr_t address, T& out) const noexcept {
		out = T{};
		return ReadRaw(address, &out, sizeof(T));
	}

	template <typename T>
	bool Write(const std::uintptr_t address, const T& value) const noexcept {
		if (processHandle == nullptr || address == 0)
			return false;
		SIZE_T bytesWritten = 0;
		return ::WriteProcessMemory(processHandle, reinterpret_cast<void*>(address), &value, sizeof(T), &bytesWritten) != FALSE
			&& bytesWritten == sizeof(T);
	}

private:
	bool ownsHandle = false;
};

inline Memory mem;
