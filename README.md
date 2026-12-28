# SOTF Visual
![Logo](src/assets/logo.png)

An in-game menu for Sons Of The Forest. I made it because my laptop could not keep a steady frame rate in the forest during co-op, and it grew a few things we wanted while playing.

It attaches to a game that is already running, and can be taken out again without restarting. Game files are not modified.

![Modes tab](docs/modes.png)

## What it does

- **Performance / Potato presets.** Performance keeps the picture sharp. Potato trades sharpness for as many frames as it can get.
- **Auto test.** Stand where it lags, and in about two minutes it measures every switch in that spot and keeps only the ones that actually add FPS on your PC.
- **Remove what you don't need:** tree leaves, leafy bushes, grass, rain drops, shadows, clouds, screen effects, motion blur.
- **Markers** for enemies, animals, useful loot, cave entrances and your friends. Only you see them.
- **Screen extras:** crosshair, compass with day and time, night vision, stronger colours, hold-to-zoom, and a readable copy of Kelvin's notepad.
- **Configs.** Save a setup under a name, switch with one click, send the file to a friend.

| Remove | Markers | Menu style |
|---|---|---|
| ![Remove tab](docs/remove.png) | ![Markers tab](docs/markers.png) | ![Menu style tab](docs/style.png) |

The menu and the launcher are in Russian.

![Launcher](docs/launcher.png)

## Using it

1. Download the zip from [Releases](../../releases) and unpack it anywhere. Keep `SotfVisual.exe` and `SotfVisual.dll` together.
2. Start the game and load into a world.
3. Run `SotfVisual.exe` and press **Подключить к игре** (connect).
4. Tap **right Shift** in game to open the menu.

To remove it, press **Вычистить** in the menu or the clean-up button in the launcher. Everything it changed is put back.

If the game runs as administrator, run the launcher as administrator too. Windows or an antivirus may warn about it, since it loads a DLL into another program; if you would rather not trust my binary, build it yourself.

Settings, saved configs and the log are in `%AppData%\MultiVisuals\SotfVisual`. If something breaks, `SotfVisual.log` there is the first thing to look at. If the game dies while settings are being applied, the next start comes up with original graphics.

## Status

Written for the current Steam build (Unity 2022.2.16f1, Direct3D 11), 64-bit Windows 10/11. A game update can break it.

3.2 has been checked against a test stand-in and the game's `GameAssembly.dll`, but has not had a long real session yet. Reports are welcome in Issues.

## Building

You need Visual Studio 2026 (Community or Build Tools) with the C++ workload.

```bat
src\build.bat
```

The result is in `src\out`. `src\build.bat test` also builds the test tool, which can check the game symbols and render the menu to PNG files:

```bat
src\out\test.exe engine "C:\path\to\Sons Of The Forest"
```

## How it works

The launcher installs an ordinary Windows message hook on the game's main thread, and Windows loads the DLL there. Settings are read and changed through the public IL2CPP API, and every original value is kept so it can be restored. Markers and the HUD are drawn into the game's frame with Direct3D 11. The menu is a separate small window painted in software, so it stays sharp even in Potato mode.

| File | |
|---|---|
| `engine.cpp` | graphics settings |
| `visuals.cpp` | markers, night vision, zoom |
| `overlay.cpp` | in-frame drawing |
| `menu.cpp`, `canvas.h` | the menu |
| `configs.cpp` | settings files |
| `tune.cpp` | auto test |
| `launcher.cpp` | `SotfVisual.exe` |

---

Unofficial fan project, not affiliated with Endnight Games or Newnight. Icons are from [Font Awesome Free](THIRD-PARTY.md).
