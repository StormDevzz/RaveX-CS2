#include "misc.hpp"

#include <Windows.h>

#include <chrono>
#include <cmath>
#include <cstdio>
#include <format>
#include <string>

#include "log.hpp"
#include "memory_utils.hpp"
#include "offsets.hpp"
#include "options.hpp"

int g_miscFPS = 0;

static bool sessionActive = false;
static std::chrono::steady_clock::time_point sessionStart{};
static uintptr_t sessionPawn = 0;

void updateSessionTimer(uintptr_t localPawn, bool alive) {
	if (!menu::bEnableSessionTimer || !alive || localPawn == 0) {
		sessionActive = false;
		sessionPawn = 0;
		return;
	}

	const auto now = std::chrono::steady_clock::now();
	if (!sessionActive || localPawn != sessionPawn) {
		sessionStart = now;
		sessionPawn = localPawn;
		sessionActive = true;
	}
}

bool isSessionTimerActive() {
	return sessionActive;
}

std::string getSessionTimeString() {
	if (!sessionActive)
		return "00:00:00";

	const auto seconds = std::chrono::duration_cast<std::chrono::seconds>(
		std::chrono::steady_clock::now() - sessionStart).count();
	const int hours = static_cast<int>(seconds / 3600);
	const int minutes = static_cast<int>((seconds % 3600) / 60);
	const int secs = static_cast<int>(seconds % 60);

	char buf[16];
	std::snprintf(buf, sizeof(buf), "%02d:%02d:%02d", hours, minutes, secs);
	return buf;
}

void startMisc() {
	static long long frames = 0;
	static auto windowStart = std::chrono::steady_clock::now();
	++frames;
	const auto now = std::chrono::steady_clock::now();
	const auto elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(now - windowStart).count();
	if (elapsedMs >= 500) {
		g_miscFPS = static_cast<int>((frames * 1000LL) / elapsedMs);
		frames = 0;
		windowStart = now;
	}
}

static void sendKey(int vk, bool down) {
	INPUT input{};
	input.type = INPUT_KEYBOARD;
	input.ki.wVk = static_cast<WORD>(vk);
	input.ki.dwFlags = down ? 0 : KEYEVENTF_KEYUP;
	SendInput(1, &input, sizeof(INPUT));
}

static bool isCandidateKey(int vk) {
	if (vk < 0x08 || vk > 0xFE)
		return false;

	switch (vk) {
	case VK_TAB:
	case VK_BACK:
	case VK_ESCAPE:
	case VK_SPACE:
	case VK_LEFT:
	case VK_RIGHT:
	case VK_UP:
	case VK_DOWN:
	case VK_LWIN:
	case VK_RWIN:
	case VK_APPS:
	case VK_SNAPSHOT:
	case VK_SHIFT:
	case VK_LSHIFT:
	case VK_RSHIFT:
	case 'R':
	case 'F':
		return false;
	default:
		return true;
	}
}

static bool g_prevKey[256] = { false };
static bool g_prevDucked = false;
static auto g_lastDetect = std::chrono::steady_clock::now();

void updateCrouchKeyDetection() {
	if (!menu::bEnableAutoTwerk || menu::crouchKeyDetected)
		return;

	const bool ducked = game::isLocalCrouching();
	const auto now = std::chrono::steady_clock::now();
	if (now - g_lastDetect < std::chrono::milliseconds(16))
		return;
	g_lastDetect = now;

	if (ducked && !g_prevDucked) {
		for (int vk = 0x08; vk <= 0xFE; ++vk) {
			if (!isCandidateKey(vk))
				continue;

			const bool down = (GetAsyncKeyState(vk) & 0x8000) != 0;
			const bool prev = g_prevKey[vk];
			if (down && !prev) {
				menu::crouchKey = vk;
				menu::crouchKeyDetected = true;
				LogRave(std::format("autotwerk crouch key detected vk={}", vk));
				break;
			}
		}
	}

	for (int vk = 0; vk < 256; ++vk)
		g_prevKey[vk] = (GetAsyncKeyState(vk) & 0x8000) != 0;

	g_prevDucked = ducked;
}

static bool s_active = false;
static bool s_down = false;
static int s_key = 0x11;
static auto s_cycleStart = std::chrono::steady_clock::now();

void startAutoTwerk() {
	const auto now = std::chrono::steady_clock::now();
	updateCrouchKeyDetection();

	if (!s_active) {
		s_active = true;
		s_cycleStart = now;
		s_down = false;
		s_key = menu::crouchKey != 0 ? menu::crouchKey : 0x11;
		sendKey(s_key, false);
		LogRave(std::format("autotwerk start key={}", s_key));
	}

	const int vk = menu::crouchKey != 0 ? menu::crouchKey : 0x11;
	if (vk != s_key) {
		s_key = vk;
		sendKey(s_key, false);
		s_down = false;
		s_cycleStart = now;
	}

	const auto phase = std::chrono::duration_cast<std::chrono::milliseconds>(now - s_cycleStart).count() % 1600;
	const bool want = phase < 1200;

	if (want != s_down) {
		s_down = want;
		sendKey(s_key, want);
	}
}

void stopAutoTwerk() {
	if (!s_active)
		return;

	sendKey(s_key, false);
	s_down = false;
	s_active = false;
	LogRave("autotwerk stop");
}
