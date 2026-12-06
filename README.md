# TKFR XYZ

A portable Windows x64 companion for reading your player's world coordinates in GTA VI story mode. Use the in-game overlay when scouting locations, or copy a position as three comma-separated numbers. TKFR XYZ works independently of the TKFR police mod.

## Quick start

1. Download **TKFR-XYZ.zip** from [GitHub Releases](https://github.com/ItsMK1/TKFR-XYZ/releases/latest) and extract all three files into a folder of your choice.
2. Launch the game normally and run **TKFR-XYZ.exe**. The companion selects the game automatically when exactly one window title starts with **Americas**. For a different title or multiple sessions, click **Refresh** and select the game window.
3. Enter free roam. Press **period (.)** while the game has focus to hide or show XYZ. You can minimize the companion. For the overlay, use windowed or borderless mode.
4. Click **Copy XYZ** in the companion to copy a fresh reading. The overlay rounds to two decimals and the clipboard keeps three.

Close the companion to stop it. Delete its folder to uninstall. It reads the running process and keeps coordinates in memory. Your launcher, saves, caches and bindings stay in your game folder.

## Change the shortcut

Open **XYZ.ini** next to the executable, edit **ToggleHUD**, save, then restart the companion. For example, to use F10 alongside TKFR's period-key Tools menu:

```ini
[Keyboard]
ToggleHUD=F10
```

| Value | Effect |
| --- | --- |
| `Period` or `.` | Period key (default) |
| `F1` through `F24` | Function key |
| `A` through `Z` | Letter key |
| `0xBE` or `190` | Windows virtual-key code, shown here for period |
| `Off` or `0` | Control the overlay with the companion's checkbox |

An unrecognized setting falls back to period.

## Compatibility

The verified title layout is **Scarlett 1.0.2.1**. The reader identifies the loaded game image and checks that the player transform is valid before displaying coordinates.

| Setup | Verification |
| --- | --- |
| LARP v1.1.8 · Series X | The companion displayed live player XYZ in a running session. |
| Darner 1 | Its cached title image passed the coordinate test with a known position. Live play remains untested. |
| Best 1 (VIctory-NVIDIA) | Its cached title image passed the same test under a different filename. Live play remains untested. |
| Series S | Live play remains untested. |

If the companion is waiting for a player, enter free roam. If it is waiting for an image, check the selected window. Launchers that hide the title from Windows' module list or strip its build record cannot be identified by this version. A recognized title with a different layout shows **Game revision unsupported**. For **Access denied**, run the companion and the game at the same permission level.

## Build and test

From the project root on Windows with Visual Studio 2022 x64 C++ tools and a Windows SDK:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\build.ps1 -Test
```

The script compiles the companion, checks hotkey parsing and creates **out/TKFR-XYZ.zip**. The player ZIP contains only **TKFR-XYZ.exe**, **XYZ.ini** and this **README.md**.

Application and position-reader code live in **src/**. The optional image test in **tests/** accepts a local copy of a supported cached title DLL. It checks loading, signed world coordinates and invalid or missing player data using a test position in its own process.

```powershell
.\out\build\check.exe --image 'C:\path\to\your\title-image.dll'
```
