#pragma once
#include <d3d11.h>
#include <Windows.h>
#include "imgui.hpp"

class Overlay {
public:
	WNDCLASSEXW wc{};
	bool done = false;
	HWND hwnd = nullptr;

	ID3D11Device* g_pd3dDevice = nullptr;
	ID3D11DeviceContext* g_pd3dDeviceContext = nullptr;
	IDXGISwapChain* g_pSwapChain = nullptr;
	UINT g_ResizeWidth = 0, g_ResizeHeight = 0;
	ID3D11RenderTargetView* g_mainRenderTargetView = nullptr;

	bool CreateOverlay(HINSTANCE hInstance);
	bool CreateDeviceD3D();
	void CleanupDeviceD3D();
	void CreateRenderTarget();
	void CleanupRenderTarget();
	void ReleaseOverlay();
	void RenderGui();
	void MakeNewFrame();
	void imguiInit();


	void SyncToGameWindow(HWND gameWindow);

private:
	bool shownForGame = true;
};

inline Overlay overlay;
