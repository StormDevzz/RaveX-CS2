#include "handfov.hpp"

#include <chrono>
#include <cmath>
#include <cstdint>
#include <format>

#include "log.hpp"
#include "offsets.hpp"
#include "options.hpp"

namespace {
	struct ViewmodelFloatVar {
		const char* name = nullptr;
		uintptr_t addr = 0;
		bool resolved = false;
		bool hasOriginal = false;
		float originalValue = 0.f;

		void resolve() {
			if (resolved)
				return;
			resolved = true;
			addr = offsets.FindConVar(name);
			if (addr != 0) {
				hasOriginal = offsets.GetConVarFloat(addr, originalValue);
				LogRave(std::format("handfov: resolved {} = 0x{:X} orig={:.2f}", name, addr, originalValue));
			}
			else {
				LogRave(std::format("handfov: {} not found", name));
			}
		}

		void apply(float value) {
			resolve();
			if (addr == 0)
				return;
			float cur = 0.f;
			if (!offsets.GetConVarFloat(addr, cur) || std::fabs(cur - value) > 0.005f)
				offsets.SetConVarFloat(addr, value);
		}

		void restore() {
			if (addr != 0 && hasOriginal)
				offsets.SetConVarFloat(addr, originalValue);
		}
	};

	struct ViewmodelIntVar {
		const char* name = nullptr;
		uintptr_t addr = 0;
		bool resolved = false;
		bool hasOriginal = false;
		int originalValue = 0;

		void resolve() {
			if (resolved)
				return;
			resolved = true;
			addr = offsets.FindConVar(name);
			if (addr != 0) {
				hasOriginal = offsets.GetConVarInt(addr, originalValue);
				LogRave(std::format("handfov: resolved {} = 0x{:X} orig={}", name, addr, originalValue));
			}
		}

		void apply(int value) {
			resolve();
			if (addr == 0)
				return;
			int cur = 0;
			if (!offsets.GetConVarInt(addr, cur) || cur != value)
				offsets.SetConVarInt(addr, value);
		}

		void restore() {
			if (addr != 0 && hasOriginal)
				offsets.SetConVarInt(addr, originalValue);
		}
	};

	ViewmodelFloatVar g_cvFov{ "viewmodel_fov" };
	ViewmodelFloatVar g_cvOffsetX{ "viewmodel_offset_x" };
	ViewmodelFloatVar g_cvOffsetY{ "viewmodel_offset_y" };
	ViewmodelFloatVar g_cvOffsetZ{ "viewmodel_offset_z" };
	ViewmodelIntVar   g_cvPreset{ "viewmodel_presetpos" };

	bool g_handFovActive = false;
	float g_lastFov = -1.f;
	float g_lastX = 999.f;
	float g_lastY = 999.f;
	float g_lastZ = 999.f;
	auto g_lastRefresh = std::chrono::steady_clock::now() - std::chrono::seconds(5);
}

void applyHandFov() {
	if (!menu::bEnableHandFov) {
		if (g_handFovActive) {
			restoreHandFov();
			g_handFovActive = false;
		}
		return;
	}

	const auto now = std::chrono::steady_clock::now();
	const bool changed = !g_handFovActive ||
		std::fabs(options::handFov - g_lastFov) > 0.005f ||
		std::fabs(options::handOffsetX - g_lastX) > 0.005f ||
		std::fabs(options::handOffsetY - g_lastY) > 0.005f ||
		std::fabs(options::handOffsetZ - g_lastZ) > 0.005f;


	if (!changed && now - g_lastRefresh < std::chrono::milliseconds(200))
		return;

	g_lastRefresh = now;
	g_handFovActive = true;
	g_lastFov = options::handFov;
	g_lastX = options::handOffsetX;
	g_lastY = options::handOffsetY;
	g_lastZ = options::handOffsetZ;


	g_cvPreset.apply(0);
	g_cvFov.apply(options::handFov);
	g_cvOffsetX.apply(options::handOffsetX);
	g_cvOffsetY.apply(options::handOffsetY);
	g_cvOffsetZ.apply(options::handOffsetZ);
}

void restoreHandFov() {
	g_cvFov.restore();
	g_cvOffsetX.restore();
	g_cvOffsetY.restore();
	g_cvOffsetZ.restore();
	g_cvPreset.restore();
}
