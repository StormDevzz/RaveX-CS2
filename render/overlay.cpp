#include <d3d11.h>
#include <Windows.h>
#include <dwmapi.h>
#include <string>
#include "imgui_impl_dx11.hpp"
#include "imgui_impl_win32.hpp"
#include "overlay.hpp"
#include "gui.hpp"
#include "options.hpp"
#include "log.hpp"

namespace {
	constexpr wchar_t kOverlayClass[] = L"RaveXOverlayWindowClass";
	constexpr wchar_t kOverlayTitle[] = L"RaveX Overlay";
	const float kClearColor[4] = { 0.f, 0.f, 0.f, 0.f };
}

static LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

bool Overlay::CreateOverlay(HINSTANCE hInstance)
{
	wc = {};
	wc.cbSize = sizeof(wc);
	wc.style = CS_CLASSDC;
	wc.lpfnWndProc = WndProc;
	wc.hInstance = hInstance;
	wc.lpszClassName = kOverlayClass;
	::RegisterClassExW(&wc);

	const int screenWidth = GetSystemMetrics(SM_CXSCREEN);
	const int screenHeight = GetSystemMetrics(SM_CYSCREEN);

	hwnd = ::CreateWindowExW(WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TRANSPARENT, kOverlayClass, kOverlayTitle, WS_POPUP,
		0, 0, screenWidth, screenHeight, nullptr, nullptr, wc.hInstance, nullptr);
	if (hwnd == nullptr) {
		::UnregisterClassW(wc.lpszClassName, wc.hInstance);
		return false;
	}

	SetLayeredWindowAttributes(hwnd, RGB(0, 0, 0), 255, LWA_ALPHA);
	MARGINS margin = { -1, -1, -1, -1 };
	DwmExtendFrameIntoClientArea(hwnd, &margin);

	if (!CreateDeviceD3D())
	{
		CleanupDeviceD3D();
		::DestroyWindow(hwnd);
		hwnd = nullptr;
		::UnregisterClassW(wc.lpszClassName, wc.hInstance);
		return false;
	}

	::ShowWindow(hwnd, SW_SHOWNOACTIVATE);
	::UpdateWindow(hwnd);
	shownForGame = true;

	return true;
}

void Overlay::imguiInit() {
	ImGui_ImplWin32_Init(hwnd);
	ImGui_ImplDX11_Init(g_pd3dDevice, g_pd3dDeviceContext);
}

void Overlay::MakeNewFrame() {
	ImGui_ImplDX11_NewFrame();
	ImGui_ImplWin32_NewFrame();
	ImGui::NewFrame();
}

void Overlay::RenderGui() {

	if (g_ResizeWidth != 0 && g_ResizeHeight != 0) {
		CleanupRenderTarget();
		g_pSwapChain->ResizeBuffers(0, g_ResizeWidth, g_ResizeHeight, DXGI_FORMAT_UNKNOWN, 0);
		g_ResizeWidth = 0;
		g_ResizeHeight = 0;
		CreateRenderTarget();
	}

	ImGui::Render();
	g_pd3dDeviceContext->OMSetRenderTargets(1, &g_mainRenderTargetView, nullptr);
	g_pd3dDeviceContext->ClearRenderTargetView(g_mainRenderTargetView, kClearColor);
	ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
	g_pSwapChain->Present(1, 0);
}

void Overlay::SyncToGameWindow(HWND gameWindow) {
	const bool visible = gameWindow != nullptr && ::IsWindow(gameWindow) && ::IsWindowVisible(gameWindow) && !::IsIconic(gameWindow);
	if (!visible) {
		if (shownForGame) {
			::ShowWindow(hwnd, SW_HIDE);
			shownForGame = false;
		}
		return;
	}

	RECT client{};
	if (!::GetClientRect(gameWindow, &client))
		return;
	POINT topLeft{ client.left, client.top };
	if (!::ClientToScreen(gameWindow, &topLeft))
		return;

	const int width = client.right - client.left;
	const int height = client.bottom - client.top;
	if (width <= 0 || height <= 0)
		return;

	RECT current{};
	::GetWindowRect(hwnd, &current);
	const bool samePos = current.left == topLeft.x && current.top == topLeft.y;
	const bool sameSize = (current.right - current.left) == width && (current.bottom - current.top) == height;

	if (!samePos || !sameSize)
		::SetWindowPos(hwnd, HWND_TOPMOST, topLeft.x, topLeft.y, width, height, SWP_NOACTIVATE | SWP_SHOWWINDOW);

	if (!shownForGame) {
		::ShowWindow(hwnd, SW_SHOWNA);
		shownForGame = true;
	}
}

void Overlay::ReleaseOverlay() {
	ReleaseTabIcons();
	if (hwnd != nullptr) {
		ImGui_ImplDX11_Shutdown();
		ImGui_ImplWin32_Shutdown();
		ImGui::DestroyContext();

		CleanupDeviceD3D();
		::DestroyWindow(hwnd);
		hwnd = nullptr;
		::UnregisterClassW(wc.lpszClassName, wc.hInstance);
	}
	else {
		CleanupDeviceD3D();
	}
}

bool Overlay::CreateDeviceD3D()
{
	DXGI_SWAP_CHAIN_DESC sd{};
	sd.BufferCount = 2;
	sd.BufferDesc.Width = 0;
	sd.BufferDesc.Height = 0;
	sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	sd.BufferDesc.RefreshRate.Numerator = 60;
	sd.BufferDesc.RefreshRate.Denominator = 1;
	sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
	sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	sd.OutputWindow = hwnd;
	sd.SampleDesc.Count = 1;
	sd.SampleDesc.Quality = 0;
	sd.Windowed = TRUE;
	sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

	UINT createDeviceFlags = 0;
	D3D_FEATURE_LEVEL featureLevel{};
	const D3D_FEATURE_LEVEL featureLevelArray[2] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0, };
	HRESULT res = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, createDeviceFlags, featureLevelArray, 2, D3D11_SDK_VERSION, &sd, &g_pSwapChain, &g_pd3dDevice, &featureLevel, &g_pd3dDeviceContext);
	if (res == DXGI_ERROR_UNSUPPORTED)
		res = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, createDeviceFlags, featureLevelArray, 2, D3D11_SDK_VERSION, &sd, &g_pSwapChain, &g_pd3dDevice, &featureLevel, &g_pd3dDeviceContext);
	if (res != S_OK)
		return false;

	CreateRenderTarget();
	return g_mainRenderTargetView != nullptr;
}

void Overlay::CleanupDeviceD3D()
{
	CleanupRenderTarget();
	if (g_pSwapChain) { g_pSwapChain->Release(); g_pSwapChain = nullptr; }
	if (g_pd3dDeviceContext) { g_pd3dDeviceContext->Release(); g_pd3dDeviceContext = nullptr; }
	if (g_pd3dDevice) { g_pd3dDevice->Release(); g_pd3dDevice = nullptr; }
}

void Overlay::CreateRenderTarget()
{
	ID3D11Texture2D* pBackBuffer = nullptr;
	if (g_pSwapChain == nullptr || FAILED(g_pSwapChain->GetBuffer(0, IID_PPV_ARGS(&pBackBuffer))) || pBackBuffer == nullptr)
		return;
	g_pd3dDevice->CreateRenderTargetView(pBackBuffer, nullptr, &g_mainRenderTargetView);
	pBackBuffer->Release();
}

void Overlay::CleanupRenderTarget()
{
	if (g_mainRenderTargetView) { g_mainRenderTargetView->Release(); g_mainRenderTargetView = nullptr; }
}

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam))
		return true;

	switch (msg)
	{
	case WM_NCHITTEST:

		return menu::IsMenuActive() ? HTCLIENT : HTTRANSPARENT;
	case WM_MOUSEACTIVATE:
		return MA_ACTIVATE;
	case WM_SIZE:
		if (wParam == SIZE_MINIMIZED)
			return 0;
		overlay.g_ResizeWidth = (UINT)LOWORD(lParam);
		overlay.g_ResizeHeight = (UINT)HIWORD(lParam);
		return 0;
	case WM_SYSCOMMAND:
		if ((wParam & 0xfff0) == SC_KEYMENU)
			return 0;
		break;
	case WM_DESTROY:
		::PostQuitMessage(0);
		return 0;
	default:
		break;
	}

	return ::DefWindowProcW(hWnd, msg, wParam, lParam);
}
