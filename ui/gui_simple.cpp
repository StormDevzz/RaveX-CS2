#include "gui.hpp"

#include <Windows.h>
#include <d3d11.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <format>
#include <string>
#include <vector>

#pragma comment(lib, "windowscodecs.lib")

#include "imgui/imgui.hpp"

#include "config.hpp"
#include "fonts.hpp"
#include "log.hpp"
#include "misc.hpp"
#include "options.hpp"
#include "overlay.hpp"
#include "paths.hpp"
#include "cheat.hpp"

static int g_appliedTheme = 0;

[[maybe_unused]] static ImVec4 ThemeTabIdleBg() {
	return menu::bLightTheme ? ImVec4(0.824f, 0.824f, 0.824f, 1.f) : ImVec4(0.173f, 0.188f, 0.239f, 1.f);
}

[[maybe_unused]] static ImVec4 ThemeTabIdleText() {
	return menu::bLightTheme ? ImVec4(0.f, 0.f, 0.f, 1.f) : ImVec4(0.894f, 0.902f, 0.933f, 1.f);
}

void setImguiStyle() {
	auto& colors = ImGui::GetStyle().Colors;
	const bool light = menu::bLightTheme;

	colors[ImGuiCol_ResizeGrip] = ImColor(0, 0, 0, 0);
	colors[ImGuiCol_ResizeGripActive] = ImColor(0, 0, 0, 0);
	colors[ImGuiCol_ResizeGripHovered] = ImColor(0, 0, 0, 0);

	colors[ImGuiCol_Button] = light ? ImColor(255, 255, 255, 255) : ImColor(0, 0, 0, 0);
	colors[ImGuiCol_ButtonActive] = ImColor(255, 122, 0, 255);
	colors[ImGuiCol_ButtonHovered] = light ? ImColor(240, 240, 240, 255) : ImColor(255, 140, 0, 255);
	colors[ImGuiCol_Border] = light ? ImColor(0, 0, 0, 255) : ImColor(52, 57, 72, 255);

	colors[ImGuiCol_SliderGrab] = light ? ImColor(16, 24, 32, 255) : ImColor(255, 140, 0, 255);
	colors[ImGuiCol_SliderGrabActive] = light ? ImColor(255, 140, 0, 255) : ImColor(255, 168, 48, 255);

	colors[ImGuiCol_CheckMark] = light ? ImColor(0, 0, 0, 255) : ImColor(255, 140, 0, 255);

	colors[ImGuiCol_FrameBg] = light ? ImColor(230, 232, 240, 255) : ImColor(42, 46, 58, 255);
	colors[ImGuiCol_FrameBgActive] = light ? ImColor(220, 222, 230, 255) : ImColor(50, 55, 68, 255);
	colors[ImGuiCol_FrameBgHovered] = light ? ImColor(240, 242, 248, 255) : ImColor(56, 62, 78, 255);

	colors[ImGuiCol_Text] = light ? ImColor(0, 0, 0, 255) : ImColor(232, 234, 240, 255);
	colors[ImGuiCol_TextDisabled] = light ? ImColor(95, 95, 95, 255) : ImColor(142, 148, 164, 255);
	colors[ImGuiCol_PopupBg] = light ? ImColor(255, 255, 255, 255) : ImColor(30, 33, 42, 255);

	colors[ImGuiCol_WindowBg] = light ? ImColor(240, 240, 240, 255) : ImColor(20, 22, 29, 255);
	colors[ImGuiCol_ChildBg] = ImColor(0, 0, 0, 0);

	colors[ImGuiCol_TitleBg] = colors[ImGuiCol_WindowBg];
	colors[ImGuiCol_TitleBgActive] = colors[ImGuiCol_WindowBg];
	colors[ImGuiCol_TitleBgCollapsed] = colors[ImGuiCol_WindowBg];

	colors[ImGuiCol_Separator] = light ? ImColor(200, 200, 200, 255) : ImColor(58, 63, 78, 255);

	colors[ImGuiCol_Border] = light ? ImColor(0, 0, 0, 255) : ImColor(52, 57, 72, 255);

	colors[ImGuiCol_Header] = light ? ImColor(255, 140, 0, 110) : ImColor(255, 140, 0, 90);
	colors[ImGuiCol_HeaderHovered] = ImColor(255, 140, 0, 70);
	colors[ImGuiCol_HeaderActive] = ImColor(255, 140, 0, 170);

	colors[ImGuiCol_TextSelectedBg] = ImColor(255, 140, 0, 90);
	colors[ImGuiCol_ScrollbarBg] = ImColor(0, 0, 0, 0);
	colors[ImGuiCol_ScrollbarGrab] = light ? ImColor(190, 190, 190, 255) : ImColor(66, 72, 90, 255);
	colors[ImGuiCol_ScrollbarGrabHovered] = light ? ImColor(170, 170, 170, 255) : ImColor(85, 92, 112, 255);
	colors[ImGuiCol_ScrollbarGrabActive] = ImColor(255, 140, 0, 255);

	ImGuiStyle& style = ImGui::GetStyle();

	style.WindowBorderSize = 0.0f;
	style.ChildBorderSize = 0.0f;
	style.FrameBorderSize = light ? 1.0f : 0.0f;
	style.PopupBorderSize = light ? 1.0f : 1.0f;
	style.FramePadding = ImVec2(0, 0);
	style.WindowPadding = ImVec2(0, 0);
	style.ItemSpacing = ImVec2(0, 0);
	style.WindowRounding = 5.f;
	style.FrameRounding = 4.0f;
	style.GrabMinSize = 9.f;
	style.GrabRounding = 100.f;
	style.ScrollbarSize = 10.f;
	style.ScrollbarRounding = 5.f;

	g_appliedTheme = light ? 1 : 2;
}

[[maybe_unused]] static void CenteredText(const char* text) {
	ImGui::PushStyleVar(ImGuiStyleVar_IndentSpacing, 0.0f);
	ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0, 0));
	ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));

	const ImVec2 windowSize = ImGui::GetWindowSize();
	const ImVec2 textSize = ImGui::CalcTextSize(text);
	ImGui::SetCursorPosX((windowSize.x - textSize.x) * 0.5f);
	ImGui::TextUnformatted(text);

	ImGui::PopStyleVar(3);
}

static bool ToggleButton(const char* str_id, bool* v, float& anim) {
	const ImVec2 p = ImGui::GetCursorScreenPos();
	ImDrawList* draw_list = ImGui::GetWindowDrawList();

	const float height = ImGui::GetFrameHeight();
	const float width = height * 1.55f;
	const float radius = height * 0.50f;

	const float target = *v ? 1.f : 0.f;
	const float dt = ImGui::GetIO().DeltaTime;
	const float k = 1.f - std::exp(-14.f * dt);
	anim += (target - anim) * k;
	anim = std::clamp(anim, 0.f, 1.f);

	const float fade = std::clamp(ImGui::GetStyle().Alpha, 0.f, 1.f);

	ImGui::InvisibleButton(str_id, ImVec2(width, height));
	if (ImGui::IsItemClicked()) {
		*v = !*v;
		LogRave(std::string("toggle clicked: ") + str_id + " -> " + std::to_string(*v ? 1 : 0));
	}

	auto mix = [&](float a, float b) { return static_cast<int>(a + (b - a) * anim); };

	const ImVec4 bgOff = menu::bLightTheme ? ImVec4(255.f, 255.f, 255.f, 255.f) : ImVec4(52.f, 57.f, 71.f, 255.f);
	const ImVec4 knobOff = menu::bLightTheme ? ImVec4(16.f, 24.f, 32.f, 255.f) : ImVec4(190.f, 196.f, 210.f, 255.f);

	const ImU32 col_bg = IM_COL32(
		mix(bgOff.x, 255.f),
		mix(bgOff.y, 140.f),
		mix(bgOff.z, 0.f),
		static_cast<int>(255.f * fade));
	const ImU32 circle_bg = IM_COL32(
		mix(knobOff.x, 255.f),
		mix(knobOff.y, 255.f),
		mix(knobOff.z, 255.f),
		static_cast<int>(255.f * fade));

	draw_list->AddRectFilled(p, ImVec2(p.x + width, p.y + height), col_bg, height * 0.5f);
	if (menu::bLightTheme) {

		draw_list->AddRect(p, ImVec2(p.x + width, p.y + height),
			ImColor(0, 0, 0, static_cast<int>(255.f * fade)), height * 0.5f, 0, 1.5f);
	}
	const float cx = p.x + radius + (width - 2.f * radius) * anim;
	draw_list->AddCircleFilled(ImVec2(cx, p.y + radius), radius - 1.5f, circle_bg);

	return *v;
}

inline ImFont* largeFont = nullptr;

const ImVec2 menuSize(760.f, 640.f);
const float leftPaneWidth = 220.f;
const float rightPaneWidth = menuSize.x - leftPaneWidth;

ImVec2 g_menuPos{ 0.f, 0.f };
ImVec2 g_menuSize{ 760.f, 640.f };

static int selectedTab = 0;
static int selectedConfigIndex = -1;
static char configName[128] = "";
static std::string g_configStatus;
static auto g_statusTime = std::chrono::steady_clock::now();

static bool g_captureMenuKey = false;
static bool g_keyDown[256] = { false };
static bool g_captureSnapshotReady = false;

const char* const aimingTypes[] = { "??????", "????????? ?????" };
const char* const hitSoundItems[] = { "???????", "???????", "????????" };
const char* const aimbotButtons[] = { "????", "????? ?????? ????", "?????? ?????? ????" };
const char* const espTeamItems[] = { "?????", "????????", "???" };
const char* const chamsStyleItems[] = { "???? (Glow)", "?????? (Glass)", "????? (Wireframe)", "??????? (Flat)" };
const char* const bonePriorityItems[] = { "??????", "???", "???? (?????)", "????? (?????? + ????)" };


static float g_tabAnimElapsed = 1.f;
static float g_tabBaseAlpha = 1.f;

static void BeginAnimatedSection(int order) {
	const float delay = std::min(order * 0.035f, 0.18f);
	constexpr float kDuration = 0.24f;
	const float t = std::clamp((g_tabAnimElapsed - delay) / kDuration, 0.f, 1.f);
	const float ease = 1.f - std::pow(1.f - t, 3.f);
	const float alpha = std::clamp(g_tabBaseAlpha * ease, 0.001f, 1.f);
	const float offsetY = (1.f - ease) * 10.f;

	if (offsetY > 0.1f)
		ImGui::SetCursorPosY(ImGui::GetCursorPosY() + offsetY);
	ImGui::PushStyleVar(ImGuiStyleVar_Alpha, alpha);
	ImGui::BeginGroup();
}

static void EndAnimatedSection() {
	ImGui::EndGroup();
	ImGui::PopStyleVar();
}

void SetupFonts() {
	static const ImWchar iconRanges[]{ ICON_MIN_FA, ICON_MAX_FA, 0 };

	ImGuiIO& io = ImGui::GetIO();
	io.IniFilename = nullptr;
	io.LogFilename = nullptr;

	const ImWchar* glyphRanges = io.Fonts->GetGlyphRangesCyrillic();

	auto addIconMerge = [&](float pixelSize) {
		ImFontConfig iconsConfig;
		iconsConfig.MergeMode = true;
		iconsConfig.PixelSnapH = true;
		iconsConfig.OversampleH = 2;
		iconsConfig.OversampleV = 2;
		io.Fonts->AddFontFromMemoryCompressedTTF(font_awesome_data, font_awesome_size, pixelSize, &iconsConfig, iconRanges);
	};


	io.Fonts->AddFontFromMemoryTTF(const_cast<std::uint8_t*>(custom_font), sizeof(custom_font), 19.f, nullptr, glyphRanges);
	addIconMerge(18.f);

	largeFont = io.Fonts->AddFontFromMemoryTTF(const_cast<std::uint8_t*>(custom_font), sizeof(custom_font), 30.f, nullptr, glyphRanges);
	addIconMerge(26.f);
}




ID3D11ShaderResourceView* g_menuLogoTexture = nullptr;
bool g_menuLogoLoaded = false;

namespace {
	struct TabIconDef {
		const char* file;
		const char* fa;
	};
	const TabIconDef kTabIconDefs[6] = {
		{ "combat", ICON_FA_CROSSHAIRS },
		{ "render", ICON_FA_EYE },
		{ "hud", ICON_FA_TACHOMETER },
		{ "movement", ICON_FA_FAST_FORWARD },
		{ "misc", ICON_FA_CUBES },
		{ "config", ICON_FA_COGS },
	};
	ID3D11ShaderResourceView* g_tabIconTextures[6]{};
	bool g_tabIconsLoaded = false;

	ID3D11ShaderResourceView* LoadPngAsTexture(const std::filesystem::path& path) {
		ID3D11Device* device = overlay.g_pd3dDevice;
		if (device == nullptr)
			return nullptr;

		const HRESULT coHr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
		const bool coInitialized = SUCCEEDED(coHr);
		ID3D11ShaderResourceView* result = nullptr;

		using Microsoft::WRL::ComPtr;
		ComPtr<IWICImagingFactory> factory;
		if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(factory.GetAddressOf())))) {
			ComPtr<IWICBitmapDecoder> decoder;
			if (SUCCEEDED(factory->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnLoad, &decoder))) {
				ComPtr<IWICBitmapFrameDecode> frame;
				if (SUCCEEDED(decoder->GetFrame(0, &frame))) {
					ComPtr<IWICFormatConverter> converter;
					if (SUCCEEDED(factory->CreateFormatConverter(&converter)) &&
						SUCCEEDED(converter->Initialize(frame.Get(), GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom))) {
						UINT width = 0;
						UINT height = 0;
						if (SUCCEEDED(converter->GetSize(&width, &height)) && width > 0 && height > 0 && width <= 512 && height <= 512) {
							std::vector<uint8_t> pixels(static_cast<size_t>(width) * height * 4);
							if (SUCCEEDED(converter->CopyPixels(nullptr, width * 4, static_cast<UINT>(pixels.size()), pixels.data()))) {
								for (size_t i = 0; i + 3 < pixels.size(); i += 4)
									std::swap(pixels[i], pixels[i + 2]);

								D3D11_TEXTURE2D_DESC desc{};
								desc.Width = width;
								desc.Height = height;
								desc.MipLevels = 1;
								desc.ArraySize = 1;
								desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
								desc.SampleDesc.Count = 1;
								desc.Usage = D3D11_USAGE_IMMUTABLE;
								desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
								D3D11_SUBRESOURCE_DATA data{};
								data.pSysMem = pixels.data();
								data.SysMemPitch = width * 4;
								ComPtr<ID3D11Texture2D> texture;
								if (SUCCEEDED(device->CreateTexture2D(&desc, &data, &texture))) {
									D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc{};
									srvDesc.Format = desc.Format;
									srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
									srvDesc.Texture2D.MipLevels = 1;
									ComPtr<ID3D11ShaderResourceView> srv;
									if (SUCCEEDED(device->CreateShaderResourceView(texture.Get(), &srvDesc, &srv)))
										result = srv.Detach();
								}
							}
						}
					}
				}
			}
		}

		if (coInitialized)
			CoUninitialize();
		return result;
	}
}

void LoadTabIcons() {
	if (g_tabIconsLoaded)
		return;
	g_tabIconsLoaded = true;

	const std::filesystem::path iconsDir = ravex::IconsDir();
	if (iconsDir.empty())
		return;
	int loaded = 0;
	for (int i = 0; i < 6; ++i) {
		if (g_tabIconTextures[i] != nullptr)
			continue;
		const std::filesystem::path file = iconsDir / (std::string(kTabIconDefs[i].file) + ".png");
		std::error_code ec;
		if (!std::filesystem::is_regular_file(file, ec) || ec)
			continue;
		ID3D11ShaderResourceView* tex = LoadPngAsTexture(file);
		if (tex != nullptr) {
			g_tabIconTextures[i] = tex;
			++loaded;
		}
	}
	if (loaded > 0)
		LogRave(std::format("icons: loaded {} custom PNG tab icon(s) from {}", loaded, iconsDir.string()));


	const std::filesystem::path logoPath = R"(C:\Users\AMD 7\Downloads\ravexclean.png)";
	std::error_code ecLogo;
	if (std::filesystem::is_regular_file(logoPath, ecLogo) && !ecLogo) {
		if (!g_menuLogoTexture) {
			g_menuLogoTexture = LoadPngAsTexture(logoPath);
			if (g_menuLogoTexture) {
				g_menuLogoLoaded = true;
				LogRave("menu: logo loaded from " + logoPath.string());
			}
		}
	}
}

void ReleaseTabIcons() {
	for (int i = 0; i < 6; ++i) {
		if (g_tabIconTextures[i] != nullptr) {
			g_tabIconTextures[i]->Release();
			g_tabIconTextures[i] = nullptr;
		}
	}
	if (g_menuLogoTexture != nullptr) {
		g_menuLogoTexture->Release();
		g_menuLogoTexture = nullptr;
	}
	g_tabIconsLoaded = false;
	g_menuLogoLoaded = false;
}

static const char* RaveKeyName(int vk) {
	switch (vk) {
	case VK_INSERT: return "Insert";
	case VK_END: return "End";
	case VK_HOME: return "Home";
	case VK_DELETE: return "Delete";
	case VK_PRIOR: return "PageUp";
	case VK_NEXT: return "PageDown";
	case VK_SPACE: return "Space";
	case VK_LCONTROL: case VK_RCONTROL: return "Ctrl";
	case VK_LSHIFT: case VK_RSHIFT: return "Shift";
	case VK_LMENU: case VK_RMENU: return "Alt";
	case VK_LEFT: return "Left";
	case VK_RIGHT: return "Right";
	case VK_UP: return "Up";
	case VK_DOWN: return "Down";
	case VK_ESCAPE: return "Esc";
	default: break;
	}
	if (vk >= '0' && vk <= '9') { static char buf[8]; std::snprintf(buf, sizeof(buf), "Num %c", vk); return buf; }
	if (vk >= 'A' && vk <= 'Z') { static char buf[8]; std::snprintf(buf, sizeof(buf), "%c", vk); return buf; }
	if (vk >= VK_F1 && vk <= VK_F24) { static char buf[8]; std::snprintf(buf, sizeof(buf), "F%d", vk - VK_F1 + 1); return buf; }
	static char buf[16];
	std::snprintf(buf, sizeof(buf), "VK %d", vk);
	return buf;
}

static void RaveHandleMenuKeyCapture() {
	if (!g_captureMenuKey)
		return;
	if (!g_captureSnapshotReady) {
		for (int i = 0; i < 256; i++)
			g_keyDown[i] = (GetAsyncKeyState(i) & 0x8000) != 0;
		g_captureSnapshotReady = true;
		return;
	}
	for (int i = 1; i < 256; i++) {
		if (i == VK_LBUTTON || i == VK_RBUTTON || i == VK_MBUTTON || i == VK_XBUTTON1 || i == VK_XBUTTON2)
			continue;
		const bool down = (GetAsyncKeyState(i) & 0x8000) != 0;
		if (down && !g_keyDown[i]) {
			menu::bToggleButton = static_cast<unsigned short>(i);
			config.markDirty();
			LogRave("menu key set to vk=" + std::to_string(i));
			g_captureMenuKey = false;
			g_captureSnapshotReady = false;
			return;
		}
		g_keyDown[i] = down;
	}
}

static void ToggleRow(const char* id, bool* value, float& anim, const char* label, const char* desc = nullptr) {
	bool prev = *value;
	ToggleButton(id, value, anim);
	if (*value != prev) {
		config.markDirty();
		PlayToggleSound(*value);
		LogRave(std::string("toggle clicked: ") + id + " -> " + std::to_string(*value ? 1 : 0));
	}
	ImGui::SameLine();
	ImGui::AlignTextToFramePadding();
	ImGui::TextUnformatted(label);
	if (desc) {
		ImGui::SameLine();
		ImGui::TextDisabled(" [%s]", desc);
	}
}

static bool g_bindSnapshotReady = false;
static bool g_bindSnapshot[256] = { false };

static void KeyBindRow(const char* id, int* key, const char* label) {
	const char* keyName = (key && *key != 0) ? RaveKeyName(static_cast<unsigned short>(*key)) : "???";

	ImGui::PushID(id);
	if (ImGui::Button(keyName, ImVec2(100.f, 0.f))) {


		for (int vk = 0; vk < 256; ++vk)
			g_bindSnapshot[vk] = (GetAsyncKeyState(vk) & 0x8000) != 0;
		g_bindSnapshotReady = true;
		ImGui::OpenPopup(id);
	}

	if (ImGui::BeginPopup(id)) {
		if (!g_bindSnapshotReady) {
			for (int vk = 0; vk < 256; ++vk)
				g_bindSnapshot[vk] = (GetAsyncKeyState(vk) & 0x8000) != 0;
			g_bindSnapshotReady = true;
		}
		ImGui::TextUnformatted("??????? ????? ???????...");
		ImGui::TextDisabled("??? / Delete � ????? ????");
		ImGui::Separator();

		bool bound = false;
		if (ImGui::Button("????? ????", ImVec2(140.f, 26.f))) {
			*key = 0;
			config.markDirty();
			LogRave(std::string("bind cleared: ") + id);
			bound = true;
		}
		ImGui::SameLine();
		if (ImGui::Button("??????", ImVec2(80.f, 26.f))) {
			bound = true;
		}

		if (ImGui::IsMouseClicked(ImGuiMouseButton_Right)) {

			*key = 0;
			config.markDirty();
			LogRave(std::string("bind cleared: ") + id);
			bound = true;
		}
		else if (!bound) {
			for (int vk = 1; vk < 256; ++vk) {
				if (vk == VK_LBUTTON || vk == VK_RBUTTON || vk == VK_MBUTTON || vk == VK_XBUTTON1 || vk == VK_XBUTTON2)
					continue;
				const bool down = (GetAsyncKeyState(vk) & 0x8000) != 0;
				if (down && !g_bindSnapshot[vk]) {
					if (vk == VK_DELETE) {
						*key = 0;
						LogRave(std::string("bind cleared: ") + id);
					}
					else {
						*key = vk;
						LogRave(std::string("bind set: ") + id + " vk=" + std::to_string(vk));
					}
					config.markDirty();
					bound = true;
					break;
				}
			}
		}

		for (int vk = 0; vk < 256; ++vk)
			g_bindSnapshot[vk] = (GetAsyncKeyState(vk) & 0x8000) != 0;

		if (bound) {
			g_bindSnapshotReady = false;
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
	}
	else if (g_bindSnapshotReady) {

		g_bindSnapshotReady = false;
	}

	ImGui::SameLine();
	ImGui::AlignTextToFramePadding();
	ImGui::TextUnformatted(label);
	ImGui::PopID();
}

[[maybe_unused]] static void ColorRow(const char* label, ImVec4& enemyColor, ImVec4& teamColor, bool showTeam = true) {
	const ImGuiColorEditFlags flags = ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_AlphaBar | ImGuiColorEditFlags_AlphaPreviewHalf;
	ImGui::AlignTextToFramePadding();
	ImGui::TextUnformatted(label);
	ImGui::SameLine(190.f);
	ImGui::PushID(label);
	ImGui::ColorEdit4("�����", &enemyColor.x, flags);
	if (showTeam) {
		ImGui::SameLine();
		ImGui::ColorEdit4("��������", &teamColor.x, flags);
	}
	ImGui::PopID();
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
}




static void DrawCombatTab() {
	BeginAnimatedSection(0);
	ToggleRow("##triggerbot", &menu::bEnableTriggerbot, menu::animTriggerbot, "Triggerbot");
	KeyBindRow("##kbtriggerbot", &options::kbTriggerbot, "����");
	ImGui::TextDisabled("����-����� ����� ������ �� �����");
	ImGui::SetNextItemWidth(200.f);
	ImGui::SliderInt("�������� (��)", &options::triggerbotDelay, 0, 1000);
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	EndAnimatedSection();

	ImGui::Separator();

	BeginAnimatedSection(1);
	ToggleRow("##aimbot", &menu::bEnableAim, menu::animAim, "Aimbot");
	KeyBindRow("##kbaimbot", &options::kbAimbot, "����");
	ImGui::SetNextItemWidth(200.f);
	ImGui::Combo("���������", &options::aimButton, aimbotButtons, IM_ARRAYSIZE(aimbotButtons));
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	ImGui::SetNextItemWidth(200.f);
	ImGui::Combo("������� �����", &options::aimBonePriority, bonePriorityItems, IM_ARRAYSIZE(bonePriorityItems));
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	ImGui::SetNextItemWidth(200.f);
	ImGui::SliderFloat("������ FOV", &options::radiusFOV, 10.f, 600.f, "%.0f ���");
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	ImGui::SetNextItemWidth(200.f);
	ImGui::SliderFloat("���������", &options::smoothness, 1.0f, 30.f, "%.1f");
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	ImGui::Checkbox("���������� ���� FOV", &menu::bFOV);
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();

	ToggleRow("##aim-visible", &menu::bAimbotVisibleCheck, menu::animAimVisible, "�������� ���������");
	ImGui::TextDisabled("������ ������� �����");
	ToggleRow("##aim-lock", &menu::bAimbotTargetLock, menu::animAimLock, "�������� ����");
	ImGui::TextDisabled("�� �������� ����� ��������");
	ToggleRow("##instantkill", &menu::bInstantKill, menu::animInstantKill, "���������� ������� (������)");
	ImGui::TextDisabled("����-������� � ������ ��� ������� ���� / ������� Triggerbot � ������");
	ImGui::SetNextItemWidth(200.f);
	ImGui::SliderFloat("??????? ???? (????????)", &options::aimDeadzone, 0.f, 100.f, "%.1f");
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	ImGui::SetNextItemWidth(200.f);
	ImGui::SliderFloat("????. ?????????", &options::aimMaxDistance, 100.f, 20000.f, "%.0f ??.");
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	ImGui::SetNextItemWidth(200.f);
	ImGui::SliderInt("???? ????????? ? ?????? (%%)", &options::aimHitChance, 0, 100);
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	ToggleRow("##aim-dynfov", &menu::aimDynamicFOV, menu::animAimDynFov, "???????????? FOV");
	ImGui::SetNextItemWidth(200.f);
	ImGui::SliderFloat("???. ????????? FOV", &options::aimMinFOVDistance, 10.f, 2000.f, "%.0f");
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	ImGui::SetNextItemWidth(200.f);
	ImGui::SliderFloat("????. ????????? FOV", &options::aimMaxFOVDistance, 10.f, 5000.f, "%.0f");
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	EndAnimatedSection();

	ImGui::Separator();

	BeginAnimatedSection(2);
	ToggleRow("##antiaim", &menu::bEnableAntiAim, menu::animAntiAim, "AntiAim");
	KeyBindRow("##kbantiaim", &options::kbAntiAim, "����");
	ImGui::TextDisabled("������ ������ ��� ������ �������, �� ������ �� ������");
	ImGui::SetNextItemWidth(200.f);
	ImGui::SliderFloat("�������� �������� (Yaw)", &options::antiAimYawSpeed, 0.f, 720.f, "%.0f �/�");
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	ImGui::SetNextItemWidth(200.f);
	ImGui::SliderFloat("�������� ������� (Pitch)", &options::antiAimPitchOffset, -89.f, 89.f, "%.1f �");
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	EndAnimatedSection();

	ImGui::Separator();

	BeginAnimatedSection(3);
	ToggleRow("##autoknife", &menu::bEnableAutoKnife, menu::animAutoKnife, "AutoKnife");
	KeyBindRow("##kbautoknife", &options::kbAutoKnife, "????");
	ImGui::TextDisabled("????-???????????? ?? ??? ????? ???? ?????");
	ImGui::SetNextItemWidth(200.f);
	ImGui::SliderInt("?????????", &options::autoKnifeDistance, 100, 1000, "%d ??.");
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	EndAnimatedSection();
}




static void DrawRenderTab() {

	BeginAnimatedSection(0);
	ToggleRow("##chams", &menu::bEnableChams, menu::animChams, "Chams");
	KeyBindRow("##kbChams", &options::kbChams, "����");
	ImGui::SetNextItemWidth(160.f);
	ImGui::Combo("����� Chams", &menu::chamsStyle, chamsStyleItems, IM_ARRAYSIZE(chamsStyleItems));
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	ImGui::SameLine();
	ImGui::SetNextItemWidth(130.f);
	ImGui::Combo("������", &menu::chamsPlayersMode, espTeamItems, IM_ARRAYSIZE(espTeamItems));
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	ImGui::Checkbox("������", &menu::bChamsWeapons);
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	ImGui::SameLine();
	ImGui::Checkbox("�����", &menu::bChamsBomb);
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	ColorRow("���� (�������)", options::chamsColorEnemy, options::chamsColorTeam, true);
	ColorRow("���� (�� ������)", options::chamsColorEnemyOccluded, options::chamsColorTeamOccluded, true);
	ColorRow("���� ������", options::chamsColorWeapon, options::chamsColorWeapon, false);
	ColorRow("���� �����", options::chamsColorBomb, options::chamsColorBomb, false);
	ImGui::TextDisabled("�������� ������ (���� / ������ / ����� / �������), ������� � �� ������");
	EndAnimatedSection();

	ImGui::Separator();

	BeginAnimatedSection(1);
	ToggleRow("##handfov", &menu::bEnableHandFov, menu::animHandFov, "HandFov");
	KeyBindRow("##kbHandFov", &options::kbHandFov, "����");
	ImGui::TextDisabled("�������� FOV � ���������/����������� ��� (viewmodel)");
	ImGui::SetNextItemWidth(200.f);
	ImGui::SliderFloat("FOV ���", &options::handFov, 40.f, 120.f, "%.0f");
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	ImGui::SetNextItemWidth(200.f);
	ImGui::SliderFloat("��������� ��� (Y)", &options::handOffsetY, -10.f, 10.f, "%.1f");
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	ImGui::SetNextItemWidth(200.f);
	ImGui::SliderFloat("�������� X (����/�����)", &options::handOffsetX, -10.f, 10.f, "%.1f");
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	ImGui::SetNextItemWidth(200.f);
	ImGui::SliderFloat("�������� Z (����/�����)", &options::handOffsetZ, -10.f, 10.f, "%.1f");
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	if (ImGui::Button("�������� HandFov", ImVec2(170.f, 28.f))) {
		options::handFov = 68.f;
		options::handOffsetX = 0.f;
		options::handOffsetY = 0.f;
		options::handOffsetZ = 0.f;
		config.markDirty();
	}
	EndAnimatedSection();

	ImGui::Separator();

	BeginAnimatedSection(2);
	ToggleRow("##freelook", &menu::bEnableFreeLook, menu::animFreeLook, "FreeLook");
	KeyBindRow("##kbFreeLook", &options::kbFreeLook, "����");
	ImGui::TextDisabled("��� �� �������� ���� (������� sv_cheats 1 � ���������� � ������)");
	ImGui::SetNextItemWidth(200.f);
	ImGui::SliderFloat("��������� ������", &options::freeLookDistance, 50.f, 260.f, "%.0f");
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	ImGui::SetNextItemWidth(200.f);
	ImGui::SliderFloat("������� ������ (Yaw)", &options::freeLookYaw, -180.f, 180.f, "%.0f �");
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	ImGui::SetNextItemWidth(200.f);
	ImGui::SliderFloat("������ ������ (Pitch)", &options::freeLookPitch, -45.f, 45.f, "%.0f �");
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	if (ImGui::Button("�������� FreeLook", ImVec2(170.f, 28.f))) {
		options::freeLookDistance = 130.f;
		options::freeLookYaw = 0.f;
		options::freeLookPitch = 0.f;
		config.markDirty();
	}
	EndAnimatedSection();

	ImGui::Separator();

	BeginAnimatedSection(1);
	ToggleRow("##esp", &menu::bEnableESP, menu::animESP, "ESP");
	KeyBindRow("##kbESP", &options::kbESP, "����");
	ImGui::SetNextItemWidth(160.f);
	ImGui::Combo("������ ������", &menu::espTeamMode, espTeamItems, IM_ARRAYSIZE(espTeamItems));
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	ImGui::SameLine();
	ImGui::TextDisabled("��� ������������");

	ImGui::Indent();
	ImGui::Checkbox("2D-����", &menu::bEnableBox2D);
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	ImGui::SameLine();
	ImGui::Checkbox("�����", &menu::bEnableBox2DLines);
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	ImGui::SameLine();
	ImGui::Checkbox("�������", &menu::bEnableBox2DFill);
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	ImGui::SetNextItemWidth(140.f);
	ImGui::SliderFloat("����������", &options::box2DRounding, 0.f, 12.f, "%.1f");
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();

	ImGui::Checkbox("3D-����", &menu::bEnableBox3D);
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	ImGui::SameLine();
	ImGui::Checkbox("������", &menu::bEnableSkeleton);
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	ImGui::SameLine();
	ImGui::Checkbox("����� � ����", &menu::bEnableLines);
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();

	ImGui::Checkbox("������ ��������", &menu::bEnableHealth);
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	ImGui::SameLine();
	ImGui::Checkbox("��� ������", &menu::bEnableName);
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	ImGui::SameLine();
	ImGui::Checkbox("����������� �������", &menu::bEnableDirection);
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	ImGui::Unindent();
	EndAnimatedSection();

	BeginAnimatedSection(2);
	ToggleRow("##tracers", &menu::bEnableTracers, menu::animTracers, "Tracers");
	KeyBindRow("##kbTracers", &options::kbTracers, "����");
	ImGui::SetNextItemWidth(160.f);
	ImGui::Combo("������� ��� Tracers", &menu::tracerTeamMode, espTeamItems, IM_ARRAYSIZE(espTeamItems));
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	ImGui::TextDisabled("����� �� ������� � ������ ����");

	ToggleRow("##shotline", &menu::bEnableShotLine, menu::animShotLine, "Shot line");
	KeyBindRow("##kbShotLine", &options::kbShotLine, "����");
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	ImGui::TextDisabled("���������� ���������� ��������");
	EndAnimatedSection();

	BeginAnimatedSection(3);
	ToggleRow("##noflash", &menu::bEnableNoFlash, menu::animNoFlash, "No Flash");
	KeyBindRow("##kbNoFlash", &options::kbNoFlash, "����");
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	ToggleRow("##nosmoke", &menu::bEnableNoSmoke, menu::animNoSmoke, "No Smoke");
	KeyBindRow("##kbNoSmoke", &options::kbNoSmoke, "����");
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	EndAnimatedSection();

	BeginAnimatedSection(4);
	ToggleRow("##nosky", &menu::bEnableNoSky, menu::animNoSky, "No Sky");
	KeyBindRow("##kbNoSky", &options::kbNoSky, "����");
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	ToggleRow("##nofog", &menu::bEnableNoFog, menu::animNoFog, "No Fog");
	KeyBindRow("##kbNoFog", &options::kbNoFog, "����");
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	ToggleRow("##noshadows", &menu::bEnableNoShadows, menu::animNoShadows, "No Shadows");
	KeyBindRow("##kbNoShadows", &options::kbNoShadows, "����");
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	ToggleRow("##lowpoly", &menu::bEnableLowPolyModels, menu::animLowPolyModels, "Low Poly Models");
	KeyBindRow("##kbLowPolyModels", &options::kbLowPolyModels, "����");
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	ToggleRow("##nopostprocessing", &menu::bEnableDisablePostProcessing, menu::animDisablePostProcessing, "Disable Post Processing");
	KeyBindRow("##kbDisablePostProcessing", &options::kbDisablePostProcessing, "����");
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	ToggleRow("##noragdolls", &menu::bEnableNoRagdolls, menu::animNoRagdolls, "No Ragdolls");
	KeyBindRow("##kbNoRagdolls", &options::kbNoRagdolls, "����");
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();

	ToggleRow("##hitmark", &menu::bEnableHitMark, menu::animHitMark, "HitMark");
	KeyBindRow("##kbHitMark", &options::kbHitMark, "����");
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	ImGui::TextDisabled("������� � ������ ��� ���������");
	EndAnimatedSection();
}




static void DrawMovementTab() {
	BeginAnimatedSection(0);
	ToggleRow("##bhop", &menu::bEnableBHop, menu::animBHop, "BHop");
	KeyBindRow("##kbBHop", &options::kbBHop, "����");
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	ImGui::TextDisabled("����-������ ��� ������� �����");
	EndAnimatedSection();

	BeginAnimatedSection(1);
	ToggleRow("##strafe", &menu::bEnableStrafe, menu::animStrafe, "Strafe");
	KeyBindRow("##kbStrafe", &options::kbStrafe, "����");
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	ImGui::TextDisabled("A/D �� ����������� �������� ���� � �������");
	ImGui::TextDisabled("�������� ������ � ������ ����, ���� �������");
	EndAnimatedSection();
}




static void DrawHudTab() {
	BeginAnimatedSection(0);
	ToggleRow("##fpscounter", &menu::bEnableMiscModule, menu::animMiscModule, "FPS counter");
	KeyBindRow("##kbFPSCounter", &options::kbFPSCounter, "����");
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	ImGui::TextDisabled("HUD � ����� ������� ���� ������");
	ImGui::Text("������� FPS: %d", g_miscFPS);
	EndAnimatedSection();

	BeginAnimatedSection(1);
	ToggleRow("##sessiontimer", &menu::bEnableSessionTimer, menu::animSessionTimer, "Session timer");
	KeyBindRow("##kbSessionTimer", &options::kbSessionTimer, "����");
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	ImGui::TextDisabled("HUD � ������ ������� ����, ������������ �� ����� �����");
	ImGui::Text("����� ������: %s", getSessionTimeString().c_str());
	ImGui::TextDisabled("���������� ������ ���� ���������� �� ����");
	EndAnimatedSection();

	BeginAnimatedSection(2);
	ToggleRow("##watermark", &menu::bEnableWatermark, menu::animWatermark, "Watermark");
	KeyBindRow("##kbWatermark", &options::kbFPSCounter, "����");
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	ImGui::TextDisabled("������� ���� � ������� ���� � ����� ������� ����");
	EndAnimatedSection();
}




static void DrawMiscTab() {
	BeginAnimatedSection(0);
	ToggleRow("##autotwerk", &menu::bEnableAutoTwerk, menu::animAutoTwerk, "AutoTwerk");
	KeyBindRow("##kbAutoTwerk", &options::kbAutoTwerk, "����");
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	ImGui::Text("������� �������: %s%s", RaveKeyName(menu::crouchKey), menu::crouchKeyDetected ? " (����������)" : " (�� ���������)");
	ImGui::TextDisabled("������� ������ � ���� ��� ����-����������� �������");
	if (ImGui::Button("���������� ������� ������", ImVec2(220.f, 30.f))) {
		menu::crouchKeyDetected = false;
		menu::crouchKey = 0x11;
		config.markDirty();
	}
	EndAnimatedSection();

	BeginAnimatedSection(1);
	if (g_captureMenuKey) {
		ImGui::TextUnformatted("������� ����� �������...");
	}
	else {
		ImGui::Text("������� ����: %s", RaveKeyName(menu::bToggleButton));
		if (ImGui::Button("��������� �������", ImVec2(180.f, 30.f)))
			g_captureMenuKey = true;
	}
	EndAnimatedSection();

	BeginAnimatedSection(2);
	ImGui::Text("������� ����: %s", menu::bLightTheme ? "�������" : "Ҹ����");
	if (ImGui::Button("������� ����", ImVec2(160.f, 30.f))) {
		menu::bLightTheme = !menu::bLightTheme;
		config.markDirty();
		LogRave(std::string("theme=") + (menu::bLightTheme ? "light" : "dark"));
	}
	ImGui::TextDisabled("������ ���� ����� ���������� ����� ����� ������");

	ImGui::Checkbox("���� ������������ �������", &menu::bToggleSound);
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	EndAnimatedSection();
}




static void DrawConfigTab() {
	BeginAnimatedSection(0);

	ImGui::TextDisabled("����: %s", config.configsDir.string().c_str());

	if (config.configFiles.empty()) {
		selectedConfigIndex = -1;
		ImGui::TextDisabled("���������� �������� ���� ���");
	}
	else {
		if (selectedConfigIndex >= static_cast<int>(config.configFiles.size()))
			selectedConfigIndex = -1;
		if (ImGui::BeginListBox("##configs", ImVec2(300.f, 160.f))) {
			for (int i = 0; i < static_cast<int>(config.configFiles.size()); ++i) {
				const bool selected = (selectedConfigIndex == i);
				if (ImGui::Selectable(config.configFiles[i].c_str(), selected))
					selectedConfigIndex = i;
				if (selected)
					ImGui::SetItemDefaultFocus();
			}
			ImGui::EndListBox();
		}
	}
	EndAnimatedSection();

	BeginAnimatedSection(1);
	ImGui::SetNextItemWidth(220.f);
	ImGui::InputTextWithHint("##cfgname", "��� �������", configName, sizeof(configName));
	ImGui::SameLine();
	if (ImGui::Button("���������", ImVec2(90.f, 30.f))) {
		const std::string name = configName[0] != '\0' ? std::string(configName) : "config";
		if (config.saveConfig(name)) {
			g_configStatus = "������ �������: " + name;
			g_statusTime = std::chrono::steady_clock::now();
			menu::lastConfigName = name;
			selectedConfigIndex = -1;
			config.refresh();
		}
		else {
			g_configStatus = "������ ����������";
			g_statusTime = std::chrono::steady_clock::now();
		}
	}

	const bool hasSelection = selectedConfigIndex >= 0 && selectedConfigIndex < static_cast<int>(config.configFiles.size());
	ImGui::BeginDisabled(!hasSelection);
	if (ImGui::Button("���������", ImVec2(120.f, 30.f))) {
		if (config.loadConfig(config.configFiles[selectedConfigIndex])) {
			g_configStatus = "������ ��������: " + config.configFiles[selectedConfigIndex];
			g_statusTime = std::chrono::steady_clock::now();
			menu::lastConfigName = config.configFiles[selectedConfigIndex];
			selectedConfigIndex = -1;
		}
		else {
			g_configStatus = "������ ��������";
			g_statusTime = std::chrono::steady_clock::now();
		}
	}
	ImGui::SameLine();
	if (ImGui::Button("�������", ImVec2(120.f, 30.f))) {
		if (config.deleteConfig(config.configFiles[selectedConfigIndex])) {
			g_configStatus = "������ �����";
			g_statusTime = std::chrono::steady_clock::now();
		}
		else {
			g_configStatus = "������ ��������";
			g_statusTime = std::chrono::steady_clock::now();
		}
		selectedConfigIndex = -1;
	}
	ImGui::EndDisabled();
	ImGui::SameLine();
	if (ImGui::Button("��������", ImVec2(100.f, 30.f))) {
		config.refresh();
		selectedConfigIndex = -1;
	}
	EndAnimatedSection();

	BeginAnimatedSection(2);

	for (int slot = 1; slot <= 5; ++slot) {
		char slotLabel[32];
		std::snprintf(slotLabel, sizeof(slotLabel), "���� %d", slot);
		if (ImGui::Button(slotLabel, ImVec2(70.f, 28.f))) {
			char slotName[32];
			std::snprintf(slotName, sizeof(slotName), "quick%d", slot);
			if (config.saveConfig(slotName)) {
				g_configStatus = std::string("������� ���������� � ") + slotName;
				g_statusTime = std::chrono::steady_clock::now();
				menu::lastConfigName = slotName;
			}
		}
		if (slot < 5)
			ImGui::SameLine();
	}
	ImGui::SameLine();
	ImGui::TextDisabled("������� ���������� � 5 ������");


	ToggleRow("##autosave", &menu::bAutoSaveConfig, menu::animAutoSave, "��������������");
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	ImGui::SetNextItemWidth(200.f);
	ImGui::SliderInt("�������� (��)", &options::autoSaveDelayMs, 500, 10000);
	if (ImGui::IsItemDeactivatedAfterEdit())
		config.markDirty();
	ImGui::TextDisabled("�������������� ����� �������� �������� ����� ������ ���������.");
	if (!menu::lastConfigName.empty()) {
		ImGui::Text("��������� ������: %s", menu::lastConfigName.c_str());
	}

	if (!g_configStatus.empty()) {
		const auto now = std::chrono::steady_clock::now();
		if (now - g_statusTime < std::chrono::seconds(3)) {
			ImGui::SameLine();
			ImGui::TextDisabled("%s", g_configStatus.c_str());
		}
		else {
			g_configStatus.clear();
		}
	}
	ImGui::TextDisabled("��������� ��� �������������, ��������, �������, ����� � ����.");
	EndAnimatedSection();
}

void guiStart() {
	RaveHandleMenuKeyCapture();
	LoadTabIcons();


	config.tickAutoSave();

	const int themeId = menu::bLightTheme ? 1 : 2;
	if (g_appliedTheme != themeId)
		setImguiStyle();

	ImGui::PushStyleVar(ImGuiStyleVar_Alpha, menu::menuAnim);
	ImGui::Begin("RaveX v2.18", nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
	ImGui::SetWindowSize(menuSize, ImGuiCond_Always);
	g_menuPos = ImGui::GetWindowPos();
	g_menuSize = ImGui::GetWindowSize();

	if (menu::menuAnim <= 0.001f)
	{
		ImGui::End();
		ImGui::PopStyleVar();
		return;
	}


	{
		ImDrawList* draw = ImGui::GetWindowDrawList();
		ImVec2 winPos = ImGui::GetWindowPos();
		ImVec2 winSize = ImGui::GetWindowSize();
		ImU32 headerColor = ImColor(255, 140, 0, (int)(255.f * menu::menuAnim));
		draw->AddRectFilled(ImVec2(winPos.x, winPos.y), ImVec2(winPos.x + winSize.x, winPos.y + 2.f), headerColor);
	}

	ImGui::Dummy(ImVec2(0.0f, 6.0f));


	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.f, 8.f));
	ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(4.f, 6.f));
	ImGui::BeginChild("LeftPane", ImVec2(leftPaneWidth, 0.f), ImGuiChildFlags_Border);

	auto tabButton = [&](const char* label, int index, const char* tabName) {
		const bool active = (selectedTab == index);
		ImDrawList* draw = ImGui::GetWindowDrawList();
		ImVec2 btnPos = ImGui::GetCursorScreenPos();
		ImVec2 btnSize = ImVec2(leftPaneWidth - 20.f, 44.f);
		const int a = static_cast<int>(255.f * menu::menuAnim);
		ImFont* font = ImGui::GetFont();

		const ImU32 textColor = active
			? ImColor(0, 0, 0, a)
			: (menu::bLightTheme ? ImColor(35, 38, 48, a) : ImColor(170, 178, 196, a));
		const ImU32 bgColor = active
			? ImColor(255, 140, 0, a)
			: (menu::bLightTheme ? ImColor(224, 227, 236, a) : ImColor(25, 28, 38, a));
		draw->AddRectFilled(btnPos, ImVec2(btnPos.x + btnSize.x, btnPos.y + btnSize.y), bgColor, 8.f);


		const float iconX = btnPos.x + 13.f;
		const float iconY = btnPos.y + 11.f;
		if (g_tabIconTextures[index] != nullptr) {
			draw->AddImage(reinterpret_cast<ImTextureID>(g_tabIconTextures[index]),
				ImVec2(iconX, iconY), ImVec2(iconX + 22.f, iconY + 22.f),
				ImVec2(0.f, 0.f), ImVec2(1.f, 1.f), ImColor(255, 255, 255, a));
		}
		else {
			draw->AddText(font, 18.f, ImVec2(btnPos.x + 15.f, btnPos.y + 12.f), textColor, kTabIconDefs[index].fa);
		}
		draw->AddText(font, 18.f, ImVec2(btnPos.x + 44.f, btnPos.y + 12.f), textColor, label);


		const bool clicked = ImGui::InvisibleButton(label, btnSize);

		if (clicked && selectedTab != index) {
			selectedTab = index;
			if (selectedTab == 5)
				config.refresh();
			LogRave(std::string("tab=") + tabName);
		}
	};

	tabButton("Combat", 0, "Combat");
	tabButton("Render", 1, "Render");
	tabButton("HUD", 2, "HUD");
	tabButton("Movement", 3, "Movement");
	tabButton("Misc", 4, "Misc");
	tabButton("Config", 5, "Config");

	ImGui::Dummy(ImVec2(0.f, 16.f));


	const float themeBtnY = std::max(ImGui::GetCursorPosY() + 10.f, ImGui::GetWindowHeight() - 52.f);
	ImGui::SetCursorPosY(themeBtnY);
	{
		ImDrawList* draw = ImGui::GetWindowDrawList();
		ImVec2 btnPos = ImGui::GetCursorScreenPos();
		ImVec2 btnSize = ImVec2(leftPaneWidth - 20.f, 36.f);
		const int a = static_cast<int>(255.f * menu::menuAnim);
		const ImU32 themeBg = menu::bLightTheme ? ImColor(224, 227, 236, a) : ImColor(35, 40, 54, a);
		const ImU32 themeText = menu::bLightTheme ? ImColor(35, 38, 48, a) : ImColor(220, 220, 220, a);
		draw->AddRectFilled(btnPos, ImVec2(btnPos.x + btnSize.x, btnPos.y + btnSize.y), themeBg, 8.f);

		const std::string themeLabel = std::string(menu::bLightTheme ? ICON_FA_SUN : ICON_FA_MOON) +
			(menu::bLightTheme ? "  ����: �������" : "  ����: Ҹ����");
		ImFont* font = ImGui::GetFont();
		const ImVec2 ts = font->CalcTextSizeA(16.f, FLT_MAX, 0.f, themeLabel.c_str());
		draw->AddText(font, 16.f, ImVec2(btnPos.x + (btnSize.x - ts.x) * 0.5f, btnPos.y + (btnSize.y - ts.y) * 0.5f), themeText, themeLabel.c_str());

		if (ImGui::InvisibleButton("##theme", btnSize)) {
			menu::bLightTheme = !menu::bLightTheme;
			config.markDirty();
			LogRave(std::string("theme=") + (menu::bLightTheme ? "light" : "dark"));
		}
	}

	ImGui::EndChild();
	ImGui::PopStyleVar(2);

	ImGui::SameLine();


	static int lastRenderedTab = -1;
	static bool wasMenuVisible = false;
	const bool justOpened = menu::bMenuVisible && !wasMenuVisible;
	wasMenuVisible = menu::bMenuVisible;
	const bool tabChanged = (lastRenderedTab != selectedTab) || justOpened;
	if (tabChanged) {
		lastRenderedTab = selectedTab;
		g_tabAnimElapsed = 0.f;
	}
	const float dt = std::clamp(ImGui::GetIO().DeltaTime, 0.f, 0.05f);
	g_tabAnimElapsed = std::min(g_tabAnimElapsed + dt, 1.f);
	const float tabProgress = std::clamp(g_tabAnimElapsed / 0.24f, 0.f, 1.f);
	const float tabEase = 1.f - std::pow(1.f - tabProgress, 3.f);
	g_tabBaseAlpha = menu::menuAnim;
	const float tabShiftX = (1.f - tabEase) * 14.f;


	ImGui::PushStyleVar(ImGuiStyleVar_Alpha, menu::menuAnim);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14.f + tabShiftX, 10.f));
	ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8.f, 8.f));
	ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(4.f, 4.f));
	ImGui::PushStyleVar(ImGuiStyleVar_IndentSpacing, 0.f);
	constexpr float footerHeight = 46.f;
	ImGui::BeginChild("RightPane", ImVec2(0.f, -footerHeight), ImGuiChildFlags_Border);
	if (tabChanged)
		ImGui::SetScrollY(0.f);

	switch (selectedTab) {
	case 0: DrawCombatTab(); break;
	case 1: DrawRenderTab(); break;
	case 2: DrawHudTab(); break;
	case 3: DrawMovementTab(); break;
	case 4: DrawMiscTab(); break;
	case 5: DrawConfigTab(); break;
	default: break;
	}

	ImGui::EndChild();
	ImGui::PopStyleVar(5);


	{
		ImDrawList* draw = ImGui::GetWindowDrawList();
		const ImVec2 winPos = ImGui::GetWindowPos();
		const ImVec2 winSize = ImGui::GetWindowSize();
		const int alpha = static_cast<int>(255.f * menu::menuAnim);
		const float footerTop = winPos.y + winSize.y - footerHeight;

		const ImU32 sepColor = menu::bLightTheme
			? ImColor(205, 208, 218, alpha)
			: ImColor(42, 46, 58, alpha);
		draw->AddLine(ImVec2(winPos.x + leftPaneWidth, footerTop), ImVec2(winPos.x + winSize.x, footerTop), sepColor, 1.f);

		ImFont* font = largeFont != nullptr ? largeFont : ImGui::GetFont();
		const ImU32 titleColor = menu::bLightTheme
			? ImColor(20, 22, 28, alpha)
			: ImColor(255, 255, 255, alpha);
		const ImU32 versionColor = ImColor(142, 148, 164, alpha);

		const float titleFontSize = 22.f;
		const float versionFontSize = 14.f;
		const char* versionText = "v2.18  |  CS2";
		const ImVec2 titleSize = font->CalcTextSizeA(titleFontSize, FLT_MAX, 0.f, "RaveX");
		const ImVec2 versionSize = font->CalcTextSizeA(versionFontSize, FLT_MAX, 0.f, versionText);

		const float logoSize = 30.f;
		const float logoX = winPos.x + winSize.x - 16.f - logoSize;
		const float logoY = footerTop + (footerHeight - logoSize) * 0.5f;
		if (g_menuLogoTexture != nullptr) {
			draw->AddImage(reinterpret_cast<ImTextureID>(g_menuLogoTexture),
				ImVec2(logoX, logoY),
				ImVec2(logoX + logoSize, logoY + logoSize),
				ImVec2(0.f, 0.f), ImVec2(1.f, 1.f), ImColor(255, 255, 255, alpha));
		}

		const float rightEdge = (g_menuLogoTexture != nullptr) ? (logoX - 10.f) : (winPos.x + winSize.x - 16.f);
		const float versionX = rightEdge - versionSize.x;
		const float titleX = versionX - 8.f - titleSize.x;
		const float titleY = footerTop + (footerHeight - titleSize.y) * 0.5f;
		const float versionY = titleY + (titleSize.y - versionSize.y) * 0.5f + 1.f;

		draw->AddText(font, titleFontSize, ImVec2(titleX, titleY), titleColor, "RaveX");
		draw->AddText(font, versionFontSize, ImVec2(versionX, versionY), versionColor, versionText);
	}

	ImGui::End();
	ImGui::PopStyleVar();
}
