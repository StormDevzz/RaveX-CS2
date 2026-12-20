#include "autoknife.hpp"

#include <Windows.h>
#include <chrono>

#include "log.hpp"
#include "memory_utils.hpp"
#include "offsets.hpp"
#include "options.hpp"

namespace {
	uintptr_t g_autoKnifeTarget{ 0 };
}

void startAutoKnife(game::CSplayerPawn& localPlayerPawn) {
	if (localPlayerPawn.pawn == 0 || options::autoKnifeDistance <= 0)
		return;

	uintptr_t bestTarget = 0;
	float bestDist = static_cast<float>(options::autoKnifeDistance);

	constexpr int kMaxEntities = 64;
	for (short i = 1; i < kMaxEntities; ++i) {
		game::CSplayerController entityController;
		entityController.num = i;
		if (entityController.getController() == 0)
			continue;

		game::CSplayerPawn tempPawn{};
		tempPawn.value = entityController.get_CSPlayerPawn();
		tempPawn.pawn = 0;
		if (tempPawn.getPawn() == 0)
			continue;
		if (tempPawn.pawn == localPlayerPawn.pawn)
			continue;

		tempPawn.getPlayerHealth();
		if (tempPawn.playerHealth <= 0)
			continue;

		tempPawn.getTeamNum();
		if (tempPawn.teamNum == localPlayerPawn.teamNum)
			continue;

		tempPawn.getFeetPos();
		const float dx = localPlayerPawn.feetPos.x - tempPawn.feetPos.x;
		const float dy = localPlayerPawn.feetPos.y - tempPawn.feetPos.y;
		const float dz = localPlayerPawn.feetPos.z - tempPawn.feetPos.z;
		const float dist = std::sqrt(dx * dx + dy * dy + dz * dz);

		if (dist < bestDist) {
			bestDist = dist;
			bestTarget = tempPawn.pawn;
		}
	}

	if (bestTarget != 0 && bestTarget != g_autoKnifeTarget) {
		g_autoKnifeTarget = bestTarget;


		static auto lastKnifeSwitch = std::chrono::steady_clock::now();
		const auto now = std::chrono::steady_clock::now();
		if (now - lastKnifeSwitch >= std::chrono::milliseconds(200)) {
			lastKnifeSwitch = now;
			INPUT input{};
			input.type = INPUT_KEYBOARD;
			input.ki.wVk = 0x34;
			input.ki.dwFlags = 0;
			SendInput(1, &input, sizeof(INPUT));
			input.ki.dwFlags = KEYEVENTF_KEYUP;
			SendInput(1, &input, sizeof(INPUT));
		}
	}
	else if (bestTarget == 0) {
		g_autoKnifeTarget = 0;
	}
}
