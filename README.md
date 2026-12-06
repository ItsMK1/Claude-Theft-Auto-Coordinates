# Florinida Coords 2.0

A portable Windows x64 companion for reading player coordinates and heading in GTA VI story mode. Show them over the game or copy them for a callout, vehicle pad or teleport destination. Florinida Coords works independently of the TKFR police mod.

## Quick start

1. Download **Florinida-Coords.zip** from [GitHub Releases](https://github.com/ItsMK1/Claude-Theft-Auto-Coordinates/releases/latest) and extract all three files into a folder of your choice.
2. Open **Florinida Coords.exe** once and check **Automatically show coordinates when the game starts**. Launch your game as usual. When its window has focus, the companion recognizes a supported game image and attaches. For manual use, leave the box unchecked and select the game window.
3. Enter free roam. Choose **Show XYZ** or **Show XYZH**. Press **period (.)** while the game has focus to hide or restore the selected overlay. You can minimize the companion. For the overlay, use windowed or borderless mode.
4. Click **Copy XYZ** for three comma-separated coordinates, or **Copy XYZH** to append heading. Either button takes a fresh reading regardless of the display mode. Clipboard coordinates have three decimal places and heading has six. If only the heading is unavailable, you can still copy XYZ.

## Upgrading from 1.x

Exit the old companion from its tray menu before opening **Florinida Coords.exe**. Keep your existing **XYZ.ini** when extracting. If you use automatic startup, enable it once in the renamed executable to update the sign-in entry.

## Automatic startup

The checkbox starts detection immediately and registers this copy of the app to run quietly at Windows sign-in for your account. Choose a permanent folder before enabling it. When idle, the companion checks the foreground window every two seconds for the supported game image. When the game closes, it waits for the next session. Game detection works independently of the launcher's filename, window title and install path.

With auto-start enabled, closing the panel keeps the companion in the notification area. Double-click its icon or open the EXE again for the controls. Right-click the icon and choose **Exit for this session** to stop it until the next sign-in. To uninstall or move the app, open the panel, uncheck auto-start, close it and remove or move its folder. Enable the setting again after moving. In manual mode, closing the panel exits the app.

## Heading

**H is the entity heading in radians**, in the units used by Scarlett 1.0.2.1's `GET_ENTITY_HEADING`. North is 0, west is π/2 (1.570796), south is π (3.141593), and east is 3π/2 (4.712389). Turning the camera alone leaves H unchanged. The reader follows the game's seated transform when present.

On this build, the native calculates `atan2f(right.y, forward.y)` and adds a full turn to a negative result. Florinida Coords uses the same two components, including on slopes. The HUD labels H in radians. The clipboard contains numbers only.

Game discovery and sampling now run on a worker thread. While a player is available, the companion requests updates about every 33 ms. It repaints changed values and repositions the overlay when the game window moves.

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
| `Off` or `0` | Control the overlay with the companion's Show options |

An unrecognized setting falls back to period.

## Compatibility

The verified title layout is **Scarlett 1.0.2.1**. The reader identifies the loaded game image and checks that the player transform is valid before displaying coordinates.

| Setup | Verification |
| --- | --- |
| LARP v1.1.8 · Series X | Verified switching between XYZ and XYZH in a running session. |
| Darner 1 | Its cached title image passed the coordinate test with a known position. Live play remains untested. |
| Best 1 (VIctory-NVIDIA) | Its cached title image passed the same test under a different filename. Live play remains untested. |
| Series S | Live play remains untested. |

If the companion is waiting for a player, enter free roam. If it is waiting for an image, check the selected window. Launchers that hide the title from Windows' module list or strip its build record cannot be identified by this version. A recognized title with a different layout shows **Game revision unsupported**. For **Access denied**, run the companion and the game at the same permission level.

## Build and test

From the project root on Windows with Visual Studio 2022 x64 C++ tools and a Windows SDK:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\build.ps1 -Test
```

The script compiles the companion, checks hotkey parsing and creates **out/Florinida-Coords.zip**. The player ZIP contains only **Florinida Coords.exe**, **XYZ.ini** and this **README.md**.

Application and position-reader code live in **src/**. The optional image test in **tests/** uses a test player in its own process to check signed world coordinates, four cardinal headings, a tilted pose, seated heading, clipboard formatting and missing player data.

```powershell
.\out\build\check.exe --image 'C:\path\to\your\title-image.dll'
```
