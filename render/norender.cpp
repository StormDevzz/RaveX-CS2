#include "norender.hpp"

#include <chrono>
#include <cstring>
#include <format>

#include "log.hpp"
#include "memory_utils.hpp"
#include "offsets.hpp"
#include "options.hpp"

namespace {
	struct SmokeCacheEntry {
		uintptr_t entity = 0;
		uintptr_t identity = 0;
		int index = 0;
	};
	constexpr size_t kMaxCachedSmokes = 16;



	struct ManagedIntConVar {
		const char* name = nullptr;
		int targetValue = 0;
		uintptr_t addr = 0;
		bool resolved = false;
		bool applied = false;
		bool hasOriginal = false;
		int originalValue = 0;

		void sync(bool enabled) {
			if (enabled) {
				if (!resolved) {
					resolved = true;
					addr = offsets.FindConVar(name);
					if (addr != 0)
						LogRave(std::format("norender: resolved {} = 0x{:X}", name, addr));
					else
						LogRave(std::format("norender: {} not found (cached miss)", name));
				}
				if (addr == 0)
					return;
				if (!applied) {
					if (!hasOriginal)
						hasOriginal = offsets.GetConVarInt(addr, originalValue);
					offsets.SetConVarInt(addr, targetValue);
					applied = true;
				}
			}
			else if (applied) {
				if (addr != 0 && hasOriginal)
					offsets.SetConVarInt(addr, originalValue);
				applied = false;
			}
		}

		void restore() {
			sync(false);
		}
	};

	struct ManagedFloatConVar {
		const char* name = nullptr;
		float targetValue = 0.f;
		uintptr_t addr = 0;
		bool resolved = false;
		bool applied = false;
		bool hasOriginal = false;
		float originalValue = 0.f;

		void sync(bool enabled) {
			if (enabled) {
				if (!resolved) {
					resolved = true;
					addr = offsets.FindConVar(name);
					if (addr != 0)
						LogRave(std::format("norender: resolved {} = 0x{:X}", name, addr));
					else
						LogRave(std::format("norender: {} not found (cached miss)", name));
				}
				if (addr == 0)
					return;
				if (!applied) {
					if (!hasOriginal)
						hasOriginal = offsets.GetConVarFloat(addr, originalValue);
					offsets.SetConVarFloat(addr, targetValue);
					applied = true;
				}
			}
			else if (applied) {
				if (addr != 0 && hasOriginal)
					offsets.SetConVarFloat(addr, originalValue);
				applied = false;
			}
		}

		void restore() {
			sync(false);
		}
	};

	ManagedIntConVar g_cvFogEnable{ "fog_enable", 0 };
	ManagedIntConVar g_cvFogOverride{ "fog_override", 1 };
	ManagedIntConVar g_cvPostProcess{ "mat_postprocess_enable", 0 };
	ManagedIntConVar g_cvShadows{ "r_shadows", 0 };
	ManagedIntConVar g_cvCSM{ "cl_csm_cascade_count", 0 };
	ManagedIntConVar g_cvRagdoll{ "cl_ragdoll_enable", 0 };
	ManagedIntConVar g_cvPhysRagdoll{ "phys_ragdoll", 0 };
	ManagedIntConVar g_cvSky{ "r_sky", 0 };
	ManagedFloatConVar g_cvLOD{ "cl_lod", 2.0f };
}

void applyNoFlash(uintptr_t localPawn) {
	if (!menu::bEnableNoFlash || localPawn == 0)
		return;

	const auto& f = offsets.fields;
	const float duration = f.flashDuration != 0 ? mem.Read<float>(localPawn + f.flashDuration) : 0.f;
	const float overlay = f.flashOverlayAlpha != 0 ? mem.Read<float>(localPawn + f.flashOverlayAlpha) : 0.f;
	if (duration <= 0.f && overlay <= 0.f)
		return;

	const float maxAlpha = f.flashMaxAlpha != 0 ? mem.Read<float>(localPawn + f.flashMaxAlpha) : 0.f;
	const float bangTime = f.flashBangTime != 0 ? mem.Read<float>(localPawn + f.flashBangTime) : 0.f;

	bool wrote = false;
	auto zeroField = [&](uintptr_t offset, float value) {
		if (offset != 0 && value != 0.f && mem.Write<float>(localPawn + offset, 0.f))
			wrote = true;
	};
	zeroField(f.flashDuration, duration);
	zeroField(f.flashOverlayAlpha, overlay);
	zeroField(f.flashMaxAlpha, maxAlpha);
	zeroField(f.flashBangTime, bangTime);

	if (wrote) {
		static auto lastLog = std::chrono::steady_clock::now() - std::chrono::seconds(5);
		const auto now = std::chrono::steady_clock::now();
		if (now - lastLog >= std::chrono::seconds(1)) {
			lastLog = now;
			LogRave(std::format("noflash: cleared flash dur={:.2f} overlay={:.2f} max={:.2f} bang={:.2f}",
				duration, overlay, maxAlpha, bangTime));
		}
	}
}

void applyNoSmoke() {
	if (!menu::bEnableNoSmoke)
		return;

	const auto& f = offsets.fields;
	if (offsets.entityList == 0 || f.entityIdentity == 0 || f.designerName == 0 || f.smokeDidEffect == 0)
		return;

	static SmokeCacheEntry cache[kMaxCachedSmokes]{};
	static size_t cacheCount = 0;
	static auto lastScan = std::chrono::steady_clock::now() - std::chrono::seconds(5);
	static auto lastPatchLog = std::chrono::steady_clock::now() - std::chrono::seconds(5);
	const auto now = std::chrono::steady_clock::now();

	auto patchEntity = [&](const SmokeCacheEntry& entry) {
		if (mem.Read<unsigned char>(entry.entity + f.smokeDidEffect) != 0)
			return false;
		return mem.Write<unsigned char>(entry.entity + f.smokeDidEffect, 1);
	};

	for (size_t i = 0; i < cacheCount; ) {
		const SmokeCacheEntry entry = cache[i];
		const uintptr_t identity = mem.Read<uintptr_t>(entry.entity + f.entityIdentity);
		if (identity == 0 || identity != entry.identity) {
			LogRave(std::format("nosmoke: entity gone idx={} entity=0x{:X}", entry.index, entry.entity));
			cache[i] = cache[cacheCount - 1];
			cache[cacheCount - 1] = SmokeCacheEntry{};
			--cacheCount;
			continue;
		}
		if (patchEntity(entry) && now - lastPatchLog >= std::chrono::seconds(1)) {
			lastPatchLog = now;
			LogRave(std::format("nosmoke: patched idx={} entity=0x{:X}", entry.index, entry.entity));
		}
		++i;
	}

	if (now - lastScan < std::chrono::milliseconds(150))
		return;
	lastScan = now;

	for (uint32_t index = 1; index < 1024 && cacheCount < kMaxCachedSmokes; ++index) {
		bool cached = false;
		for (size_t c = 0; c < cacheCount; ++c) {
			if (cache[c].index == static_cast<int>(index)) {
				cached = true;
				break;
			}
		}
		if (cached)
			continue;

		const uintptr_t entity = offsets.getEntityByIndex(index);
		if (entity == 0)
			continue;
		const uintptr_t identity = mem.Read<uintptr_t>(entity + f.entityIdentity);
		if (identity == 0)
			continue;
		const uintptr_t namePtr = mem.Read<uintptr_t>(identity + f.designerName);
		if (namePtr == 0)
			continue;

		char name[32]{};
		if (!mem.ReadRaw(namePtr, name, sizeof(name) - 1))
			continue;
		name[sizeof(name) - 1] = '\0';
		if (std::strcmp(name, "smokegrenade_projectile") != 0)
			continue;

		SmokeCacheEntry& slot = cache[cacheCount++];
		slot.entity = entity;
		slot.identity = identity;
		slot.index = static_cast<int>(index);
		LogRave(std::format("nosmoke: found smokegrenade_projectile idx={} entity=0x{:X}", index, entity));
		if (patchEntity(slot))
			LogRave(std::format("nosmoke: patched idx={} entity=0x{:X}", index, entity));
	}
}

void applyNoRender() {

	g_cvFogEnable.sync(menu::bEnableNoFog);
	g_cvFogOverride.sync(menu::bEnableNoFog);
	g_cvPostProcess.sync(menu::bEnableDisablePostProcessing);
	g_cvShadows.sync(menu::bEnableNoShadows);
	g_cvCSM.sync(menu::bEnableNoShadows);
	g_cvRagdoll.sync(menu::bEnableNoRagdolls);
	g_cvPhysRagdoll.sync(menu::bEnableNoRagdolls);
	g_cvSky.sync(menu::bEnableNoSky);
	g_cvLOD.sync(menu::bEnableLowPolyModels);
}

void restoreNoRender() {
	g_cvFogEnable.restore();
	g_cvFogOverride.restore();
	g_cvPostProcess.restore();
	g_cvShadows.restore();
	g_cvCSM.restore();
	g_cvRagdoll.restore();
	g_cvPhysRagdoll.restore();
	g_cvSky.restore();
	g_cvLOD.restore();
}
