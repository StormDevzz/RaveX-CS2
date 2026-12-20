#include "config.hpp"

#include <Windows.h>

#include <algorithm>
#include <filesystem>
#include <format>
#include <fstream>
#include <system_error>

#include "json.hpp"
#include "log.hpp"
#include "options.hpp"
#include "paths.hpp"

using json = nlohmann::json;

namespace {
	template <typename T>
	T ReadJson(const json& obj, const char* key, const T& fallback) {
		if (!obj.is_object())
			return fallback;
		const auto it = obj.find(key);
		if (it == obj.end() || it->is_null())
			return fallback;
		try {
			return it->get<T>();
		}
		catch (...) {
			return fallback;
		}
	}

	json Vec4ToJson(const ImVec4& color) {
		return json{ {"r", color.x}, {"g", color.y}, {"b", color.z}, {"a", color.w} };
	}

	ImVec4 JsonToVec4(const json& obj, const char* key, const ImVec4& fallback) {
		if (!obj.is_object())
			return fallback;
		const auto it = obj.find(key);
		if (it == obj.end() || !it->is_object())
			return fallback;
		try {
			return ImVec4(
				it->at("r").get<float>(),
				it->at("g").get<float>(),
				it->at("b").get<float>(),
				it->at("a").get<float>());
		}
		catch (...) {
			return fallback;
		}
	}

	std::string SanitizeFileName(std::string name) {
		if (name.empty())
			name = "config";
		for (char& ch : name) {
			const unsigned char c = static_cast<unsigned char>(ch);
			if (c < 32 || ch == '<' || ch == '>' || ch == ':' || ch == '"' || ch == '/' || ch == '\\' || ch == '|' || ch == '?' || ch == '*')
				ch = '_';
		}
		if (name.size() > 64)
			name.resize(64);
		return name;
	}
}

bool Config::initialize() {

	configDir = ravex::DataDir();
	if (configDir.empty()) {
		LogRave("config: cannot resolve user profile folder");
		return false;
	}
	offsetsDir = configDir / L"Offsets";
	configsDir = configDir / L"Configs";
	const std::filesystem::path iconsDir = configDir / L"Icons";

	std::error_code ec;
	std::filesystem::create_directories(configDir, ec);
	if (ec) {
		LogRave("config: cannot create data directory: " + ec.message());
		return false;
	}
	std::filesystem::create_directories(configsDir, ec);
	if (ec) {
		LogRave("config: cannot create config directory: " + ec.message());
		return false;
	}
	std::filesystem::create_directories(offsetsDir, ec);
	std::filesystem::create_directories(iconsDir, ec);


	auto migrateFiles = [](const std::filesystem::path& oldDir, const std::filesystem::path& newDir, const char* label) {
		if (oldDir.empty())
			return;
		std::error_code iterEc;
		if (!std::filesystem::is_directory(oldDir, iterEc))
			return;
		int copied = 0;
		for (const auto& entry : std::filesystem::directory_iterator(oldDir, iterEc)) {
			if (iterEc)
				break;
			std::error_code entryEc;
			if (!entry.is_regular_file(entryEc))
				continue;
			const std::filesystem::path dest = newDir / entry.path().filename();
			if (std::filesystem::exists(dest, entryEc))
				continue;
			std::error_code copyEc;
			if (std::filesystem::copy_file(entry.path(), dest, std::filesystem::copy_options::skip_existing, copyEc) && !copyEc)
				++copied;
		}
		if (copied > 0)
			LogRave(std::format("config: migrated {} file(s) from old {} folder", copied, label));
	};
	const std::filesystem::path legacyRaveX = ravex::LegacyRaveXDir();
	const std::filesystem::path legacyVireless = ravex::LegacyVirelessDir();
	if (!legacyRaveX.empty()) {
		migrateFiles(legacyRaveX / L"Configs", configsDir, "Documents\\RaveX\\Configs");
		migrateFiles(legacyRaveX / L"Offsets", offsetsDir, "Documents\\RaveX\\Offsets");
	}
	if (!legacyVireless.empty())
		migrateFiles(legacyVireless / L"Offsets", offsetsDir, "Documents\\Vireless\\Offsets");


	const std::filesystem::path iconsReadme = iconsDir / L"README.txt";
	if (!std::filesystem::exists(iconsReadme, ec)) {
		std::ofstream readme(iconsReadme, std::ios::binary | std::ios::trunc);
		if (readme.is_open()) {
			readme << "RaveX custom tab icons\r\n"
				"========================\r\n\r\n"
				"Place PNG files (64x64 or 128x128, transparent background) into this folder:\r\n"
				"  combat.png\r\n"
				"  render.png\r\n"
				"  hud.png\r\n"
				"  movement.png\r\n"
				"  misc.png\r\n"
				"  config.png\r\n\r\n"
				"If a file is missing, the built-in FontAwesome icon is used.\r\n";
		}
	}

	LogRave(std::format("config: data dir = {}", configDir.string()));

	refresh();


	if (menu::bAutoSaveConfig && !menu::lastConfigName.empty()) {
		if (loadConfig(menu::lastConfigName)) {
			LogRave("config: auto-loaded last config: " + menu::lastConfigName);
		}
	}

	return true;
}

void Config::refresh() {
	configFiles.clear();

	std::error_code ec;
	if (!std::filesystem::is_directory(configsDir, ec))
		return;

	for (const auto& entry : std::filesystem::directory_iterator(configsDir, ec)) {
		if (ec)
			break;
		if (entry.is_regular_file(ec) && entry.path().extension() == L".json")
			configFiles.push_back(entry.path().filename().string());
	}

	std::sort(configFiles.begin(), configFiles.end());
}

bool Config::saveConfig(const std::string& baseName) {
	const std::string name = SanitizeFileName(baseName);

	json root;
	root["name"] = "RaveX";
	root["version"] = "7";
	root["menu"] = {
		{"Theme-light", menu::bLightTheme},
		{"Aim", menu::bEnableAim},
		{"Aim-button", options::aimButton},
		{"Aiming-type", options::aimingType},
		{"FOV", menu::bFOV},
		{"Radius-fov", options::radiusFOV},
		{"Smoothness", options::smoothness},
		{"Triggerbot", menu::bEnableTriggerbot},
		{"Triggerbot-delay", options::triggerbotDelay},
		{"HitMark", menu::bEnableHitMark},
		{"Esp", menu::bEnableESP},
		{"Esp-team", menu::espTeamMode},
		{"Tracers", menu::bEnableTracers},
		{"Tracer-team", menu::tracerTeamMode},
		{"Shot-line", menu::bEnableShotLine},
		{"No-flash", menu::bEnableNoFlash},
		{"No-smoke", menu::bEnableNoSmoke},
		{"2D-box", menu::bEnableBox2D},
		{"2D-box-lines", menu::bEnableBox2DLines},
		{"2D-box-fill", menu::bEnableBox2DFill},
		{"2d-box-rounding", options::box2DRounding},
		{"3D-box", menu::bEnableBox3D},
		{"3D-box-anim", menu::bEnableBox3DAnim},
		{"Snaplines", menu::bEnableLines},
		{"Skeleton", menu::bEnableSkeleton},
		{"Health", menu::bEnableHealth},
		{"Name", menu::bEnableName},
		{"Direction", menu::bEnableDirection},

		{"Chams", menu::bEnableChams},
		{"Chams-style", menu::chamsStyle},
		{"Chams-players", menu::chamsPlayersMode},
		{"Chams-weapons", menu::bChamsWeapons},
		{"Chams-bomb", menu::bChamsBomb},

		{"HandFov", menu::bEnableHandFov},
		{"HandFov-value", options::handFov},
		{"HandFov-offset-x", options::handOffsetX},
		{"HandFov-offset-y", options::handOffsetY},
		{"HandFov-offset-z", options::handOffsetZ},

		{"FreeLook", menu::bEnableFreeLook},
		{"FreeLook-distance", options::freeLookDistance},
		{"FreeLook-yaw", options::freeLookYaw},
		{"FreeLook-pitch", options::freeLookPitch},
		{"Decals", menu::bEnableDecals},
		{"Fire-effects", menu::bEnableFireEffects},
		{"Explosion-effects", menu::bEnableExplosionEffects},
		{"Ragdoll-effects", menu::bEnableRagdollEffects},
		{"BHop", menu::bEnableBHop},
		{"Strafe", menu::bEnableStrafe},
		{"AutoTwerk", menu::bEnableAutoTwerk},
		{"Crouch-key", menu::crouchKey},
		{"Misc-module", menu::bEnableMiscModule},
		{"Session-timer", menu::bEnableSessionTimer},
		{"Toggle-button", menu::bToggleButton},
		{"End-button", menu::bEndButton},

		{"Aimbot-visible-check", menu::bAimbotVisibleCheck},
		{"Aimbot-target-lock", menu::bAimbotTargetLock},
		{"Aimbot-bone-priority", options::aimBonePriority},
		{"Aimbot-deadzone", options::aimDeadzone},
		{"Aimbot-max-distance", options::aimMaxDistance},
		{"Aimbot-hit-chance", options::aimHitChance},
		{"Aimbot-dynamic-fov", menu::aimDynamicFOV},
		{"Aimbot-min-fov-distance", options::aimMinFOVDistance},
		{"Aimbot-max-fov-distance", options::aimMaxFOVDistance},
		{"Instant-kill", menu::bInstantKill},

		{"AntiAim", menu::bEnableAntiAim},
		{"AntiAim-yaw-speed", options::antiAimYawSpeed},
		{"AntiAim-pitch-offset", options::antiAimPitchOffset},

		{"AutoKnife", menu::bEnableAutoKnife},
		{"AutoKnife-distance", options::autoKnifeDistance},

		{"NoSky", menu::bEnableNoSky},
		{"NoFog", menu::bEnableNoFog},
		{"NoShadows", menu::bEnableNoShadows},
		{"LowPolyModels", menu::bEnableLowPolyModels},
		{"DisablePostProcessing", menu::bEnableDisablePostProcessing},
		{"NoRagdolls", menu::bEnableNoRagdolls},

		{"KB-Aimbot", options::kbAimbot},
		{"KB-Triggerbot", options::kbTriggerbot},
		{"KB-ESP", options::kbESP},
		{"KB-Tracers", options::kbTracers},
		{"KB-Chams", options::kbChams},
		{"KB-HandFov", options::kbHandFov},
		{"KB-FreeLook", options::kbFreeLook},
		{"KB-ShotLine", options::kbShotLine},
		{"KB-NoFlash", options::kbNoFlash},
		{"KB-NoSmoke", options::kbNoSmoke},
		{"KB-AntiAim", options::kbAntiAim},
		{"KB-AutoKnife", options::kbAutoKnife},
		{"KB-BHop", options::kbBHop},
		{"KB-Strafe", options::kbStrafe},
		{"KB-AutoTwerk", options::kbAutoTwerk},
		{"KB-HitMark", options::kbHitMark},
		{"KB-FPSCounter", options::kbFPSCounter},
		{"KB-SessionTimer", options::kbSessionTimer},
		{"KB-NoSky", options::kbNoSky},
		{"KB-NoFog", options::kbNoFog},
		{"KB-NoShadows", options::kbNoShadows},
		{"KB-LowPolyModels", options::kbLowPolyModels},
		{"KB-DisablePostProcessing", options::kbDisablePostProcessing},
		{"KB-NoRagdolls", options::kbNoRagdolls},

		{"Toggle-sound", menu::bToggleSound},

		{"Auto-save", menu::bAutoSaveConfig},
		{"Auto-save-delay", options::autoSaveDelayMs},
	};
	root["colors"] = {
		{"2d-box-fill-color", Vec4ToJson(options::boxes2DFillColor)},
		{"2d-box-lines-color", Vec4ToJson(options::boxes2DLinesColor)},
		{"2d-box-fill-team-color", Vec4ToJson(options::boxes2DFillColorTeam)},
		{"2d-box-lines-team-color", Vec4ToJson(options::boxes2DLinesColorTeam)},
		{"snap-lines-color", Vec4ToJson(options::snapLinesColor)},
		{"snap-lines-team-color", Vec4ToJson(options::snapLinesColorTeam)},
		{"3d-box-lines-color", Vec4ToJson(options::boxes3DLinesColor)},
		{"3d-box-lines-team-color", Vec4ToJson(options::boxes3DLinesColorTeam)},
		{"skeleton-color", Vec4ToJson(options::skeletonColor)},
		{"skeleton-team-color", Vec4ToJson(options::skeletonColorTeam)},
		{"direction-color", Vec4ToJson(options::directionColor)},
		{"tracers-color", Vec4ToJson(options::tracersColor)},
		{"tracers-team-color", Vec4ToJson(options::tracersColorTeam)},
		{"shot-line-color", Vec4ToJson(options::shotLineColor)},
		{"hit-mark-color", Vec4ToJson(options::hitMarkColor)},
		{"chams-enemy-color", Vec4ToJson(options::chamsColorEnemy)},
		{"chams-enemy-occluded-color", Vec4ToJson(options::chamsColorEnemyOccluded)},
		{"chams-team-color", Vec4ToJson(options::chamsColorTeam)},
		{"chams-team-occluded-color", Vec4ToJson(options::chamsColorTeamOccluded)},
		{"chams-weapon-color", Vec4ToJson(options::chamsColorWeapon)},
		{"chams-bomb-color", Vec4ToJson(options::chamsColorBomb)},
	};

	const std::filesystem::path path = configsDir / (name + ".json");
	std::ofstream file(path, std::ios::binary | std::ios::trunc);
	if (!file.is_open()) {
		LogRave("config: cannot save " + name);
		return false;
	}
	file << root.dump(4);
	file.close();
	if (file.fail()) {
		LogRave("config: write failed for " + name);
		return false;
	}

	refresh();
	g_lastConfigPath = path;
	g_dirty = false;
	LogRave("config saved: " + name);
	return true;
}

bool Config::loadConfig(const std::string& fileName) {
	const std::filesystem::path path = configsDir / fileName;
	std::error_code ec;
	if (!std::filesystem::is_regular_file(path, ec)) {
		LogRave("config: file not found: " + fileName);
		return false;
	}

	json root;
	try {
		std::ifstream file(path);
		if (!file.is_open())
			return false;
		file >> root;
	}
	catch (const std::exception& e) {
		LogRave(std::string("config: parse error: ") + e.what());
		return false;
	}
	if (!root.is_object()) {
		LogRave("config: invalid file: " + fileName);
		return false;
	}

	const json empty = json::object();
	const json& m = (root.contains("menu") && root["menu"].is_object()) ? root["menu"] : empty;
	const json& c = (root.contains("colors") && root["colors"].is_object()) ? root["colors"] : empty;

	menu::bLightTheme = ReadJson(m, "Theme-light", menu::bLightTheme);
	menu::bEnableAim = ReadJson(m, "Aim", menu::bEnableAim);
	options::aimButton = std::clamp(ReadJson(m, "Aim-button", options::aimButton), 0, 2);
	options::aimingType = std::clamp(ReadJson(m, "Aiming-type", options::aimingType), 0, 1);
	menu::bFOV = ReadJson(m, "FOV", menu::bFOV);
	options::radiusFOV = std::clamp(ReadJson(m, "Radius-fov", options::radiusFOV), 5.f, 600.f);
	options::smoothness = std::clamp(ReadJson(m, "Smoothness", options::smoothness), 1.f, 50.f);
	menu::bEnableTriggerbot = ReadJson(m, "Triggerbot", menu::bEnableTriggerbot);
	options::triggerbotDelay = std::clamp(ReadJson(m, "Triggerbot-delay", options::triggerbotDelay), 0, 2000);

	menu::bEnableESP = ReadJson(m, "Esp", menu::bEnableESP);
	menu::espTeamMode = std::clamp(ReadJson(m, "Esp-team", menu::espTeamMode), 0, 2);
	menu::bEnableTracers = ReadJson(m, "Tracers", menu::bEnableTracers);
	menu::tracerTeamMode = std::clamp(ReadJson(m, "Tracer-team", menu::tracerTeamMode), 0, 2);
	menu::bEnableShotLine = ReadJson(m, "Shot-line", menu::bEnableShotLine);
	menu::bEnableNoFlash = ReadJson(m, "No-flash", menu::bEnableNoFlash);
	menu::bEnableNoSmoke = ReadJson(m, "No-smoke", menu::bEnableNoSmoke);
	menu::bEnableBox2D = ReadJson(m, "2D-box", menu::bEnableBox2D);
	menu::bEnableBox2DLines = ReadJson(m, "2D-box-lines", menu::bEnableBox2DLines);
	menu::bEnableBox2DFill = ReadJson(m, "2D-box-fill", menu::bEnableBox2DFill);
	options::box2DRounding = std::clamp(ReadJson(m, "2d-box-rounding", options::box2DRounding), 0.f, 20.f);
	menu::bEnableBox3D = ReadJson(m, "3D-box", menu::bEnableBox3D);
	menu::bEnableBox3DAnim = ReadJson(m, "3D-box-anim", menu::bEnableBox3DAnim);
	menu::bEnableLines = ReadJson(m, "Snaplines", menu::bEnableLines);
	menu::bEnableSkeleton = ReadJson(m, "Skeleton", menu::bEnableSkeleton);
	menu::bEnableHealth = ReadJson(m, "Health", menu::bEnableHealth);
	menu::bEnableName = ReadJson(m, "Name", menu::bEnableName);
	menu::bEnableDirection = ReadJson(m, "Direction", menu::bEnableDirection);

	menu::bEnableChams = ReadJson(m, "Chams", menu::bEnableChams);
	menu::chamsStyle = std::clamp(ReadJson(m, "Chams-style", menu::chamsStyle), 0, 3);
	menu::chamsPlayersMode = std::clamp(ReadJson(m, "Chams-players", menu::chamsPlayersMode), 0, 2);
	menu::bChamsWeapons = ReadJson(m, "Chams-weapons", menu::bChamsWeapons);
	menu::bChamsBomb = ReadJson(m, "Chams-bomb", menu::bChamsBomb);

	menu::bEnableHandFov = ReadJson(m, "HandFov", menu::bEnableHandFov);
	options::handFov = std::clamp(ReadJson(m, "HandFov-value", options::handFov), 40.f, 120.f);
	options::handOffsetX = std::clamp(ReadJson(m, "HandFov-offset-x", options::handOffsetX), -10.f, 10.f);
	options::handOffsetY = std::clamp(ReadJson(m, "HandFov-offset-y", options::handOffsetY), -10.f, 10.f);
	options::handOffsetZ = std::clamp(ReadJson(m, "HandFov-offset-z", options::handOffsetZ), -10.f, 10.f);

	menu::bEnableFreeLook = ReadJson(m, "FreeLook", menu::bEnableFreeLook);
	options::freeLookDistance = std::clamp(ReadJson(m, "FreeLook-distance", options::freeLookDistance), 50.f, 260.f);
	options::freeLookYaw = std::clamp(ReadJson(m, "FreeLook-yaw", options::freeLookYaw), -180.f, 180.f);
	options::freeLookPitch = std::clamp(ReadJson(m, "FreeLook-pitch", options::freeLookPitch), -45.f, 45.f);

	menu::bEnableHitMark = ReadJson(m, "HitMark", menu::bEnableHitMark);
	menu::bEnableDecals = ReadJson(m, "Decals", menu::bEnableDecals);
	menu::bEnableFireEffects = ReadJson(m, "Fire-effects", menu::bEnableFireEffects);
	menu::bEnableExplosionEffects = ReadJson(m, "Explosion-effects", menu::bEnableExplosionEffects);
	menu::bEnableRagdollEffects = ReadJson(m, "Ragdoll-effects", menu::bEnableRagdollEffects);

	menu::bEnableBHop = ReadJson(m, "BHop", menu::bEnableBHop);
	menu::bEnableStrafe = ReadJson(m, "Strafe", menu::bEnableStrafe);

	menu::bEnableAutoTwerk = ReadJson(m, "AutoTwerk", menu::bEnableAutoTwerk);
	menu::crouchKey = std::clamp(ReadJson(m, "Crouch-key", menu::crouchKey), 1, 254);
	menu::bEnableMiscModule = ReadJson(m, "Misc-module", menu::bEnableMiscModule);
	menu::bEnableSessionTimer = ReadJson(m, "Session-timer", menu::bEnableSessionTimer);


	menu::bAimbotVisibleCheck = ReadJson(m, "Aimbot-visible-check", menu::bAimbotVisibleCheck);
	menu::bAimbotTargetLock = ReadJson(m, "Aimbot-target-lock", menu::bAimbotTargetLock);
	options::aimBonePriority = std::clamp(ReadJson(m, "Aimbot-bone-priority", options::aimBonePriority), 0, 3);
	options::aimDeadzone = std::clamp(ReadJson(m, "Aimbot-deadzone", options::aimDeadzone), 0.f, 100.f);
	options::aimMaxDistance = std::clamp(ReadJson(m, "Aimbot-max-distance", options::aimMaxDistance), 100.f, 20000.f);
	options::aimHitChance = std::clamp(ReadJson(m, "Aimbot-hit-chance", options::aimHitChance), 0, 100);
	menu::aimDynamicFOV = ReadJson(m, "Aimbot-dynamic-fov", menu::aimDynamicFOV);
	options::aimMinFOVDistance = std::clamp(ReadJson(m, "Aimbot-min-fov-distance", options::aimMinFOVDistance), 10.f, 2000.f);
	options::aimMaxFOVDistance = std::clamp(ReadJson(m, "Aimbot-max-fov-distance", options::aimMaxFOVDistance), 10.f, 5000.f);
	menu::bInstantKill = ReadJson(m, "Instant-kill", menu::bInstantKill);


	menu::bAutoSaveConfig = ReadJson(m, "Auto-save", menu::bAutoSaveConfig);
	options::autoSaveDelayMs = std::clamp(ReadJson(m, "Auto-save-delay", options::autoSaveDelayMs), 500, 10000);
	const int toggleKey = ReadJson(m, "Toggle-button", static_cast<int>(menu::bToggleButton));
	const int endKey = ReadJson(m, "End-button", static_cast<int>(menu::bEndButton));
	if (toggleKey > 0 && toggleKey < 256)
		menu::bToggleButton = static_cast<unsigned short>(toggleKey);
	if (endKey > 0 && endKey < 256)
		menu::bEndButton = static_cast<unsigned short>(endKey);


	menu::bEnableAntiAim = ReadJson(m, "AntiAim", menu::bEnableAntiAim);
	options::antiAimYawSpeed = std::clamp(ReadJson(m, "AntiAim-yaw-speed", options::antiAimYawSpeed), 0.f, 720.f);
	options::antiAimPitchOffset = std::clamp(ReadJson(m, "AntiAim-pitch-offset", options::antiAimPitchOffset), -89.f, 89.f);


	menu::bEnableAutoKnife = ReadJson(m, "AutoKnife", menu::bEnableAutoKnife);
	options::autoKnifeDistance = std::clamp(ReadJson(m, "AutoKnife-distance", options::autoKnifeDistance), 100, 1000);


	menu::bEnableNoSky = ReadJson(m, "NoSky", menu::bEnableNoSky);
	menu::bEnableNoFog = ReadJson(m, "NoFog", menu::bEnableNoFog);
	menu::bEnableNoShadows = ReadJson(m, "NoShadows", menu::bEnableNoShadows);
	menu::bEnableLowPolyModels = ReadJson(m, "LowPolyModels", menu::bEnableLowPolyModels);
	menu::bEnableDisablePostProcessing = ReadJson(m, "DisablePostProcessing", menu::bEnableDisablePostProcessing);
	menu::bEnableNoRagdolls = ReadJson(m, "NoRagdolls", menu::bEnableNoRagdolls);


	options::kbAimbot = std::clamp(ReadJson(m, "KB-Aimbot", options::kbAimbot), 0, 255);
	options::kbTriggerbot = std::clamp(ReadJson(m, "KB-Triggerbot", options::kbTriggerbot), 0, 255);
	options::kbESP = std::clamp(ReadJson(m, "KB-ESP", options::kbESP), 0, 255);
	options::kbTracers = std::clamp(ReadJson(m, "KB-Tracers", options::kbTracers), 0, 255);
	options::kbChams = std::clamp(ReadJson(m, "KB-Chams", options::kbChams), 0, 255);
	options::kbHandFov = std::clamp(ReadJson(m, "KB-HandFov", options::kbHandFov), 0, 255);
	options::kbFreeLook = std::clamp(ReadJson(m, "KB-FreeLook", options::kbFreeLook), 0, 255);
	options::kbShotLine = std::clamp(ReadJson(m, "KB-ShotLine", options::kbShotLine), 0, 255);
	options::kbNoFlash = std::clamp(ReadJson(m, "KB-NoFlash", options::kbNoFlash), 0, 255);
	options::kbNoSmoke = std::clamp(ReadJson(m, "KB-NoSmoke", options::kbNoSmoke), 0, 255);
	options::kbAntiAim = std::clamp(ReadJson(m, "KB-AntiAim", options::kbAntiAim), 0, 255);
	options::kbAutoKnife = std::clamp(ReadJson(m, "KB-AutoKnife", options::kbAutoKnife), 0, 255);
	options::kbBHop = std::clamp(ReadJson(m, "KB-BHop", options::kbBHop), 0, 255);
	options::kbStrafe = std::clamp(ReadJson(m, "KB-Strafe", options::kbStrafe), 0, 255);
	options::kbAutoTwerk = std::clamp(ReadJson(m, "KB-AutoTwerk", options::kbAutoTwerk), 0, 255);
	options::kbHitMark = std::clamp(ReadJson(m, "KB-HitMark", options::kbHitMark), 0, 255);
	options::kbFPSCounter = std::clamp(ReadJson(m, "KB-FPSCounter", options::kbFPSCounter), 0, 255);
	options::kbSessionTimer = std::clamp(ReadJson(m, "KB-SessionTimer", options::kbSessionTimer), 0, 255);
	options::kbNoSky = std::clamp(ReadJson(m, "KB-NoSky", options::kbNoSky), 0, 255);
	options::kbNoFog = std::clamp(ReadJson(m, "KB-NoFog", options::kbNoFog), 0, 255);
	options::kbNoShadows = std::clamp(ReadJson(m, "KB-NoShadows", options::kbNoShadows), 0, 255);
	options::kbLowPolyModels = std::clamp(ReadJson(m, "KB-LowPolyModels", options::kbLowPolyModels), 0, 255);
	options::kbDisablePostProcessing = std::clamp(ReadJson(m, "KB-DisablePostProcessing", options::kbDisablePostProcessing), 0, 255);
	options::kbNoRagdolls = std::clamp(ReadJson(m, "KB-NoRagdolls", options::kbNoRagdolls), 0, 255);


	menu::bToggleSound = ReadJson(m, "Toggle-sound", menu::bToggleSound);

	options::boxes2DFillColor = JsonToVec4(c, "2d-box-fill-color", options::boxes2DFillColor);
	options::boxes2DLinesColor = JsonToVec4(c, "2d-box-lines-color", options::boxes2DLinesColor);
	options::boxes2DFillColorTeam = JsonToVec4(c, "2d-box-fill-team-color", options::boxes2DFillColorTeam);
	options::boxes2DLinesColorTeam = JsonToVec4(c, "2d-box-lines-team-color", options::boxes2DLinesColorTeam);
	options::snapLinesColor = JsonToVec4(c, "snap-lines-color", options::snapLinesColor);
	options::snapLinesColorTeam = JsonToVec4(c, "snap-lines-team-color", options::snapLinesColorTeam);
	options::boxes3DLinesColor = JsonToVec4(c, "3d-box-lines-color", options::boxes3DLinesColor);
	options::boxes3DLinesColorTeam = JsonToVec4(c, "3d-box-lines-team-color", options::boxes3DLinesColorTeam);
	options::skeletonColor = JsonToVec4(c, "skeleton-color", options::skeletonColor);
	options::skeletonColorTeam = JsonToVec4(c, "skeleton-team-color", options::skeletonColorTeam);
	options::directionColor = JsonToVec4(c, "direction-color", options::directionColor);
	options::tracersColor = JsonToVec4(c, "tracers-color", options::tracersColor);
	options::tracersColorTeam = JsonToVec4(c, "tracers-team-color", options::tracersColorTeam);
	options::shotLineColor = JsonToVec4(c, "shot-line-color", options::shotLineColor);
	options::hitMarkColor = JsonToVec4(c, "hit-mark-color", options::hitMarkColor);
	options::chamsColorEnemy = JsonToVec4(c, "chams-enemy-color", options::chamsColorEnemy);
	options::chamsColorEnemyOccluded = JsonToVec4(c, "chams-enemy-occluded-color", options::chamsColorEnemyOccluded);
	options::chamsColorTeam = JsonToVec4(c, "chams-team-color", options::chamsColorTeam);
	options::chamsColorTeamOccluded = JsonToVec4(c, "chams-team-occluded-color", options::chamsColorTeamOccluded);
	options::chamsColorWeapon = JsonToVec4(c, "chams-weapon-color", options::chamsColorWeapon);
	options::chamsColorBomb = JsonToVec4(c, "chams-bomb-color", options::chamsColorBomb);

	menu::lastConfigName = fileName;
	g_lastConfigPath = path;
	g_dirty = false;

	LogRave("config loaded: " + fileName);
	return true;
}

bool Config::deleteConfig(const std::string& fileName) {
	const std::filesystem::path path = configsDir / fileName;
	std::error_code ec;
	const bool removed = std::filesystem::remove(path, ec);
	refresh();
	if (removed) {
		LogRave("config deleted: " + fileName);
		if (menu::lastConfigName == fileName)
			menu::lastConfigName = "default";
	}
	else {
		LogRave("config: cannot delete " + fileName);
	}
	return removed;
}

void Config::markDirty() {
	g_dirty = true;
	g_dirtyTime = std::chrono::steady_clock::now();
}

void Config::tickAutoSave() {
	if (!menu::bAutoSaveConfig || !g_dirty)
		return;

	const auto now = std::chrono::steady_clock::now();
	const auto elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(now - g_dirtyTime).count();
	if (elapsedMs >= options::autoSaveDelayMs) {
		if (!menu::lastConfigName.empty())
			saveConfig(menu::lastConfigName);
		else
			saveConfig("default");
		g_dirty = false;
		LogRave("config: auto-saved");
	}
}
