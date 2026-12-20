#include "freelook.hpp"

#include <chrono>
#include <cmath>
#include <cstdint>
#include <format>

#include "log.hpp"
#include "offsets.hpp"
#include "options.hpp"

namespace {
	struct CamFloatVar {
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
				LogRave(std::format("freelook: resolved {} = 0x{:X} orig={:.2f}", name, addr, originalValue));
			}
			else {
				LogRave(std::format("freelook: {} not found", name));
			}
		}

		void apply(float value) {
			resolve();
			if (addr == 0)
				return;
			float cur = 0.f;
			if (!offsets.GetConVarFloat(addr, cur) || std::fabs(cur - value) > 0.01f)
				offsets.SetConVarFloat(addr, value);
		}

		void restore() {
			if (addr != 0 && hasOriginal)
				offsets.SetConVarFloat(addr, originalValue);
		}
	};

	struct CamIntVar {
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
				LogRave(std::format("freelook: resolved {} = 0x{:X} orig={}", name, addr, originalValue));
			}
			else {
				LogRave(std::format("freelook: {} not found", name));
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



	CamIntVar   g_cvCamCommand{ "cam_command" };
	CamFloatVar g_cvDist{ "cam_idealdist" };
	CamFloatVar g_cvYaw{ "cam_idealyaw" };
	CamFloatVar g_cvPitch{ "cam_idealpitch" };
	CamIntVar   g_cvCollision{ "cam_collision" };
	CamIntVar   g_cvSvCheats{ "sv_cheats" };

	bool g_freeLookActive = false;
	auto g_lastSync = std::chrono::steady_clock::now() - std::chrono::seconds(5);
}

void applyFreeLook(uintptr_t localPawn, int localHealth) {
	const bool shouldBeActive = menu::bEnableFreeLook && localPawn != 0 && localHealth > 0;
	if (!shouldBeActive) {
		if (g_freeLookActive) {
			restoreFreeLook();
			g_freeLookActive = false;
		}
		return;
	}

	const auto now = std::chrono::steady_clock::now();
	if (!g_freeLookActive) {
		g_freeLookActive = true;
		g_cvSvCheats.resolve();
		int cheatsVal = 0;
		const bool haveCheats = g_cvSvCheats.addr != 0 && offsets.GetConVarInt(g_cvSvCheats.addr, cheatsVal);
		LogRave(std::format("freelook: activate sv_cheats={}", haveCheats ? cheatsVal : -1));
		g_lastSync = now - std::chrono::seconds(1);
	}

	if (now - g_lastSync >= std::chrono::milliseconds(80)) {
		g_lastSync = now;
		g_cvDist.apply(options::freeLookDistance);
		g_cvYaw.apply(options::freeLookYaw);
		g_cvPitch.apply(options::freeLookPitch);
		g_cvCollision.apply(0);

		g_cvCamCommand.apply(1);
	}
}

void restoreFreeLook() {

	g_cvCamCommand.resolve();
	if (g_cvCamCommand.addr != 0)
		offsets.SetConVarInt(g_cvCamCommand.addr, 2);
	g_cvDist.restore();
	g_cvYaw.restore();
	g_cvPitch.restore();
	g_cvCollision.restore();
}
