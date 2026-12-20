#include "log.hpp"

#include <Windows.h>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <mutex>

#include "paths.hpp"

namespace {
	std::mutex g_logMutex;

	std::filesystem::path LogFilePath() {
		static const std::filesystem::path path = []() -> std::filesystem::path {
			if (!ravex::EnsureDataDirs())
				return {};
			return ravex::LogFile();
		}();
		return path;
	}
}

void LogRave(const std::string& msg) {
	const std::filesystem::path path = LogFilePath();
	if (path.empty())
		return;

	SYSTEMTIME st{};
	GetLocalTime(&st);

	char timeBuf[32]{};
	std::snprintf(timeBuf, sizeof(timeBuf), "%04u-%02u-%02u %02u:%02u:%02u",
		st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);

	std::lock_guard<std::mutex> lock(g_logMutex);
	std::ofstream log(path, std::ios::app);
	if (log)
		log << "[RAVE] " << timeBuf << " " << msg << "\n";
}
