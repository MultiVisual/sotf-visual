<div align="center">

<img src="src/assets/logo.png" alt="SOTF Visual Logo" width="140" />

# SOTF Visual

**In-game performance & visual menu for Sons Of The Forest — FPS presets, 2-minute hardware auto-tune, declutter toggles, markers, and screen extras in a razor-sharp layered glass window.**

[![English](https://img.shields.io/badge/lang-English-FF387C?style=flat-square)](README.md)
[![Українська](https://img.shields.io/badge/lang-%D0%A3%D0%BA%D1%80%D0%B0%D1%97%D0%BD%D1%81%D1%8C%D0%BA%D0%B0-1E1F26?style=flat-square)](README.uk.md)
[![Русский](https://img.shields.io/badge/lang-%D0%A0%D1%83%D1%81%D1%81%D0%BA%D0%B8%D0%B9-1E1F26?style=flat-square)](README.ru.md)

<p>
  <a href="https://github.com/MultiVisual/sotf-visual/releases/latest"><img src="https://img.shields.io/github/v/release/MultiVisual/sotf-visual?style=for-the-badge&color=FF387C&label=RELEASE" alt="Latest Release" /></a>
  <a href="https://github.com/MultiVisual/sotf-visual/releases"><img src="https://img.shields.io/github/downloads/MultiVisual/sotf-visual/total?style=for-the-badge&color=FFB03A&label=DOWNLOADS" alt="Downloads" /></a>
  <img src="https://img.shields.io/badge/License-All_Rights_Reserved-1E1F26?style=for-the-badge" alt="License" />
  <img src="https://img.shields.io/badge/Platform-Windows_10%2F11_(x64)-0078D6?style=for-the-badge&logo=windows&logoColor=white" alt="Windows" />
  <img src="https://img.shields.io/badge/Stack-C%2B%2B17_%7C_D3D11_%7C_IL2CPP-00599C?style=for-the-badge&logo=cplusplus&logoColor=white" alt="Tech Stack" />
  <a href="https://discord.gg/PhByFpv6pc"><img src="https://img.shields.io/badge/Discord-Join_Community-5865F2?style=for-the-badge&logo=discord&logoColor=white" alt="Discord" /></a>
</p>

**[Download](#download)** • **[Showcase](#showcase)** • **[Features](#features)** • **[Quick Start](#quick-start)** • **[Build](#build)** • **[Architecture](#architecture)** • **[Community](#community)**

</div>

---

<a id="download"></a>
## ⬇️ Download

<div align="center">

<a href="https://github.com/MultiVisual/sotf-visual/releases/latest">
  <img src="https://img.shields.io/badge/Download_Latest_Release-SotfVisual.exe_(v3.3)-FF387C?style=for-the-badge&logo=github&logoColor=white" alt="Download Latest Release" />
</a>

</div>

<br />

| Artifact | Platform | Size | Requirements |
| :--- | :--- | :--- | :--- |
| **`SotfVisual.exe`** (the mod DLL is inside) | Windows 10 / 11 (x64) | ~1.84 MB | Sons Of The Forest (Steam, Unity 2022.2.16f1, Direct3D 11) |

> [!NOTE]
> Game files are **never modified**. Every original graphics value is saved before changing and fully restored when you detach (`Вычистить`). If the game crashes while applying settings, the next launch starts cleanly with original graphics.

> [!IMPORTANT]
> Version **3.3** is validated against the test stand-in and the game's `GameAssembly.dll`, and welcomes real co-op session reports in Issues. Because it loads a DLL into another process without a code signature, Windows/AV warnings may appear.

---

<a id="showcase"></a>
## 🖼️ Showcase

<div align="center">
  <img src="docs/modes.png" alt="SOTF Visual Modes tab" width="820" />
  <p><em>Modes & FPS presets tab inside the software-rendered layered glass menu (stays razor-sharp even in Potato mode)</em></p>
</div>

| Remove Tab | Markers Tab | Menu Style Tab |
| :---: | :---: | :---: |
| <img src="docs/remove.png" width="280" alt="Remove tab" /> | <img src="docs/markers.png" width="280" alt="Markers tab" /> | <img src="docs/style.png" width="280" alt="Style tab" /> |

<div align="center">
  <img src="docs/launcher.png" alt="SOTF Visual Launcher" width="380" />
  <p><em>One-click Win32 launcher</em></p>
</div>

---

<a id="features"></a>
## ✨ Key Features

- **🚀 Performance & Potato FPS Presets** — **Performance** keeps the image crisp while trimming heavy passes; **Potato** sacrifices texture/scale clarity for maximum FPS. The menu itself runs in a separate software-rendered layered window so text stays sharp at any render scale.
- **🧪 2-Minute Hardware Auto-Tune** — Stand in a laggy forest spot and let `tune.cpp` benchmark every toggle individually, automatically keeping only the switches that deliver real FPS gains on your PC.
- **🌿 Granular World Declutter** — Toggle tree leaves, leafy bushes, grass, rain drops, shadows, clouds, screen FX, motion blur, render scale, LOD distance, and texture mip limits.
- **📍 Client-Side Markers** — Track enemies, animals, useful loot, cave entrances, and friends up to your chosen distance (only visible to you).
- **🔭 Screen & Co-Op Extras** — Crosshair, compass with day/time, night vision, stronger color boost, hold-to-zoom (`Alt`), and a crisp readable copy of Kelvin's notepad.
- **💾 Named Configs & Instant Restore** — Save named setups, switch in one click, share files with friends, and cleanly revert everything with **Вычистить** without restarting the game.

> [!TIP]
> The menu and launcher UI are in **Russian**.

---

<a id="quick-start"></a>
## 🚀 Quick Start & Usage

1. Download **`SotfVisual.exe`** from [Releases](https://github.com/MultiVisual/sotf-visual/releases/latest). That one file is the whole thing.
2. Launch Sons Of The Forest and load into a world.
3. Run **`SotfVisual.exe`** and click **Подключить к игре** (Connect).
4. Tap **Right Shift** in-game to toggle the menu.

To remove completely, press **Вычистить** in the menu or the clean-up button in the launcher — all original graphics values are restored.

The launcher also has **Discord** and **GitHub** buttons. The first successful connect on a computer opens the [Discord server](https://discord.com/invite/PhByFpv6pc) and the [GitHub profile](https://github.com/MultiVisual) once.

| Control | Action |
| :--- | :--- |
| **Right Shift** (tap) | Open or close the layered glass menu |
| **`Alt`** (hold, configurable) | Zoom magnification |
| **Вычистить** | Cleanly restore all game settings and unload |

<details>
<summary><b>📁 Settings, Configs, Logs & Admin Tip</b></summary>

- If the game runs as **Administrator**, run `SotfVisual.exe` as Administrator too.
- Settings, saved configs, and runtime log live in `%AppData%\MultiVisuals\SotfVisual` (`SotfVisual.log`).
- Old settings from earlier versions are automatically imported on first launch.

</details>

---

<a id="build"></a>
## 🛠️ Build from Source

Requires **Visual Studio 2026** (Community or Build Tools) with the **Desktop development with C++** workload.

```bat
:: Build src\out\SotfVisual.exe (the mod DLL is embedded in it)
src\build.bat

:: Also build offline test tools (no game needed for menu PNGs)
src\build.bat test

:: Verify game symbols against your installed Sons Of The Forest
src\out\test.exe engine "C:\path\to\Sons Of The Forest"
```

---

<a id="architecture"></a>
## 🧠 Architecture

The launcher installs a standard Windows message hook on the game's main thread so Windows loads the mod DLL, which `SotfVisual.exe` carries inside and unpacks to `%AppData%\MultiVisuals\SotfVisual`. Graphics settings are read and adjusted through Unity's public **IL2CPP API** (`engine.cpp`), with original values tracked for guaranteed rollback. Markers and HUD elements render inside the game's **Direct3D 11** frame (`overlay.cpp`, `overlay.hlsl`), while the menu renders in its own software-composited layered window (`menu.cpp`, `canvas.h`).

<details>
<summary><b>📂 Source Layout (<code>src/</code>)</b></summary>

| File | Responsibility |
| :--- | :--- |
| `engine.cpp`, `il2cpp.h` | IL2CPP graphics settings read/write & safe restore |
| `visuals.cpp` | Markers, night vision, color boost, hold-to-zoom, Kelvin's notepad |
| `overlay.cpp`, `overlay.hlsl` | Direct3D 11 in-frame drawing & shaders |
| `menu.cpp`, `canvas.h`, `measure.h`, `theme.h` | Software-rendered layered Liquid Glass menu |
| `configs.cpp` | Named INI configs & crash-safe flag handling |
| `tune.cpp`, `boost.cpp` | 2-minute FPS auto-tune benchmark & process priority boost |
| `launcher.cpp`, `main.cpp` | `SotfVisual.exe` launcher & DLL lifecycle |

</details>

---

<a id="community"></a>
## 🌐 Links & Community

<div align="center">

[![Discord](https://img.shields.io/badge/Discord-Multi_Visual-5865F2?style=for-the-badge&logo=discord&logoColor=white)](https://discord.gg/PhByFpv6pc)
[![MultiVisual Profile](https://img.shields.io/badge/MultiVisual-GitHub_Profile-181717?style=for-the-badge&logo=github)](https://github.com/MultiVisual)
[![Changelog](https://img.shields.io/badge/Changelog-Read_Notes-FFB03A?style=for-the-badge&logo=readthedocs&logoColor=111216)](CHANGELOG.md)
[![Report Bug](https://img.shields.io/badge/Issues-Report_Bug-E60039?style=for-the-badge&logo=github)](https://github.com/MultiVisual/sotf-visual/issues/new)
[![Third-Party](https://img.shields.io/badge/Credits-Third--Party-1E1F26?style=for-the-badge)](THIRD-PARTY.md)

</div>

---

<div align="center">
  <sub>Unofficial fan project — not affiliated with Endnight Games or Newnight. Icons are from <a href="THIRD-PARTY.md">Font Awesome Free</a> (SIL OFL 1.1).</sub>
</div>
