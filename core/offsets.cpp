#include "offsets.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <format>
#include <fstream>
#include <initializer_list>
#include <string>
#include <unordered_map>
#include <vector>

#include "config.hpp"
#include "json.hpp"
#include "log.hpp"
#include "math_utils.hpp"
#include "memory_utils.hpp"
#include "offset_signatures.hpp"
#include "signature_scanner.hpp"
#include "cheat.hpp"

using json = nlohmann::json;

namespace {
	bool JsonUint(const json& root, std::initializer_list<const char*> keys, uintptr_t& out) {
		const json* current = &root;
		for (const char* key : keys) {
			if (!current->is_object())
				return false;
			const auto it = current->find(key);
			if (it == current->end())
				return false;
			current = &(*it);
		}
		if (current->is_number_unsigned()) {
			out = static_cast<uintptr_t>(current->get<uint64_t>());
			return true;
		}
		if (current->is_number_integer()) {
			const int64_t value = current->get<int64_t>();
			if (value < 0)
				return false;
			out = static_cast<uintptr_t>(value);
			return true;
		}
		return false;
	}




	bool JsonFieldUint(const json& root, const char* className, const char* fieldName, uintptr_t& out) {
		if (JsonUint(root, { "client.dll", "classes", className, "fields", fieldName }, out))
			return true;
		return JsonUint(root, { "client.dll", className, fieldName }, out);
	}



	bool IsPlausiblePosition(const Vec3& v) {
		if (!std::isfinite(v.x) || !std::isfinite(v.y) || !std::isfinite(v.z))
			return false;
		constexpr float kMaxCoord = 65536.f;
		if (std::fabs(v.x) > kMaxCoord || std::fabs(v.y) > kMaxCoord || std::fabs(v.z) > kMaxCoord)
			return false;
		if (v.x == 0.f && v.y == 0.f && v.z == 0.f)
			return false;
		return true;
	}

	struct CodeSection {
		uintptr_t address = 0;
		std::vector<uint8_t> bytes;
	};

	size_t ModuleImageSize(uintptr_t moduleBase) {
		IMAGE_DOS_HEADER dos{};
		if (!mem.ReadRaw(moduleBase, &dos, sizeof(dos)) || dos.e_magic != IMAGE_DOS_SIGNATURE)
			return 0;
		IMAGE_NT_HEADERS64 nt{};
		if (!mem.ReadRaw(moduleBase + static_cast<uintptr_t>(dos.e_lfanew), &nt, sizeof(nt)) || nt.Signature != IMAGE_NT_SIGNATURE)
			return 0;
		return nt.OptionalHeader.SizeOfImage;
	}

	bool ReadSectionBytes(uintptr_t address, std::vector<uint8_t>& bytes) {
		if (mem.ReadRaw(address, bytes.data(), bytes.size()))
			return true;


		constexpr size_t kChunk = 1u << 20;
		bool any = false;
		for (size_t offset = 0; offset < bytes.size(); offset += kChunk) {
			const size_t part = std::min(kChunk, bytes.size() - offset);
			if (mem.ReadRaw(address + offset, bytes.data() + offset, part))
				any = true;
			else
				std::memset(bytes.data() + offset, 0, part);
		}
		return any;
	}

	bool CollectCodeSections(uintptr_t moduleBase, std::vector<CodeSection>& out) {
		out.clear();
		IMAGE_DOS_HEADER dos{};
		if (!mem.ReadRaw(moduleBase, &dos, sizeof(dos)) || dos.e_magic != IMAGE_DOS_SIGNATURE)
			return false;
		IMAGE_NT_HEADERS64 nt{};
		if (!mem.ReadRaw(moduleBase + static_cast<uintptr_t>(dos.e_lfanew), &nt, sizeof(nt)) || nt.Signature != IMAGE_NT_SIGNATURE)
			return false;
		if (nt.OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC)
			return false;

		const uintptr_t sectionTable = moduleBase + static_cast<uintptr_t>(dos.e_lfanew)
			+ offsetof(IMAGE_NT_HEADERS64, OptionalHeader) + nt.FileHeader.SizeOfOptionalHeader;
		for (WORD i = 0; i < nt.FileHeader.NumberOfSections; ++i) {
			IMAGE_SECTION_HEADER section{};
			if (!mem.ReadRaw(sectionTable + static_cast<uintptr_t>(i) * sizeof(IMAGE_SECTION_HEADER), &section, sizeof(section)))
				continue;
			if ((section.Characteristics & IMAGE_SCN_MEM_EXECUTE) == 0)
				continue;

			size_t size = 0;
			if (section.Misc.VirtualSize != 0 && section.SizeOfRawData != 0)
				size = std::min<size_t>(section.Misc.VirtualSize, section.SizeOfRawData);
			else
				size = section.Misc.VirtualSize != 0 ? section.Misc.VirtualSize : section.SizeOfRawData;
			if (size == 0)
				continue;

			CodeSection entry;
			entry.address = moduleBase + section.VirtualAddress;
			entry.bytes.resize(size);
			if (!ReadSectionBytes(entry.address, entry.bytes))
				continue;
			out.push_back(std::move(entry));
		}
		return !out.empty();
	}

	sigscan::Match FindPattern(const std::vector<CodeSection>& sections, const char* pattern) {
		std::vector<sigscan::Token> tokens;
		if (!sigscan::ParsePattern(pattern, tokens))
			return sigscan::Match{};
		for (const CodeSection& section : sections) {
			const sigscan::Match match = sigscan::ScanBuffer(section.bytes.data(), section.bytes.size(), section.address, tokens);
			if (match.found)
				return match;
		}
		return sigscan::Match{};
	}



	struct ScannedStaticOffsets {
		uintptr_t entityList = 0;
		uintptr_t viewMatrix = 0;
		uintptr_t viewAngles = 0;
		uintptr_t csgoInput = 0;
		uintptr_t localPlayerController = 0;
		uintptr_t localPlayerPawn = 0;
		uintptr_t sensitivity = 0;
		uintptr_t windowWidth = 0;
		uintptr_t windowHeight = 0;
		bool executed = false;
	};

	ScannedStaticOffsets ScanStaticOffsets(uintptr_t clientModule, uintptr_t engineModule) {
		ScannedStaticOffsets result;
		result.executed = true;

		std::vector<CodeSection> clientSections;
		std::vector<CodeSection> engineSections;
		const bool haveClient = CollectCodeSections(clientModule, clientSections);
		const bool haveEngine = CollectCodeSections(engineModule, engineSections);

		if (haveClient) {

			result.entityList = FindPattern(clientSections, offsetsig::kEntityList).ripTarget;
			result.localPlayerController = FindPattern(clientSections, offsetsig::kLocalPlayerController).ripTarget;
			result.viewMatrix = FindPattern(clientSections, offsetsig::kViewMatrix).ripTarget;
			result.sensitivity = FindPattern(clientSections, offsetsig::kSensitivity).ripTarget;

			const uintptr_t csgoInput = FindPattern(clientSections, offsetsig::kCSGOInput).ripTarget;
			result.csgoInput = csgoInput;
			const sigscan::Match viewAnglesDelta = FindPattern(clientSections, offsetsig::kViewAnglesDelta);
			if (csgoInput != 0 && viewAnglesDelta.found)
				result.viewAngles = csgoInput + viewAnglesDelta.value;

			const uintptr_t prediction = FindPattern(clientSections, offsetsig::kPrediction).ripTarget;
			const sigscan::Match localPawnDelta = FindPattern(clientSections, offsetsig::kLocalPlayerPawnDelta);
			if (prediction != 0 && localPawnDelta.found)
				result.localPlayerPawn = prediction + localPawnDelta.value;
		}

		if (haveEngine) {
			result.windowWidth = FindPattern(engineSections, offsetsig::kWindowWidth).ripTarget;
			result.windowHeight = FindPattern(engineSections, offsetsig::kWindowHeight).ripTarget;
		}

		return result;
	}

	const ScannedStaticOffsets& GetScannedStaticOffsets(uintptr_t clientModule, uintptr_t engineModule) {
		static uintptr_t cachedClient = 0;
		static uintptr_t cachedEngine = 0;
		static ScannedStaticOffsets cached{};
		if (!cached.executed || cachedClient != clientModule || cachedEngine != engineModule) {
			cached = ScanStaticOffsets(clientModule, engineModule);
			cachedClient = clientModule;
			cachedEngine = engineModule;
			LogRave(std::format("offsets: scan entityList=0x{:X} viewMatrix=0x{:X} viewAngles=0x{:X} localCtrl=0x{:X} localPawn=0x{:X} sens=0x{:X} winW=0x{:X} winH=0x{:X}",
				cached.entityList, cached.viewMatrix, cached.viewAngles, cached.localPlayerController,
				cached.localPlayerPawn, cached.sensitivity, cached.windowWidth, cached.windowHeight));
		}
		return cached;
	}
}

bool game::baseOffsets::initialize() {
	const DWORD gamePid = GetGameProcessId();
	if (gamePid == 0) {
		LogRave("offsets: game process not found yet");
		return false;
	}

	if (!mem.attached() || mem.processId != gamePid) {
		if (!mem.attachProcessId(gamePid)) {
			LogRave(std::format("offsets: cannot open game process pid={} err={} self={}",
				gamePid, GetLastError(), GetCurrentProcessId()));
			return false;
		}
	}

	json offsetsJson;
	json clientJson;
	bool haveDumps = false;
	try {
		std::ifstream offsetsFile(config.offsetsDir / L"offsetsDump.json");
		std::ifstream clientFile(config.offsetsDir / L"clientDump.json");
		if (offsetsFile.is_open() && clientFile.is_open()) {
			offsetsFile >> offsetsJson;
			clientFile >> clientJson;
			haveDumps = true;
			LogRave("offsets: dump files loaded");
		}
		else {
			LogRave("offsets: dump files missing, proceeding without them");
		}
	}
	catch (const std::exception& e) {
		LogRave(std::string("offsets: failed to parse dump files: ") + e.what());
		haveDumps = false;
	}

	const uintptr_t clientModule = mem.GetModuleAddress(L"client.dll");
	const uintptr_t engineModule = mem.GetModuleAddress(L"engine2.dll");
	LogRave(std::format("offsets: client=0x{:X} engine=0x{:X} pid={} self={} inproc={}",
		clientModule, engineModule, mem.processId, GetCurrentProcessId(),
		mem.processId == GetCurrentProcessId() ? 1 : 0));
	if (clientModule == 0 || engineModule == 0) {
		LogRave(std::format("offsets: modules not found client=0x{:X} engine=0x{:X} (pid={} self={} inproc={})",
			clientModule, engineModule, mem.processId, GetCurrentProcessId(),
			mem.processId == GetCurrentProcessId() ? 1 : 0));
		return false;
	}


	uintptr_t dumpWindowWidth = 0, dumpWindowHeight = 0;
	uintptr_t dumpEntityList = 0, dumpViewMatrix = 0, dumpViewAngles = 0, dumpCSGOInput = 0;
	uintptr_t dumpLocalPlayerController = 0, dumpLocalPlayerPawn = 0;
	uintptr_t dumpSensitivity = 0, dumpSensitivityValue = 0;

	if (haveDumps) {
		JsonUint(offsetsJson, { "engine2.dll", "dwWindowWidth" }, dumpWindowWidth);
		JsonUint(offsetsJson, { "engine2.dll", "dwWindowHeight" }, dumpWindowHeight);
		JsonUint(offsetsJson, { "client.dll", "dwEntityList" }, dumpEntityList);
		JsonUint(offsetsJson, { "client.dll", "dwViewMatrix" }, dumpViewMatrix);
		JsonUint(offsetsJson, { "client.dll", "dwViewAngles" }, dumpViewAngles);
		JsonUint(offsetsJson, { "client.dll", "dwCSGOInput" }, dumpCSGOInput);
		JsonUint(offsetsJson, { "client.dll", "dwLocalPlayerController" }, dumpLocalPlayerController);
		JsonUint(offsetsJson, { "client.dll", "dwLocalPlayerPawn" }, dumpLocalPlayerPawn);
		JsonUint(offsetsJson, { "client.dll", "dwSensitivity" }, dumpSensitivity);
		JsonUint(offsetsJson, { "client.dll", "dwSensitivity_sensitivity" }, dumpSensitivityValue);

		LogRave(std::format("offsets: dump winW={} winH={} entityList=0x{:X} viewMatrix=0x{:X} viewAngles=0x{:X} localCtrl=0x{:X} localPawn=0x{:X} sens=0x{:X}",
			dumpWindowWidth, dumpWindowHeight, dumpEntityList, dumpViewMatrix, dumpViewAngles,
			dumpLocalPlayerController, dumpLocalPlayerPawn, dumpSensitivity));
	}
	else {
		LogRave("offsets: no dump static offsets available, relying on signature scan");
	}

	ClientFieldOffsets fieldOffsets{};
	if (haveDumps) {
		bool ok = true;
		ok = ok && JsonFieldUint(clientJson, "C_BaseEntity", "m_iTeamNum", fieldOffsets.teamNum);
		ok = ok && JsonFieldUint(clientJson, "C_BaseEntity", "m_iHealth", fieldOffsets.health);
		ok = ok && JsonFieldUint(clientJson, "C_BaseEntity", "m_pGameSceneNode", fieldOffsets.gameSceneNode);
		ok = ok && JsonFieldUint(clientJson, "C_CSPlayerPawn", "m_entitySpottedState", fieldOffsets.spottedState);
		ok = ok && JsonFieldUint(clientJson, "EntitySpottedState_t", "m_bSpottedByMask", fieldOffsets.spottedByMask);
		ok = ok && JsonFieldUint(clientJson, "C_BasePlayerPawn", "m_vOldOrigin", fieldOffsets.oldOrigin);
		ok = ok && JsonFieldUint(clientJson, "C_CSPlayerPawn", "m_angEyeAngles", fieldOffsets.eyeAngles);
		ok = ok && JsonFieldUint(clientJson, "C_CSPlayerPawn", "m_iIDEntIndex", fieldOffsets.idEntIndex);
		ok = ok && JsonFieldUint(clientJson, "CSkeletonInstance", "m_modelState", fieldOffsets.modelState);
		ok = ok && JsonFieldUint(clientJson, "CCSPlayerController", "m_hPlayerPawn", fieldOffsets.playerPawnHandle);
		ok = ok && JsonFieldUint(clientJson, "CCSPlayerController", "m_sSanitizedPlayerName", fieldOffsets.playerName);
		ok = ok && JsonFieldUint(clientJson, "C_BasePlayerPawn", "m_pMovementServices", fieldOffsets.movementServices);
		ok = ok && JsonFieldUint(clientJson, "CCSPlayer_MovementServices", "m_bDucked", fieldOffsets.ducked);
		ok = ok && JsonFieldUint(clientJson, "C_BasePlayerPawn", "m_flFOVSensitivityAdjust", fieldOffsets.fovSensitivityAdjust);

		if (!ok) {
			LogRave("offsets: some schema fields missing from dump, continuing with zero offsets for missing fields");
		}


		if (!JsonFieldUint(clientJson, "C_BaseModelEntity", "m_vecViewOffset", fieldOffsets.viewOffset)) {}
		if (!JsonFieldUint(clientJson, "C_BaseEntity", "m_fFlags", fieldOffsets.flags)) {}
		if (!JsonFieldUint(clientJson, "C_CSPlayerPawnBase", "m_flFlashBangTime", fieldOffsets.flashBangTime)) {}
		if (!JsonFieldUint(clientJson, "C_CSPlayerPawnBase", "m_flFlashOverlayAlpha", fieldOffsets.flashOverlayAlpha)) {}
		if (!JsonFieldUint(clientJson, "C_CSPlayerPawnBase", "m_flFlashMaxAlpha", fieldOffsets.flashMaxAlpha)) {}
		if (!JsonFieldUint(clientJson, "C_CSPlayerPawnBase", "m_flFlashDuration", fieldOffsets.flashDuration)) {}
		if (!JsonFieldUint(clientJson, "CEntityInstance", "m_pEntity", fieldOffsets.entityIdentity)) {}
		if (!JsonFieldUint(clientJson, "CEntityIdentity", "m_designerName", fieldOffsets.designerName)) {}
		if (!JsonFieldUint(clientJson, "C_SmokeGrenadeProjectile", "m_bDidSmokeEffect", fieldOffsets.smokeDidEffect)) {}
		if (!JsonFieldUint(clientJson, "CGameSceneNode", "m_vecAbsOrigin", fieldOffsets.sceneNodeAbsOrigin)) {}
		if (!JsonFieldUint(clientJson, "C_CSPlayerPawn", "m_pAimPunchServices", fieldOffsets.aimPunchServices)) {}
		if (!JsonFieldUint(clientJson, "C_CSPlayerPawn", "m_iShotsFired", fieldOffsets.aimPunchShotsFired)) {}
		if (!JsonFieldUint(clientJson, "C_CSPlayerPawn", "m_bIsScoped", fieldOffsets.aimPunchIsScoped)) {}
		if (!JsonFieldUint(clientJson, "CCSPlayer_AimPunchServices", "m_predictableBaseAngle", fieldOffsets.aimPunchPredictable)) {}
		if (!JsonFieldUint(clientJson, "CCSPlayer_AimPunchServices", "m_unpredictableBaseAngle", fieldOffsets.aimPunchUnpredictable)) {}
		if (!JsonFieldUint(clientJson, "CCSPlayer_AimPunchServices", "m_predictableBaseTick", fieldOffsets.aimPunchPredictTick)) {}
		if (!JsonFieldUint(clientJson, "CCSPlayer_AimPunchServices", "m_unpredictableBaseTick", fieldOffsets.aimPunchUnpredictTick)) {}


		if (!JsonFieldUint(clientJson, "C_BaseModelEntity", "m_Glow", fieldOffsets.glow)) {}
		if (!JsonFieldUint(clientJson, "CGlowProperty", "m_iGlowType", fieldOffsets.glowType)) {}
		if (!JsonFieldUint(clientJson, "CGlowProperty", "m_iGlowTeam", fieldOffsets.glowTeam)) {}
		if (!JsonFieldUint(clientJson, "CGlowProperty", "m_nGlowRange", fieldOffsets.glowRange)) {}
		if (!JsonFieldUint(clientJson, "CGlowProperty", "m_nGlowRangeMin", fieldOffsets.glowRangeMin)) {}
		if (!JsonFieldUint(clientJson, "CGlowProperty", "m_glowColorOverride", fieldOffsets.glowColorOverride)) {}
		if (!JsonFieldUint(clientJson, "CGlowProperty", "m_flGlowTime", fieldOffsets.glowTime)) {}
		if (!JsonFieldUint(clientJson, "CGlowProperty", "m_flGlowStartTime", fieldOffsets.glowStartTime)) {}
		if (!JsonFieldUint(clientJson, "CGlowProperty", "m_bEligibleForScreenHighlight", fieldOffsets.glowEligible)) {}
		if (!JsonFieldUint(clientJson, "CGlowProperty", "m_bGlowing", fieldOffsets.glowing)) {}
		if (!JsonFieldUint(clientJson, "CGlowProperty", "m_fGlowColor", fieldOffsets.fGlowColor)) {}

		if (!JsonFieldUint(clientJson, "C_CSPlayerPawn", "m_flTimeOfLastInjury", fieldOffsets.timeOfLastInjury)) {}
		if (!JsonFieldUint(clientJson, "C_CSPlayerPawn", "m_bKilledByHeadshot", fieldOffsets.killedByHeadshot)) {}
		if (!JsonFieldUint(clientJson, "C_CSPlayerPawn", "m_nLastKillerIndex", fieldOffsets.lastKillerIndex)) {}
		if (!JsonFieldUint(clientJson, "C_BaseModelEntity", "m_clrRender", fieldOffsets.clrRender)) {}
		if (!JsonFieldUint(clientJson, "C_BaseModelEntity", "m_nRenderMode", fieldOffsets.renderMode)) {}
		if (!JsonFieldUint(clientJson, "C_BaseModelEntity", "m_nRenderFX", fieldOffsets.renderFX)) {}
		if (!JsonFieldUint(clientJson, "C_BaseEntity", "m_hOwnerEntity", fieldOffsets.ownerEntity)) {}
		if (!JsonFieldUint(clientJson, "C_BaseEntity", "m_vecAbsVelocity", fieldOffsets.absVelocity)) {}
	}
	else {
		LogRave("offsets: no field offsets available from dump - will rely on bone fallback positions");
	}


	LogRave(std::format("offsets: field offsets - gameSceneNode={} oldOrigin={} eyeAngles={} modelState={} idEntIndex={} playerName={} movementServices={} ducked={} fovSensAdj={} viewOffset={} flags={} sceneNodeAbsOrigin={}",
		static_cast<unsigned long long>(fieldOffsets.gameSceneNode), static_cast<unsigned long long>(fieldOffsets.oldOrigin), static_cast<unsigned long long>(fieldOffsets.eyeAngles), static_cast<unsigned long long>(fieldOffsets.modelState),
		static_cast<unsigned long long>(fieldOffsets.idEntIndex), fieldOffsets.playerName, static_cast<unsigned long long>(fieldOffsets.movementServices), static_cast<unsigned long long>(fieldOffsets.ducked),
		fieldOffsets.fovSensitivityAdjust, static_cast<unsigned long long>(fieldOffsets.viewOffset), static_cast<unsigned long long>(fieldOffsets.flags), static_cast<unsigned long long>(fieldOffsets.sceneNodeAbsOrigin)));
	LogRave(std::format("offsets: glow fields - m_Glow={} glowType={} glowTeam={} glowRange={} glowRangeMin={} glowColorOverride={} glowEligible={} glowing={}",
		static_cast<unsigned long long>(fieldOffsets.glow), static_cast<unsigned long long>(fieldOffsets.glowType), static_cast<unsigned long long>(fieldOffsets.glowTeam),
		static_cast<unsigned long long>(fieldOffsets.glowRange), static_cast<unsigned long long>(fieldOffsets.glowRangeMin),
		static_cast<unsigned long long>(fieldOffsets.glowColorOverride), static_cast<unsigned long long>(fieldOffsets.glowEligible), static_cast<unsigned long long>(fieldOffsets.glowing)));

	const size_t clientSize = ModuleImageSize(clientModule);
	const size_t engineSize = ModuleImageSize(engineModule);




	const ScannedStaticOffsets rawScanned = GetScannedStaticOffsets(clientModule, engineModule);
	LogRave(std::format("offsets: scan entityList=0x{:X} viewMatrix=0x{:X} viewAngles=0x{:X} localCtrl=0x{:X} localPawn=0x{:X} sens=0x{:X} winW=0x{:X} winH=0x{:X}",
		rawScanned.entityList, rawScanned.viewMatrix, rawScanned.viewAngles, rawScanned.localPlayerController,
		rawScanned.localPlayerPawn, rawScanned.sensitivity, rawScanned.windowWidth, rawScanned.windowHeight));
	auto inModule = [](uintptr_t rva, size_t moduleSize) {
		return rva != 0 && (moduleSize == 0 || rva < moduleSize);
	};
	ScannedStaticOffsets scanned = rawScanned;
	if (!inModule(scanned.entityList, clientSize)) scanned.entityList = 0;
	if (!inModule(scanned.viewMatrix, clientSize)) scanned.viewMatrix = 0;
	if (!inModule(scanned.viewAngles, clientSize)) scanned.viewAngles = 0;
	if (!inModule(scanned.localPlayerController, clientSize)) scanned.localPlayerController = 0;
	if (!inModule(scanned.localPlayerPawn, clientSize)) scanned.localPlayerPawn = 0;
	if (!inModule(scanned.sensitivity, clientSize)) scanned.sensitivity = 0;
	if (!inModule(scanned.windowWidth, engineSize)) scanned.windowWidth = 0;
	if (!inModule(scanned.windowHeight, engineSize)) scanned.windowHeight = 0;

	struct StaticCandidate {
		uintptr_t windowWidth, windowHeight;
		uintptr_t entityList, viewMatrix, viewAngles;
		uintptr_t localPlayerController, localPlayerPawn, sensitivity;
		const char* source;
	};
	const StaticCandidate candidates[2] = {
		{
			scanned.windowWidth != 0 ? scanned.windowWidth : dumpWindowWidth,
			scanned.windowHeight != 0 ? scanned.windowHeight : dumpWindowHeight,
			scanned.entityList != 0 ? scanned.entityList : dumpEntityList,
			scanned.viewMatrix != 0 ? scanned.viewMatrix : dumpViewMatrix,
			scanned.viewAngles != 0 ? scanned.viewAngles : dumpViewAngles,
			scanned.localPlayerController != 0 ? scanned.localPlayerController : dumpLocalPlayerController,
			scanned.localPlayerPawn != 0 ? scanned.localPlayerPawn : dumpLocalPlayerPawn,
			scanned.sensitivity != 0 ? scanned.sensitivity : dumpSensitivity,
			"scan"
		},
		{
			dumpWindowWidth, dumpWindowHeight,
			dumpEntityList, dumpViewMatrix, dumpViewAngles,
			dumpLocalPlayerController, dumpLocalPlayerPawn, dumpSensitivity,
			"dump"
		}
	};
	auto sameCandidate = [](const StaticCandidate& a, const StaticCandidate& b) {
		return a.windowWidth == b.windowWidth && a.windowHeight == b.windowHeight &&
			a.entityList == b.entityList && a.viewMatrix == b.viewMatrix && a.viewAngles == b.viewAngles &&
			a.localPlayerController == b.localPlayerController && a.localPlayerPawn == b.localPlayerPawn &&
			a.sensitivity == b.sensitivity;
	};

	auto plausiblePointer = [&](uintptr_t value) {
		if (value < 0x10000 || value >= 0x00007FFFFFFF0000ULL)
			return false;
		return true;
	};
	auto plausibleSize = [](int w, int h) {
		return w >= 320 && w <= 16384 && h >= 240 && h <= 16384;
	};

	for (int c = 0; c < 2; ++c) {
		const StaticCandidate& cand = candidates[c];
		if (c == 1 && sameCandidate(candidates[0], candidates[1]))
			break;
		if (c == 1)
			LogRave(std::format("offsets: scan and dump differ, trying dump fallback (scan: entityList={} winW={} winH={} | dump: entityList={} winW={} winH={})",
				candidates[0].entityList, candidates[0].windowWidth, candidates[0].windowHeight,
				cand.entityList, cand.windowWidth, cand.windowHeight));

		if (cand.windowWidth == 0 || cand.windowHeight == 0 || cand.entityList == 0 || cand.viewMatrix == 0 ||
			cand.viewAngles == 0 || cand.localPlayerController == 0 || cand.localPlayerPawn == 0) {
			LogRave(std::format("offsets: {} static offsets incomplete: entityList={} viewMatrix={} viewAngles={} localCtrl={} localPawn={} winW={} winH={}",
				cand.source, cand.entityList, cand.viewMatrix, cand.viewAngles, cand.localPlayerController,
				cand.localPlayerPawn, cand.windowWidth, cand.windowHeight));
			continue;
		}
		const int width = mem.Read<int>(engineModule + cand.windowWidth);
		const int height = mem.Read<int>(engineModule + cand.windowHeight);
		const uintptr_t entityListPtr = mem.Read<uintptr_t>(clientModule + cand.entityList);
		const bool sizeOk = plausibleSize(width, height);
		const bool ptrOk = plausiblePointer(entityListPtr);

		if (!sizeOk || !ptrOk) {


			const bool garbage = width < 0 || height < 0 || width > 16384 || height > 16384 ||
				(entityListPtr != 0 && !ptrOk);
			if (garbage) {
				LogRave(std::format("offsets: {} candidate invalid (w={} h={} entityList=0x{:X}) - static offsets look outdated",
					cand.source, width, height, entityListPtr));
			}
			else {
				LogRave(std::format("offsets: game data not ready yet ({}: w={} h={} entityList=0x{:X})",
					cand.source, width, height, entityListPtr));
			}
			continue;
		}


		const bool hasSensitivity = cand.sensitivity != 0;
		if (!hasSensitivity)
			LogRave("offsets: sensitivity offsets missing, using fallback sensitivity");
		const uintptr_t sensitivityValOffset = dumpSensitivityValue != 0 ? dumpSensitivityValue : 88;

		const uintptr_t firstChunk = mem.Read<uintptr_t>(entityListPtr + 0x10);
		LogRave(std::format("offsets: ready (source={}) client=0x{:X} engine=0x{:X} size={}x{} entityList=0x{:X} chunk0=0x{:X} sens={}",
			cand.source, clientModule, engineModule, width, height, entityListPtr, firstChunk, hasSensitivity ? 1 : 0));

		this->clientDll = clientModule;
		this->engineDll = engineModule;
		this->windowWidth = width;
		this->windowHeight = height;
		this->entityList = entityListPtr;
		this->viewMatrix = clientModule + cand.viewMatrix;
		this->viewAngle = clientModule + cand.viewAngles;
		if (scanned.csgoInput >= clientModule && (clientSize == 0 || scanned.csgoInput < clientModule + clientSize))
			this->csgoInput = scanned.csgoInput;
		else if (inModule(scanned.csgoInput, clientSize))
			this->csgoInput = clientModule + scanned.csgoInput;
		else if (dumpCSGOInput != 0)
			this->csgoInput = clientModule + dumpCSGOInput;
		else
			this->csgoInput = 0;
		this->localController = clientModule + cand.localPlayerController;
		this->localPawn = clientModule + cand.localPlayerPawn;
		this->sensitivity = hasSensitivity ? clientModule + cand.sensitivity : 0;
		this->sensitivityValue = hasSensitivity ? sensitivityValOffset : 0;
		this->fields = fieldOffsets;
		return true;
	}

	return false;
}

uintptr_t game::baseOffsets::getEntityByIndex(uint32_t index) const {
	index &= 0x7FFF;
	const uintptr_t chunk = mem.Read<uintptr_t>(this->entityList + 0x10 + 8 * (index >> 9));
	if (chunk == 0)
		return 0;
	return mem.Read<uintptr_t>(chunk + 0x70 * (index & 0x1FF));
}

int game::CSplayerPawn::getTeamNum() {
	this->teamNum = static_cast<int>(mem.Read<unsigned char>(this->pawn + offsets.fields.teamNum));
	return this->teamNum;
}

uintptr_t game::CSplayerPawn::getPawn() {
	const uint32_t handle = static_cast<uint32_t>(this->value);
	if (handle == 0 || handle == 0xFFFFFFFF) {
		this->pawn = 0;
		return 0;
	}
	this->pawn = offsets.getEntityByIndex(handle);
	return this->pawn;
}

uintptr_t game::CSplayerController::getController() {
	this->controller = offsets.getEntityByIndex(static_cast<uint32_t>(this->num & 0x7FFF));
	return this->controller;
}

uintptr_t game::CSplayerController::get_CSPlayerPawn() {
	if (this->controller == 0)
		return 0;
	return mem.Read<uint32_t>(this->controller + offsets.fields.playerPawnHandle);
}

int game::CSplayerPawn::getPlayerHealth() {
	this->playerHealth = mem.Read<int>(this->pawn + offsets.fields.health);
	return this->playerHealth;
}

Vec3 game::CSplayerPawn::getFeetPos() {
	this->feetPos = Vec3{ 0.f, 0.f, 0.f };
	this->feetValid = false;
	if (this->pawn == 0)
		return this->feetPos;



	if (offsets.fields.oldOrigin != 0) {
		const Vec3 origin = mem.Read<Vec3>(this->pawn + offsets.fields.oldOrigin);
		if (IsPlausiblePosition(origin)) {
			this->feetPos = origin;
			this->feetValid = true;
			return this->feetPos;
		}
	}


	if (offsets.fields.gameSceneNode != 0 && offsets.fields.sceneNodeAbsOrigin != 0) {
		const uintptr_t sceneNode = mem.Read<uintptr_t>(this->pawn + offsets.fields.gameSceneNode);
		if (sceneNode != 0) {
			const Vec3 absOrigin = mem.Read<Vec3>(sceneNode + offsets.fields.sceneNodeAbsOrigin);
			if (IsPlausiblePosition(absOrigin)) {
				this->feetPos = absOrigin;
				this->feetValid = true;
				return this->feetPos;
			}
		}
	}


	static bool loggedInvalid = false;
	if (!loggedInvalid) {
		loggedInvalid = true;
		LogRave(std::format("getFeetPos: no valid origin (oldOrigin/sceneNodeAbsOrigin invalid) pawn=0x{:X}", this->pawn));
	}
	return this->feetPos;
}

Vec3 game::CSplayerPawn::getEyePos() {
	this->eyeValid = false;
	this->eyePos = Vec3{ 0.f, 0.f, 0.f };
	const Vec3 feet = this->getFeetPos();
	Vec3 viewOffset{ 0.f, 0.f, 64.f };
	if (this->pawn != 0 && offsets.fields.viewOffset != 0) {
		const Vec3 read = mem.Read<Vec3>(this->pawn + offsets.fields.viewOffset);
		if (std::isfinite(read.x) && std::isfinite(read.y) && std::isfinite(read.z) &&
			std::fabs(read.x) < 64.f && std::fabs(read.y) < 64.f && read.z > 0.f && read.z < 128.f) {
			viewOffset = read;
		}
	}


	Vec3 origin = feet;
	bool haveOrigin = this->feetValid;
	if (this->pawn != 0 && offsets.fields.gameSceneNode != 0 && offsets.fields.sceneNodeAbsOrigin != 0) {
		const uintptr_t sceneNode = mem.Read<uintptr_t>(this->pawn + offsets.fields.gameSceneNode);
		if (sceneNode != 0) {
			const Vec3 absOrigin = mem.Read<Vec3>(sceneNode + offsets.fields.sceneNodeAbsOrigin);
			if (IsPlausiblePosition(absOrigin)) {
				origin = absOrigin;
				haveOrigin = true;
			}
		}
	}
	if (!haveOrigin)
		return this->eyePos;
	this->eyePos.x = origin.x + viewOffset.x;
	this->eyePos.y = origin.y + viewOffset.y;
	this->eyePos.z = origin.z + viewOffset.z;
	this->eyeValid = true;
	return this->eyePos;
}

uint32_t game::CSplayerPawn::getFlags() {
	this->flags = 0;
	if (this->pawn != 0 && offsets.fields.flags != 0)
		this->flags = mem.Read<uint32_t>(this->pawn + offsets.fields.flags);
	return this->flags;
}

Vec2 game::CSplayerPawn::getViewAngles() {
	this->viewAngles = mem.Read<Vec2>(this->pawn + offsets.fields.eyeAngles);
	return this->viewAngles;
}

Vec3 game::CSplayerPawn::getHeadPos() {
	this->headPos = Vec3{ 0.f, 0.f, 0.f };
	this->headValid = false;


	if (this->BonePosList.size() > static_cast<size_t>(head)) {
		const Vec3& bone = this->BonePosList[head].Pos;
		if (IsPlausiblePosition(bone)) {
			this->headPos = bone;
			this->headValid = true;
			return this->headPos;
		}
	}


	if (this->pawn != 0 && offsets.fields.gameSceneNode != 0 && offsets.fields.sceneNodeAbsOrigin != 0) {
		const uintptr_t sceneNode = mem.Read<uintptr_t>(this->pawn + offsets.fields.gameSceneNode);
		if (sceneNode != 0) {
			const Vec3 absOrigin = mem.Read<Vec3>(sceneNode + offsets.fields.sceneNodeAbsOrigin);
			if (IsPlausiblePosition(absOrigin)) {

				this->headPos = absOrigin + Vec3{ 0.f, 0.f, 72.f };
				this->headValid = true;
				return this->headPos;
			}
		}
	}


	if (!this->feetValid)
		this->getFeetPos();
	if (this->feetValid) {
		this->headPos = this->feetPos + Vec3{ 0.f, 0.f, 72.f };
		this->headValid = true;
		return this->headPos;
	}

	return this->headPos;
}

int game::CSplayerPawn::getCrosshairEntityId() {
	this->crossHairID = mem.Read<int>(this->pawn + offsets.fields.idEntIndex);
	return this->crossHairID;
}

uint64_t game::CSplayerPawn::getSpotted() {
	this->spotted = mem.Read<uint64_t>(this->pawn + offsets.fields.spottedState + offsets.fields.spottedByMask);
	return this->spotted;
}

std::string game::CSplayerController::getName() {
	const uintptr_t namePtr = mem.Read<uintptr_t>(this->controller + offsets.fields.playerName);
	if (namePtr != 0) {
		char buffer[64]{};
		mem.ReadRaw(namePtr, buffer, sizeof(buffer) - 1);
		this->name = buffer;
	}
	else {
		this->name = "unknown";
	}
	return this->name;
}

bool game::isLocalCrouching() {
	if (offsets.localPawn == 0 || offsets.fields.movementServices == 0 || offsets.fields.ducked == 0)
		return false;

	const uintptr_t localPawn = mem.Read<uintptr_t>(offsets.localPawn);
	if (localPawn == 0)
		return false;

	const uintptr_t services = mem.Read<uintptr_t>(localPawn + offsets.fields.movementServices);
	if (services == 0)
		return false;

	return mem.Read<unsigned char>(services + offsets.fields.ducked) != 0;
}

	bool game::CSplayerPawn::updateBones(const Matrix& viewMatrix) {
	this->BonePosList.clear();
	if (this->pawn == 0)
		return false;


	const uintptr_t sceneNode = mem.Read<uintptr_t>(this->pawn + offsets.fields.gameSceneNode);
	if (sceneNode != 0) {
		const uintptr_t boneArrayPtr = mem.Read<uintptr_t>(sceneNode + offsets.fields.modelState + 0x80);
		if (boneArrayPtr != 0) {
			BoneJointData bones[30]{};
			if (mem.ReadRaw(boneArrayPtr, bones, sizeof(bones))) {
				this->BonePosList.reserve(30);
				for (const BoneJointData& bone : bones) {
					BoneJointPos entry;
					entry.Pos = bone.Pos;
					entry.IsVisible = WorldToScreen(bone.Pos, entry.ScreenPos, viewMatrix.VMatrix);
					this->BonePosList.push_back(entry);
				}
				if (!this->BonePosList.empty())
					return true;
			}
		}
		LogRave("updateBones: primary method failed (modelState read error)");
	}

	LogRave("updateBones: could not read bone array, BonePosList will be empty");
	return false;
}

namespace {
	bool g_conVarTableBuilt = false;
	std::unordered_map<std::string, uintptr_t> g_conVarCache;

	bool IsValidConVarNameChar(char c) {
		return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
			(c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.';
	}

	bool ReadConVarName(uintptr_t cvarAddr, uintptr_t nameOffset, std::string& outName) {
		if (cvarAddr < 0x10000 || cvarAddr >= 0x00007FFFFFFF0000ULL)
			return false;
		uintptr_t strPtr = 0;
		if (!mem.TryRead<uintptr_t>(cvarAddr + nameOffset, strPtr))
			return false;
		if (strPtr < 0x10000 || strPtr >= 0x00007FFFFFFF0000ULL)
			return false;

		char buf[96]{};
		if (!mem.ReadRaw(strPtr, buf, sizeof(buf) - 1))
			return false;
		buf[sizeof(buf) - 1] = '\0';

		size_t len = 0;
		while (buf[len] != '\0') {
			if (!IsValidConVarNameChar(buf[len]))
				return false;
			++len;
			if (len >= sizeof(buf) - 1)
				return false;
		}
		if (len < 2)
			return false;
		outName.assign(buf, len);
		return true;
	}

	struct ConVarScanResult {
		std::unordered_map<std::string, uintptr_t> map;
		bool sawKnown = false;
		uintptr_t elementsPtr = 0;
		size_t stride = 0;
		const char* mode = "";
	};

	ConVarScanResult ScanPointerTable(uintptr_t elementsPtr, size_t maxCount, size_t stride, uintptr_t nameOffset, uintptr_t knownCvar) {
		ConVarScanResult res{};
		if (elementsPtr < 0x10000 || elementsPtr >= 0x00007FFFFFFF0000ULL)
			return res;

		constexpr size_t kProbeCount = 64;
		std::vector<uint8_t> probeBuf(kProbeCount * stride);
		if (!mem.ReadRaw(elementsPtr, probeBuf.data(), probeBuf.size()))
			return res;

		int validProbe = 0;
		std::string tmpName;
		for (size_t i = 0; i < kProbeCount; ++i) {
			uintptr_t entry = 0;
			std::memcpy(&entry, probeBuf.data() + i * stride, sizeof(entry));
			if (entry == 0)
				continue;
			if (knownCvar != 0 && entry == knownCvar)
				res.sawKnown = true;
			if (ReadConVarName(entry, nameOffset, tmpName))
				++validProbe;
		}
		if (validProbe < 8 && !res.sawKnown)
			return res;

		constexpr size_t kChunkEntries = 256;
		std::vector<uint8_t> chunkBuf(kChunkEntries * stride);
		res.map.reserve(4096);

		size_t consecutiveMiss = 0;
		for (size_t base = 0; base < maxCount; base += kChunkEntries) {
			const size_t count = std::min(kChunkEntries, maxCount - base);
			const size_t bytes = count * stride;
			if (!mem.ReadRaw(elementsPtr + base * stride, chunkBuf.data(), bytes)) {
				for (size_t i = 0; i < count; ++i) {
					uintptr_t entry = 0;
					if (!mem.TryRead<uintptr_t>(elementsPtr + (base + i) * stride, entry))
						break;
					if (entry != 0 && ReadConVarName(entry, nameOffset, tmpName)) {
						if (knownCvar != 0 && entry == knownCvar)
							res.sawKnown = true;
						res.map.try_emplace(tmpName, entry);
						consecutiveMiss = 0;
					}
					else if (++consecutiveMiss > 1024) {
						break;
					}
				}
				break;
			}

			for (size_t i = 0; i < count; ++i) {
				uintptr_t entry = 0;
				std::memcpy(&entry, chunkBuf.data() + i * stride, sizeof(entry));
				if (entry != 0 && ReadConVarName(entry, nameOffset, tmpName)) {
					if (knownCvar != 0 && entry == knownCvar)
						res.sawKnown = true;
					res.map.try_emplace(tmpName, entry);
					consecutiveMiss = 0;
				}
				else if (++consecutiveMiss > 1024) {
					break;
				}
			}
			if (consecutiveMiss > 1024)
				break;
		}

		res.elementsPtr = elementsPtr;
		res.stride = stride;
		res.mode = "ptr-array";
		return res;
	}

	ConVarScanResult ScanInlinePoolAround(uintptr_t knownCvar, uintptr_t nameOffset) {
		ConVarScanResult res{};
		if (knownCvar == 0)
			return res;


		size_t detectedStride = 0;
		std::string name;
		for (size_t stride = 0x48; stride <= 0xC0; stride += 8) {
			int hits = 0;
			for (int k = 1; k <= 4; ++k) {
				if (ReadConVarName(knownCvar + stride * k, nameOffset, name))
					++hits;
				if (knownCvar > stride * k && ReadConVarName(knownCvar - stride * k, nameOffset, name))
					++hits;
			}
			if (hits >= 5) {
				detectedStride = stride;
				break;
			}
		}
		if (detectedStride == 0)
			return res;

		res.map.reserve(4096);
		res.sawKnown = true;
		res.elementsPtr = knownCvar;
		res.stride = detectedStride;
		res.mode = "inline-pool";


		size_t miss = 0;
		for (size_t step = 1; step < 12000 && miss < 32; ++step) {
			if (knownCvar <= detectedStride * step)
				break;
			const uintptr_t addr = knownCvar - detectedStride * step;
			if (ReadConVarName(addr, nameOffset, name)) {
				res.map.try_emplace(name, addr);
				miss = 0;
			}
			else {
				++miss;
			}
		}

		miss = 0;
		for (size_t step = 0; step < 12000 && miss < 32; ++step) {
			const uintptr_t addr = knownCvar + detectedStride * step;
			if (ReadConVarName(addr, nameOffset, name)) {
				res.map.try_emplace(name, addr);
				miss = 0;
			}
			else {
				++miss;
			}
		}
		return res;
	}

	void BuildConVarTableOnce(uintptr_t sensitivityAddr) {
		if (g_conVarTableBuilt)
			return;
		g_conVarTableBuilt = true;

		uintptr_t knownSensCvar = 0;
		uintptr_t detectedNameOffset = 0;
		if (sensitivityAddr != 0 && mem.TryRead<uintptr_t>(sensitivityAddr, knownSensCvar) && knownSensCvar != 0) {
			std::string checkName;
			for (uintptr_t off : { uintptr_t(0x00), uintptr_t(0x08), uintptr_t(0x10) }) {
				if (ReadConVarName(knownSensCvar, off, checkName) && checkName == "sensitivity") {
					detectedNameOffset = off;
					g_conVarCache.try_emplace("sensitivity", knownSensCvar);
					break;
				}
			}
		}

		ConVarScanResult best{};
		auto consider = [&](ConVarScanResult&& cand) {
			if (cand.map.empty())
				return;
			const bool candHasVm = cand.map.find("viewmodel_fov") != cand.map.end();
			const bool bestHasVm = best.map.find("viewmodel_fov") != best.map.end();
			if (candHasVm && !bestHasVm) {
				best = std::move(cand);
				return;
			}
			if (!candHasVm && bestHasVm)
				return;
			if (cand.sawKnown && !best.sawKnown) {
				best = std::move(cand);
				return;
			}
			if (cand.sawKnown == best.sawKnown && cand.map.size() > best.map.size())
				best = std::move(cand);
		};


		if (knownSensCvar != 0)
			consider(ScanInlinePoolAround(knownSensCvar, detectedNameOffset));


		if (mem.processId == ::GetCurrentProcessId()) {
			HMODULE tier0 = ::GetModuleHandleW(L"tier0.dll");
			using CreateInterfaceFn = void* (*)(const char* name, int* returnCode);
			auto createInterface = tier0 ? reinterpret_cast<CreateInterfaceFn>(::GetProcAddress(tier0, "CreateInterface")) : nullptr;
			int rc = 0;
			void* cvarIface = createInterface ? createInterface("VEngineCvar007", &rc) : nullptr;
			if (cvarIface != nullptr) {
				const uintptr_t ifaceAddr = reinterpret_cast<uintptr_t>(cvarIface);
				for (uintptr_t off = 0x10; off <= 0x200; off += 8) {
					uintptr_t candPtr = 0;
					if (!mem.TryRead<uintptr_t>(ifaceAddr + off, candPtr))
						continue;
					if (candPtr < 0x10000 || candPtr >= 0x00007FFFFFFF0000ULL)
						continue;

					for (size_t stride : { size_t(16), size_t(8), size_t(24), size_t(32) })
						consider(ScanPointerTable(candPtr, 16384, stride, detectedNameOffset, knownSensCvar));


					for (uintptr_t subOff : { uintptr_t(0x00), uintptr_t(0x08), uintptr_t(0x10), uintptr_t(0x18) }) {
						uintptr_t subPtr = 0;
						if (!mem.TryRead<uintptr_t>(candPtr + subOff, subPtr))
							continue;
						if (subPtr < 0x10000 || subPtr >= 0x00007FFFFFFF0000ULL)
							continue;
						for (size_t stride : { size_t(16), size_t(8) })
							consider(ScanPointerTable(subPtr, 16384, stride, detectedNameOffset, knownSensCvar));
					}
				}
			}
		}

		if (!best.map.empty()) {
			g_conVarCache = std::move(best.map);
			const bool hasVm = g_conVarCache.find("viewmodel_fov") != g_conVarCache.end();
			LogRave(std::format("offsets: CCvar indexed {} convars (mode={} ptr=0x{:X} stride={} nameOff=0x{:X} known={} vmFov={})",
				g_conVarCache.size(), best.mode, best.elementsPtr, best.stride, detectedNameOffset,
				best.sawKnown ? 1 : 0, hasVm ? 1 : 0));
		}
		else {
			LogRave(std::format("offsets: CCvar table not matched (knownSens=0x{:X}); negative-caching to avoid frame lag",
				knownSensCvar));
		}
	}
}

uintptr_t game::baseOffsets::ConVarValueOffset() const noexcept {
	return sensitivityValue != 0 ? sensitivityValue : 0x58;
}

uintptr_t game::baseOffsets::FindConVar(const char* name) {
	if (name == nullptr || name[0] == '\0')
		return 0;

	if (!g_conVarTableBuilt)
		BuildConVarTableOnce(sensitivity);

	const auto it = g_conVarCache.find(name);
	return it != g_conVarCache.end() ? it->second : 0;
}

bool game::baseOffsets::GetConVarFloat(uintptr_t convar, float& outValue) const {
	if (convar == 0)
		return false;
	return mem.TryRead<float>(convar + ConVarValueOffset(), outValue);
}

bool game::baseOffsets::GetConVarInt(uintptr_t convar, int& outValue) const {
	if (convar == 0)
		return false;
	return mem.TryRead<int>(convar + ConVarValueOffset(), outValue);
}

bool game::baseOffsets::SetConVarFloat(uintptr_t convar, float value) const {
	if (convar == 0)
		return false;
	return mem.Write<float>(convar + ConVarValueOffset(), value);
}

bool game::baseOffsets::SetConVarInt(uintptr_t convar, int value) const {
	if (convar == 0)
		return false;
	return mem.Write<int>(convar + ConVarValueOffset(), value);
}
