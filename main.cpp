#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <cstdio>
#include <atomic>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <format>
#include <fstream>
#include <string>
#include <system_error>
#include <wininet.h>

#include "overlay.hpp"
#include "offsets.hpp"
#include "imgui.hpp"
#include "options.hpp"
#include "gui.hpp"
#include "cheat.hpp"
#include "aimbot.hpp"
#include "triggerbot.hpp"
#include "autoknife.hpp"
#include "movement.hpp"
#include "config.hpp"
#include "log.hpp"
#include "misc.hpp"
#include "hud.hpp"
#include "visuals.hpp"
#include "norender.hpp"
#include "handfov.hpp"
#include "freelook.hpp"

namespace {


	constexpr wchar_t kOffsetsUrl[] = L"https://raw.githubusercontent.com/Menalix/CS2-OFFSETS/main/offsets.json";
	constexpr wchar_t kClientUrl[] = L"https://raw.githubusercontent.com/Menalix/CS2-OFFSETS/main/client.dll.json";
	constexpr wchar_t kOffsetsUrlFallback[] = L"https://raw.githubusercontent.com/a2x/cs2-dumper/main/output/offsets.json";
	constexpr wchar_t kClientUrlFallback[] = L"https://raw.githubusercontent.com/a2x/cs2-dumper/main/output/client_dll.json";
	constexpr wchar_t kInstanceMutexName[] = L"Local\\RaveX_Overlay_SingleInstance";
	constexpr wchar_t kOverlayClass[] = L"RaveXOverlayWindowClass";

	HANDLE g_startEvent = nullptr;
	HANDLE g_workerThread = nullptr;
	HANDLE g_offsetsThread = nullptr;
	HANDLE g_instanceMutex = nullptr;
	HINSTANCE g_hInstance = nullptr;
	std::atomic<bool> g_offsetsReady{ false };
	std::atomic<bool> g_stopRequested{ false };
	std::atomic<DWORD> g_gameProcessId{ 0 };
	HWND g_menuReturnWindow = nullptr;
	HWND g_gameWindow = nullptr;

	void Log(const std::string& msg) {
		LogRave(msg);
	}

	bool IsCs2ImagePath(const wchar_t* path) {
		if (path == nullptr || *path == L'\0')
			return false;
		const wchar_t* name = wcsrchr(path, L'\\');
		name = name != nullptr ? name + 1 : path;
		return _wcsicmp(name, L"cs2.exe") == 0;
	}

	bool ProcessImageName(DWORD pid, wchar_t* buffer, DWORD size) {
		if (pid == GetCurrentProcessId()) {
			const DWORD length = GetModuleFileNameW(nullptr, buffer, size);
			return length > 0 && length < size;
		}

		HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
		if (process == nullptr)
			return false;

		DWORD length = size;
		const bool ok = QueryFullProcessImageNameW(process, 0, buffer, &length) != FALSE;
		CloseHandle(process);
		return ok;
	}
}



DWORD GetGameProcessId() {
	const DWORD cached = g_gameProcessId.load(std::memory_order_relaxed);
	if (cached != 0)
		return cached;

	wchar_t ownPath[MAX_PATH]{};
	if (ProcessImageName(GetCurrentProcessId(), ownPath, MAX_PATH) && IsCs2ImagePath(ownPath)) {
		g_gameProcessId.store(GetCurrentProcessId(), std::memory_order_relaxed);
		return GetCurrentProcessId();
	}

	struct EnumState {
		HWND sdl = nullptr;
		HWND fallback = nullptr;
		DWORD pid = 0;
	};
	EnumState state{};

	EnumWindows([](HWND hwnd, LPARAM lp) -> BOOL {
		auto* out = reinterpret_cast<EnumState*>(lp);
		if (!IsWindowVisible(hwnd) || IsIconic(hwnd))
			return TRUE;

		DWORD pid = 0;
		GetWindowThreadProcessId(hwnd, &pid);
		if (pid == 0)
			return TRUE;

		wchar_t path[MAX_PATH]{};
		if (!ProcessImageName(pid, path, MAX_PATH) || !IsCs2ImagePath(path))
			return TRUE;

		wchar_t className[64]{};
		if (GetClassNameW(hwnd, className, 64) == 0 || wcscmp(className, kOverlayClass) == 0)
			return TRUE;

		RECT client{};
		if (!GetClientRect(hwnd, &client) || client.right - client.left < 64 || client.bottom - client.top < 64)
			return TRUE;

		if (_wcsicmp(className, L"SDL_app") == 0) {
			out->sdl = hwnd;
			out->pid = pid;
			return FALSE;
		}
		if (out->fallback == nullptr) {
			out->fallback = hwnd;
			out->pid = pid;
		}
		return TRUE;
	}, reinterpret_cast<LPARAM>(&state));

	const DWORD pid = state.pid;
	if (pid != 0)
		g_gameProcessId.store(pid, std::memory_order_relaxed);
	return pid;
}

HWND GetGameWindowHandle() {
	if (g_gameWindow != nullptr && IsWindow(g_gameWindow) && g_gameWindow != overlay.hwnd)
		return g_gameWindow;
	return nullptr;
}

bool IsGameWindowForeground() {
	const DWORD gamePid = GetGameProcessId();
	if (gamePid == 0)
		return false;

	const HWND fg = GetForegroundWindow();
	if (fg == nullptr || fg == overlay.hwnd)
		return false;

	DWORD foregroundPid = 0;
	GetWindowThreadProcessId(fg, &foregroundPid);
	if (foregroundPid != gamePid)
		return false;

	wchar_t className[64]{};
	if (GetClassNameW(fg, className, 64) == 0 || wcscmp(className, kOverlayClass) == 0)
		return false;

	if (!IsWindowVisible(fg) || IsIconic(fg))
		return false;

	RECT client{};
	if (!GetClientRect(fg, &client) || client.right - client.left <= 0 || client.bottom - client.top <= 0)
		return false;

	g_gameWindow = fg;
	return true;
}

std::string GetForegroundDebugInfo() {
	const HWND fg = GetForegroundWindow();
	if (fg == nullptr)
		return "fg=none";

	DWORD pid = 0;
	GetWindowThreadProcessId(fg, &pid);
	wchar_t classNameW[64]{};
	GetClassNameW(fg, classNameW, 64);
	std::string className;
	for (const wchar_t* p = classNameW; *p != L'\0' && className.size() < 48; ++p)
		className.push_back(*p < 128 ? static_cast<char>(*p) : '?');

	const HWND game = GetGameWindowHandle();
	return std::format("hwnd=0x{:X} class={} pid={} self={} game=0x{:X} gamePid={} match={}",
		reinterpret_cast<uintptr_t>(fg), className, pid, GetCurrentProcessId(),
		reinterpret_cast<uintptr_t>(game), GetGameProcessId(), fg == game ? 1 : 0);
}

static HWND FindGameWindow() {
	const DWORD gamePid = GetGameProcessId();
	if (gamePid == 0)
		return nullptr;

	struct EnumState {
		DWORD pid = 0;
		HWND sdl = nullptr;
		HWND fallback = nullptr;
	};
	EnumState state{};
	state.pid = gamePid;

	EnumWindows([](HWND hwnd, LPARAM lp) -> BOOL {
		auto* out = reinterpret_cast<EnumState*>(lp);
		DWORD pid = 0;
		GetWindowThreadProcessId(hwnd, &pid);
		if (pid != out->pid)
			return TRUE;
		if (!IsWindowVisible(hwnd) || IsIconic(hwnd))
			return TRUE;

		wchar_t className[64]{};
		if (GetClassNameW(hwnd, className, 64) == 0)
			return TRUE;
		if (wcscmp(className, kOverlayClass) == 0)
			return TRUE;

		RECT client{};
		if (!GetClientRect(hwnd, &client) || client.right - client.left < 64 || client.bottom - client.top < 64)
			return TRUE;

		if (_wcsicmp(className, L"SDL_app") == 0) {
			out->sdl = hwnd;
			return FALSE;
		}
		if (out->fallback == nullptr)
			out->fallback = hwnd;
		return TRUE;
	}, reinterpret_cast<LPARAM>(&state));

	return state.sdl != nullptr ? state.sdl : state.fallback;
}


static void ForceForegroundWindow(HWND target) {
	if (target == nullptr || !IsWindow(target))
		return;
	if (GetForegroundWindow() == target)
		return;
	if (IsIconic(target))
		ShowWindow(target, SW_RESTORE);

	const HWND currentForeground = GetForegroundWindow();
	const DWORD selfThread = GetCurrentThreadId();
	const DWORD foregroundThread = currentForeground != nullptr ? GetWindowThreadProcessId(currentForeground, nullptr) : 0;
	const DWORD targetThread = GetWindowThreadProcessId(target, nullptr);

	bool attachedForeground = false;
	bool attachedTarget = false;
	if (foregroundThread != 0 && foregroundThread != selfThread)
		attachedForeground = AttachThreadInput(selfThread, foregroundThread, TRUE) != FALSE;
	if (targetThread != 0 && targetThread != selfThread && targetThread != foregroundThread)
		attachedTarget = AttachThreadInput(selfThread, targetThread, TRUE) != FALSE;

	BringWindowToTop(target);
	SetForegroundWindow(target);
	if (GetForegroundWindow() != target)
		SwitchToThisWindow(target, TRUE);
	if (GetForegroundWindow() == target)
		SetFocus(target);

	const bool ok = GetForegroundWindow() == target;

	if (attachedTarget)
		AttachThreadInput(selfThread, targetThread, FALSE);
	if (attachedForeground)
		AttachThreadInput(selfThread, foregroundThread, FALSE);

	Log(std::format("foreground -> 0x{:X} ok={}", reinterpret_cast<uintptr_t>(target), ok ? 1 : 0));
}

static bool FileUsable(const std::filesystem::path& path) {
	std::error_code ec;
	return std::filesystem::is_regular_file(path, ec) && !ec &&
		std::filesystem::file_size(path, ec) > 0 && !ec;
}

static bool OffsetsFilesReady() {
	return FileUsable(config.offsetsDir / L"offsetsDump.json") && FileUsable(config.offsetsDir / L"clientDump.json");
}

static bool DownloadToFile(const wchar_t* url, const std::filesystem::path& path) {
	HINTERNET inet = InternetOpenW(L"RaveX", INTERNET_OPEN_TYPE_DIRECT, nullptr, nullptr, 0);
	if (inet == nullptr)
		return false;

	DWORD timeoutMs = 15000;
	InternetSetOptionW(inet, INTERNET_OPTION_CONNECT_TIMEOUT, &timeoutMs, sizeof(timeoutMs));
	InternetSetOptionW(inet, INTERNET_OPTION_SEND_TIMEOUT, &timeoutMs, sizeof(timeoutMs));
	InternetSetOptionW(inet, INTERNET_OPTION_RECEIVE_TIMEOUT, &timeoutMs, sizeof(timeoutMs));

	bool ok = false;
	DWORD flags = INTERNET_FLAG_RELOAD | INTERNET_FLAG_NO_CACHE_WRITE;
	if (wcsncmp(url, L"https://", 8) == 0)
		flags |= INTERNET_FLAG_SECURE;
	HINTERNET request = InternetOpenUrlW(inet, url, nullptr, 0, flags, 0);
	if (request != nullptr) {
		DWORD status = 0;
		DWORD statusSize = sizeof(status);
		const bool httpOk = HttpQueryInfoW(request, HTTP_QUERY_STATUS_CODE | HTTP_QUERY_FLAG_NUMBER, &status, &statusSize, nullptr) != FALSE && status == 200;
		if (httpOk) {
			std::ofstream out(path, std::ios::binary | std::ios::trunc);
			if (out.is_open()) {
				char buffer[8192];
				bool readOk = true;
				while (true) {
					DWORD read = 0;
					if (!InternetReadFile(request, buffer, sizeof(buffer), &read)) {
						readOk = false;
						break;
					}
					if (read == 0)
						break;
					out.write(buffer, static_cast<std::streamsize>(read));
				}
				out.close();
				ok = readOk && !out.fail();
			}
		}
		InternetCloseHandle(request);
	}
	InternetCloseHandle(inet);

	if (!ok) {
		std::error_code ec;
		std::filesystem::remove(path, ec);
	}
	return ok;
}

static DWORD WINAPI OffsetsThread(LPVOID ) {
	Log("offsets thread start");

	if (!OffsetsFilesReady()) {
		Log("offsets not found, downloading from GitHub");
		bool downloaded = DownloadToFile(kOffsetsUrl, config.offsetsDir / L"offsetsDump.json")
			&& DownloadToFile(kClientUrl, config.offsetsDir / L"clientDump.json");
		if (!downloaded) {
			Log("primary offsets source failed, trying fallback");
			downloaded = DownloadToFile(kOffsetsUrlFallback, config.offsetsDir / L"offsetsDump.json")
				&& DownloadToFile(kClientUrlFallback, config.offsetsDir / L"clientDump.json");
		}
		if (!downloaded || !OffsetsFilesReady()) {
			Log("offsets download FAILED");
			return 0;
		}
		Log("offsets downloaded");
	}
	else {
		Log("offsets already present");
	}

	for (int attempt = 1; !g_stopRequested; ++attempt) {
		if (offsets.initialize()) {
			g_offsetsReady = true;
			Log("offsets initialized");
			return 0;
		}


		if (attempt <= 5 || attempt % 10 == 0)
			Log("offsets.initialize failed, retry " + std::to_string(attempt));
		for (int waited = 0; waited < 1000 && !g_stopRequested; waited += 100)
			Sleep(100);
	}
	return 0;
}

static void UpdateOverlayInteractivity(HWND hwnd, bool menuActive, bool& appliedMenuActive, bool& styleApplied) {
	if (styleApplied && menuActive == appliedMenuActive)
		return;

	LONG_PTR exStyle = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
	exStyle |= WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TOOLWINDOW;
	if (menuActive)
		exStyle &= ~WS_EX_TRANSPARENT;
	else
		exStyle |= WS_EX_TRANSPARENT;
	SetWindowLongPtrW(hwnd, GWL_EXSTYLE, exStyle);

	appliedMenuActive = menuActive;
	styleApplied = true;
}

static void FocusGameWindow() {
	HWND game = GetGameWindowHandle();
	if (game == nullptr) {
		g_gameProcessId.store(0, std::memory_order_relaxed);
		g_gameWindow = FindGameWindow();
		game = GetGameWindowHandle();
	}
	if (game != nullptr)
		ForceForegroundWindow(game);
	else if (g_menuReturnWindow != nullptr && IsWindow(g_menuReturnWindow))
		ForceForegroundWindow(g_menuReturnWindow);
}

static DWORD WINAPI RaveXWorker(LPVOID ) {
	WaitForSingleObject(g_startEvent, INFINITE);


	SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

	g_instanceMutex = CreateMutexW(nullptr, TRUE, kInstanceMutexName);
	if (g_instanceMutex == nullptr || GetLastError() == ERROR_ALREADY_EXISTS) {
		Log("another RaveX overlay is already running; refusing duplicate worker");
		if (g_instanceMutex != nullptr) {
			CloseHandle(g_instanceMutex);
			g_instanceMutex = nullptr;
		}
		return 0;
	}

	Log("worker start");
	Log("build v2.18 (fixed Movement icon, Chams flicker worker, ESP/Tracers behind camera, HitMark, instant-kill AimBot/Triggerbot headshots)");

	if (config.initialize())
		Log("config.initialize ok");
	else
		Log("config.initialize FAILED");

	g_gameWindow = FindGameWindow();
	if (g_gameWindow != nullptr)
		Log(std::format("game window found: 0x{:X}", reinterpret_cast<uintptr_t>(g_gameWindow)));
	else
		Log("game window not found yet");

	if (!overlay.CreateOverlay(g_hInstance)) {
		Log("CreateOverlay FAILED");
		return 0;
	}
	Log("overlay created");

	ImGui::CreateContext();
	SetupFonts();
	setImguiStyle();
	overlay.imguiInit();
	Log("imgui init, main loop start");

	g_offsetsThread = CreateThread(nullptr, 0, OffsetsThread, nullptr, 0, nullptr);

	MSG msg{};
	bool appliedMenuActive = false;
	bool styleApplied = false;
	auto lastGameSearch = std::chrono::steady_clock::now() - std::chrono::seconds(5);

	while (!overlay.done && !g_stopRequested) {
		while (::PeekMessageW(&msg, nullptr, 0U, 0U, PM_REMOVE)) {
			::TranslateMessage(&msg);
			::DispatchMessageW(&msg);

			if (msg.message == WM_QUIT) {
				overlay.done = true;
				break;
			}
		}

		if (overlay.done || g_stopRequested)
			break;

		if (GetAsyncKeyState(menu::bEndButton) & 1)
			break;

		if (GetAsyncKeyState(menu::bToggleButton) & 1) {
			const bool opening = !menu::bMenuVisible;
			menu::bMenuVisible = opening;
			if (opening) {
				stopBhop();
				stopStrafe();
				g_menuReturnWindow = GetForegroundWindow();
				ForceForegroundWindow(overlay.hwnd);
			}
			else {
				releaseAllClicks();
				ReleaseCapture();
				FocusGameWindow();
				g_menuReturnWindow = nullptr;
			}
			Log(std::string("menu toggled=") + (menu::bMenuVisible ? "true" : "false"));
		}


		const auto now = std::chrono::steady_clock::now();
		if (GetGameWindowHandle() == nullptr && now - lastGameSearch >= std::chrono::seconds(1)) {
			lastGameSearch = now;

			g_gameProcessId.store(0, std::memory_order_relaxed);
			g_gameWindow = FindGameWindow();
			if (g_gameWindow != nullptr)
				Log(std::format("game window found: 0x{:X} pid={}", reinterpret_cast<uintptr_t>(g_gameWindow), GetGameProcessId()));
		}

		overlay.MakeNewFrame();
		startMisc();

		const float dt = ImGui::GetIO().DeltaTime;
		const float targetAnim = menu::bMenuVisible ? 1.f : 0.f;

		const float animSpeed = 12.f;
		const float animK = 1.f - std::exp(-animSpeed * dt);
		menu::menuAnim += (targetAnim - menu::menuAnim) * animK;
		if (menu::menuAnim <= 0.001f)
			menu::menuAnim = 0.f;
		if (menu::menuAnim >= 0.999f)
			menu::menuAnim = 1.f;

		const bool menuActive = menu::IsMenuActive();
		UpdateOverlayInteractivity(overlay.hwnd, menuActive, appliedMenuActive, styleApplied);

		if (menuActive) {
			if (GetCapture() != overlay.hwnd)
				SetCapture(overlay.hwnd);
		}
		else if (GetCapture() == overlay.hwnd) {
			ReleaseCapture();
		}

		overlay.SyncToGameWindow(g_gameWindow);


		if (menu::menuAnim > 0.001f)
			guiStart();

		if (g_offsetsReady) {
			startCheat();
			drawHitMark();


			if (menu::bEnableMiscModule)
				drawFpsHud(g_miscFPS);
			if (menu::bEnableSessionTimer && isSessionTimerActive())
				drawSessionTimerHud(getSessionTimeString());
			if (menu::bEnableWatermark)
				drawWatermark();
		}
		else {
			const bool anyModule = menu::bEnableAim || menu::bEnableTriggerbot || menu::bEnableESP || menu::bEnableTracers ||
				menu::bEnableChams || menu::bEnableHandFov || menu::bEnableFreeLook || menu::bEnableShotLine || menu::bEnableNoFlash || menu::bEnableNoSmoke || menu::bEnableBHop ||
				menu::bEnableStrafe || menu::bEnableAntiAim || menu::bEnableAutoKnife || menu::bEnableAutoTwerk ||
				menu::bEnableNoSky || menu::bEnableNoFog || menu::bEnableNoShadows || menu::bEnableLowPolyModels ||
				menu::bEnableDisablePostProcessing || menu::bEnableNoRagdolls || menu::bEnableMiscModule || menu::bEnableSessionTimer ||
				menu::bEnableHitMark;
			static auto lastOffsetsLog = std::chrono::steady_clock::now() - std::chrono::seconds(5);
			const auto nowLog = std::chrono::steady_clock::now();
			if (anyModule && nowLog - lastOffsetsLog >= std::chrono::seconds(1)) {
				lastOffsetsLog = nowLog;
				LogRave("offsets: not ready yet, startCheat() blocked");
			}
		}

		tickTriggerbotClick();

		overlay.RenderGui();
	}

	Log("loop ended");
	stopAutoTwerk();
	stopBhop();
	stopStrafe();
	stopChamsWorker();
	restoreNoRender();
	restoreHandFov();
	restoreFreeLook();
	releaseAllClicks();
	overlay.ReleaseOverlay();

	if (g_offsetsThread != nullptr) {
		WaitForSingleObject(g_offsetsThread, 3000);
		CloseHandle(g_offsetsThread);
		g_offsetsThread = nullptr;
	}
	if (g_instanceMutex != nullptr) {
		CloseHandle(g_instanceMutex);
		g_instanceMutex = nullptr;
	}
	return 0;
}

BOOL APIENTRY DllMain(HINSTANCE hInstance, DWORD ul_reason_for_call, LPVOID lpReserved) {
	if (ul_reason_for_call == DLL_PROCESS_ATTACH) {
		g_hInstance = hInstance;
		DisableThreadLibraryCalls(hInstance);

		g_startEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
		if (g_startEvent != nullptr) {
			g_workerThread = CreateThread(nullptr, 0, RaveXWorker, nullptr, 0, nullptr);
			if (g_workerThread != nullptr)
				SetEvent(g_startEvent);
		}
	}
	else if (ul_reason_for_call == DLL_PROCESS_DETACH) {
		g_stopRequested.store(true);

		if (lpReserved == nullptr && g_workerThread != nullptr) {
			WaitForSingleObject(g_workerThread, 3000);
			CloseHandle(g_workerThread);
			g_workerThread = nullptr;
		}
	}

	return TRUE;
}
