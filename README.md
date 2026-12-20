# RaveX_CS2

Open external CS2 cheat/overlay written in C++20 for Visual Studio 2022 Enterprise (x64, DLL).

## Project Structure

```
RaveX_CS2/
├── main.cpp                 # DLL entry point, overlay loop
├── RaveX.vcxproj            # Visual Studio 2022 project file
├── RaveX.sln                # Solution file
├── README.md                # This file
│
├── combat/                  # Combat-related modules
│   ├── aimbot.hpp           # Aimbot declarations
│   ├── aimbot.cpp           # Aimbot implementation (head aim, RCS, target lock, instant kill)
│   ├── triggerbot.hpp       # TriggerBot declarations
│   ├── triggerbot.cpp       # TriggerBot implementation (instant fire on crosshair target)
│   ├── autoknife.hpp        # AutoKnife declarations
│   └── autoknife.cpp        # AutoKnife implementation (auto-switch to knife)
│
├── movement/                # Movement-related modules
│   ├── movement.hpp         # BHop and Strafe declarations
│   ├── bhop.cpp             # Auto BHop implementation
│   └── strafe.cpp           # Air strafe implementation
│
├── render/                  # Rendering and visual modules
│   ├── visuals.hpp          # ESP, Chams, Tracers, ShotLine declarations
│   ├── visuals.cpp          # ESP, Chams, Tracers, ShotLine implementation
│   ├── overlay.hpp          # Overlay window and D3D11 declarations
│   ├── overlay.cpp          # Overlay window and D3D11 implementation
│   ├── norender.hpp         # NoRender module declarations
│   ├── norender.cpp         # NoRender implementation (ConVar manipulation)
│   ├── handfov.hpp          # HandFOV declarations
│   ├── handfov.cpp          # HandFOV implementation (viewmodel offsets)
│   ├── freelook.hpp         # FreeLook declarations
│   └── freelook.cpp         # FreeLook implementation (third-person camera)
│
├── hud/                     # HUD overlay modules
│   ├── hud.hpp              # FPS counter, Session timer, HitMark, Watermark declarations
│   └── hud.cpp              # HUD overlay implementation
│
├── misc/                    # Miscellaneous modules
│   ├── misc.hpp             # AutoTwerk declarations
│   └── misc.cpp             # AutoTwerk implementation
│
├── ui/                      # User interface
│   ├── gui.hpp              # ImGui menu declarations
│   ├── gui_simple.cpp       # ImGui menu implementation (tabs, toggles, key binds, styling)
│   └── fonts.hpp            # Font configuration
│
├── core/                    # Core engine and utilities
│   ├── cheat.hpp            # Main cheat loop declarations
│   ├── cheat.cpp            # Main cheat loop implementation (entity iteration, aimbot trigger)
│   ├── offsets.hpp          # Offsets class, ConVar cache, field offsets
│   ├── offsets.cpp          # Offsets initialization, ConVar scanning
│   ├── config.hpp           # Config save/load declarations
│   ├── config.cpp           # Config serialization (JSON)
│   ├── datatypes.hpp        # Data structures (Vec3, Vec2, Matrix, BoneJointPos, etc.)
│   ├── datatypes.cpp        # Vector/matrix operators
│   ├── math_utils.hpp       # Math utilities
│   ├── math.cpp             # Math implementation
│   ├── memory_utils.hpp     # Memory read/write declarations
│   ├── memory_utils.cpp     # Memory read/write implementation
│   ├── log.hpp              # Logging declarations
│   ├── log.cpp              # Debug logging to file
│   ├── paths.hpp            # Path utilities
│   ├── signature_scanner.hpp# Pattern scanning declarations
│   └── signature_scanner.cpp# Pattern scanning implementation
│
├── imgui/                   # Dear ImGui (third-party)
│   ├── imgui.hpp
│   ├── imgui.cpp
│   ├── imgui_draw.cpp
│   ├── imgui_widgets.cpp
│   ├── imgui_tables.cpp
│   ├── imgui_demo.cpp
│   ├── imgui_internal.hpp
│   ├── imgui_impl_dx11.hpp
│   ├── imgui_impl_dx11.cpp
│   ├── imgui_impl_win32.hpp
│   ├── imgui_impl_win32.cpp
│   ├── imconfig.hpp
│   ├── imstb_rectpack.hpp
│   ├── imstb_textedit.hpp
│   └── imstb_truetype.hpp
│
└── third_party/
    └── json.hpp             # JSON for Modern C++ (header-only)
```

## Features

### Combat Tab
- **Aimbot** - Head/Neck/Chest/Smart bone targeting, FOV radius, smooth aim, deadzone, max distance, hit chance, dynamic FOV, visible check, target lock, instant kill (auto-fire when on target), RCS compensation
- **TriggerBot** - Instant fire when crosshair is on enemy, configurable delay, visible check option, instant kill (aims to head before shooting)
- **AntiAim** - Yaw spin speed, pitch offset
- **AutoKnife** - Auto-switch to knife when enemy is within distance

### Render Tab
- **ESP** - 2D box (fill, lines, rounding), 3D box, skeleton, health bar, player name, view direction, team filter
- **Tracers** - Lines from crosshair to enemy head, team filter
- **Shot Line** - Bullet trajectory line with impact marker (head/neck/body colors)
- **Chams** - Filled model coloring (Neon, Glass, Wireframe, Flat styles), players/weapons/bomb, visible and occluded colors
- **NoFlash** - Removes flashbang effect
- **NoSmoke** - Removes smoke grenades
- **NoSky** - Disables sky rendering (r_sky)
- **NoFog** - Disables fog (fog_enable, fog_override)
- **NoShadows** - Disables shadows (r_shadows, cl_csm_cascade_count)
- **Low Poly Models** - Reduces model LOD (cl_lod)
- **Disable Post Processing** - Disables post-processing (mat_postprocess_enable)
- **No Ragdolls** - Disables ragdolls (cl_ragdoll_enable, phys_ragdoll)
- **HitMark** - Animated crosshair hitmarker on enemy damage
- **HandFov** - Viewmodel FOV and offset adjustment
- **FreeLook** - Third-person camera (requires sv_cheats)

### Movement Tab
- **BHop** - Auto jump on ground contact
- **Strafe** - Air strafe with A/D based on mouse movement

### HUD Tab
- **FPS Counter** - FPS overlay in top-left corner
- **Session Timer** - Session time overlay in top-right corner
- **Watermark** - RaveX version watermark with logo in top-left corner (framed)

### Misc Tab
- **AutoTwerk** - Auto crouch spam with detectable crouch key
- Menu key binding, theme switching (light/dark), toggle sound

### Config Tab
- Save/load configurations (JSON), 5 quick-save slots, auto-save with delay

## Build Instructions

1. Open `RaveX.sln` in Visual Studio 2022 Enterprise
2. Select configuration: **Release**, platform: **x64**
3. Build: `Build > Build Solution` or `MSBuild RaveX.sln /p:Configuration=Release /p:Platform=x64`
4. Output: `x64\Release\RaveX.dll`

## Offsets

Offsets are loaded from JSON dumps placed in:
`C:\Users\<User>\Documents\RaveX\Offsets\`

Required files:
- `offsetsDump.json` - Base offsets (viewMatrix, entityList, etc.)
- `clientDump.json` - Client field offsets (m_iHealth, m_iTeamNum, m_bGlowing, etc.)

## Requirements

- Visual Studio 2022 Enterprise
- Windows 10/11
- CS2 (Counter-Strike 2) installed via Steam

## Notes

- All source files use `.hpp` extension for C++ headers
- No comments in source code (stripped for repository release)
- External cheat - runs as DLL overlay, does not modify game memory directly for aimbot (writes view angles via memory)
- ConVar manipulation used for NoRender modules (fog, shadows, post-processing, etc.)
