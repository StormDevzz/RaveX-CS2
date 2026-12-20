#include "movement.hpp"

#include <Windows.h>
#include <chrono>

#include "log.hpp"
#include "memory_utils.hpp"
#include "offsets.hpp"
#include "options.hpp"

namespace {
	constexpr DWORD kBhopHoldMs = 30;

	bool s_bhopActive = false;
	bool s_bhopKeyDown = false;
	std::chrono::steady_clock::time_point s_bhopKeyDownAt{};

	static void sendKey(int vk, bool down) {
		INPUT input{};
		input.type = INPUT_KEYBOARD;
		input.ki.wVk = static_cast<WORD>(vk);
		input.ki.dwFlags = down ? 0 : KEYEVENTF_KEYUP;
		SendInput(1, &input, sizeof(INPUT));
	}
}

void startBhop(uintptr_t localPawn) {
	const auto now = std::chrono::steady_clock::now();
	if (!s_bhopActive) {
		s_bhopActive = true;
		s_bhopKeyDown = false;
		LogRave("bhop start");
	}

	if (s_bhopKeyDown) {
		if (now - s_bhopKeyDownAt >= std::chrono::milliseconds(kBhopHoldMs)) {
			sendKey(VK_SPACE, false);
			s_bhopKeyDown = false;
		}
		return;
	}

	if ((GetAsyncKeyState(VK_SPACE) & 0x8000) != 0)
		return;

	if (localPawn == 0 || offsets.fields.flags == 0)
		return;

	const uint32_t flags = mem.Read<uint32_t>(localPawn + offsets.fields.flags);
	const bool onGround = (flags & 1u) != 0;
	if (onGround) {
		sendKey(VK_SPACE, true);
		s_bhopKeyDown = true;
		s_bhopKeyDownAt = now;
	}
}

void stopBhop() {
	if (s_bhopKeyDown) {
		sendKey(VK_SPACE, false);
		s_bhopKeyDown = false;
	}
	if (s_bhopActive) {
		s_bhopActive = false;
		LogRave("bhop stop");
	}
}
