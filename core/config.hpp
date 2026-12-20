#pragma once
#include <filesystem>
#include <string>
#include <vector>
#include <chrono>

class Config {
public:
	std::filesystem::path configDir;
	std::filesystem::path offsetsDir;
	std::filesystem::path configsDir;
	std::vector<std::string> configFiles;

	bool initialize();
	void refresh();
	bool saveConfig(const std::string& baseName);
	bool loadConfig(const std::string& fileName);
	bool deleteConfig(const std::string& fileName);


	void markDirty();
	void tickAutoSave();
	bool isDirty() const { return g_dirty; }
	const std::filesystem::path& lastConfigPath() const { return g_lastConfigPath; }

private:
	static inline bool g_dirty = false;
	static inline std::chrono::steady_clock::time_point g_dirtyTime{};
	static inline std::filesystem::path g_lastConfigPath{};
};

inline Config config;
