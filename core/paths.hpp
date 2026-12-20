#pragma once







#include <Windows.h>
#include <ShlObj.h>
#include <KnownFolders.h>

#include <filesystem>
#include <system_error>

namespace ravex {
	inline std::filesystem::path UserProfileDir() {
		wchar_t buffer[MAX_PATH]{};
		const DWORD length = GetEnvironmentVariableW(L"USERPROFILE", buffer, MAX_PATH);
		if (length > 0 && length < MAX_PATH)
			return std::filesystem::path(buffer);

		PWSTR wide = nullptr;
		std::filesystem::path result;
		if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Profile, 0, nullptr, &wide)) && wide != nullptr)
			result = wide;
		if (wide != nullptr)
			CoTaskMemFree(wide);
		return result;
	}

	inline std::filesystem::path DocumentsDir() {
		PWSTR wide = nullptr;
		std::filesystem::path result;
		if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Documents, 0, nullptr, &wide)) && wide != nullptr)
			result = wide;
		if (wide != nullptr)
			CoTaskMemFree(wide);
		return result;
	}

	inline std::filesystem::path LocalAppDataDir() {
		wchar_t buffer[MAX_PATH]{};
		const DWORD length = GetEnvironmentVariableW(L"LOCALAPPDATA", buffer, MAX_PATH);
		if (length > 0 && length < MAX_PATH)
			return std::filesystem::path(buffer);

		PWSTR wide = nullptr;
		std::filesystem::path result;
		if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &wide)) && wide != nullptr)
			result = wide;
		if (wide != nullptr)
			CoTaskMemFree(wide);
		return result;
	}

	inline std::filesystem::path DataDir() {
		const std::filesystem::path localAppData = LocalAppDataDir();
		if (!localAppData.empty())
			return localAppData / L"RaveX" / L"Data";

		const std::filesystem::path profile = UserProfileDir();
		if (profile.empty())
			return {};
		return profile / L"AppData" / L"Local" / L"RaveX" / L"Data";
	}

	inline std::filesystem::path ConfigsDir() {
		const std::filesystem::path base = DataDir();
		return base.empty() ? base : base / L"Configs";
	}

	inline std::filesystem::path OffsetsDir() {
		const std::filesystem::path base = DataDir();
		return base.empty() ? base : base / L"Offsets";
	}

	inline std::filesystem::path IconsDir() {
		const std::filesystem::path base = DataDir();
		return base.empty() ? base : base / L"Icons";
	}

	inline std::filesystem::path LogFile() {
		const std::filesystem::path base = DataDir();
		return base.empty() ? base : base / L"ravex_debug.log";
	}

	inline std::filesystem::path LegacyRaveXDir() {
		const std::filesystem::path documents = DocumentsDir();
		return documents.empty() ? documents : documents / L"RaveX";
	}

	inline std::filesystem::path LegacyVirelessDir() {
		const std::filesystem::path documents = DocumentsDir();
		return documents.empty() ? documents : documents / L"Vireless";
	}

	inline bool EnsureDataDirs() {
		const std::filesystem::path base = DataDir();
		if (base.empty())
			return false;
		std::error_code ec;
		std::filesystem::create_directories(base, ec);
		if (ec)
			return false;
		std::filesystem::create_directories(base / L"Configs", ec);
		std::filesystem::create_directories(base / L"Offsets", ec);
		std::filesystem::create_directories(base / L"Icons", ec);
		return !ec;
	}
}
