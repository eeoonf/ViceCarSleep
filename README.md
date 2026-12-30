# CarSleep (`CarSleep.asi`)

![Vice CarSleep Banner](assets/banner.jpg)

A lightweight C++ [ViceHook](https://github.com/0x000NULL/vicehook) plugin for **Grand Theft Auto VI** (Xbox Series build via Vodka / Larp) that lets you rest and sleep on the back seat of your car.

> **Version:** `v0.2.1`  
> **Requirements:** [ViceHook](https://github.com/0x000NULL/vicehook/releases) `0.16.0` or newer (tested on `0.29.2`)

---

## Features

- **Smart Rear-Seat Detection:** Walk up to either rear door of a stationary, unlocked, driverless 4-door vehicle with a back seat (`3+` seats and rear doors).
- **Owned & Last-Used Vehicle Filter:** Works on your own registered/personal vehicles as well as your current last-used vehicle (matching the game's grey stolen-vehicle map marker), while ignoring locked or random parked NPC cars.
- **Animated Rear-Seat Entry & Seated Sleep:**
  - Enters the nearest free rear seat with the real door-opening animation (`TASK_ENTER_VEHICLE`).
  - Plays a seated fall-asleep animation for both Jason and Lucia (`ambient@scenarios@sit@chair@fallasleep`) before fading, and smoothly sits back upright upon waking.
- **Phone-Aware:** No rear-seat prompt while the phone is out, so `A` and `B` stay with the phone.
- **GTA VI-Styled Sleep Dialog:**
  - Bottom-right rounded clock pill showing the live in-game time.
  - Native GTA VI context prompts (`hudPromptFor`) + matching `ALARM` switcher with automatic Gamepad D-Pad / Keyboard Arrow keycap icons.
  - Draws a row itself when another prompt of the game takes its button (next to a petrol pump, for one).
  - Smart default wake-up target based on current time of day (**Morning 07:00**, **Noon 12:00**, **Evening 19:00**, **Night 00:00**).
  - Automatically hides when opening the Pause Menu, Settings, or Map, and closes cleanly right after waking up.
- **Time Skip & Full Rested-State Recovery:** Advances the in-game clock to the chosen time of day, clears the character's Tired state by updating their internal last-sleep record (game build 1.0.2.1), and restores health, full well-rested stamina cap, recharge rates, and focus.
- **All 13 Game Languages Built-In:** Automatically detects the active GTA VI language live via `LOCALIZATION::GET_CURRENT_LANGUAGE()` (`en`, `de`, `fr`, `it`, `es`, `es-MX`, `pt-BR`, `pl`, `ru`, `ko`, `ja`, `zh-TW`, `zh-CN`) including 12h/24h clock formatting — with zero external language files.
- **Zero External Dependencies:** Statically linked C++ runtime (`/MT`) and procedural anti-aliased UI textures — just drop in one `.asi` file.

---

## Installation

1. Install [ViceHook](https://github.com/0x000NULL/vicehook/releases) (`0.16.0` or newer).
2. Download `CarSleep.asi` (or extract `CarSleep-vX.Y.Z.zip`) from the [Releases](../../releases) page.
3. Copy `CarSleep.asi` into your `mods` folder next to `ViceHook.dll` (for example `%LOCALAPPDATA%\vodka\mods` or `%LOCALAPPDATA%\larp\mods`).
4. Start the game (or press `Insert` in-game to hot-reload plugins).

> **Note:** Do not bundle `ViceHook.dll` with this mod — always install ViceHook from its official release page.

---

## Controls

| Action | Gamepad | Keyboard |
|---|---|---|
| Enter back seat (standing by rear door) | `A` / `Cross` | `E` |
| Change wake-up time (`ALARM`) | `D-Pad Up / Down` | `Arrow Up / Down` |
| Confirm sleep (`SLEEP UNTIL ...`) | `A` / `Cross` | `E`, `Enter`, or native prompt key |
| Cancel / Exit back seat (`BACK`) | `B` / `Circle` | `Backspace` or native prompt key |

---

## Building from Source

### Prerequisites

- **Windows (x64)**
- **Visual Studio 2022** or **Visual Studio 2022 Build Tools** (Desktop development with C++ workload, MSVC x64)
- **CMake 3.21+** (included with Visual Studio 2022)

The required ViceHook SDK headers and import library are already included in `sdk/`, so no separate SDK download is needed. CMake downloads [MinHook](https://github.com/TsudaKageyu/minhook) 1.3.4 (needs Git) and links it in.

### Build Steps (Visual Studio 2022 Generator)

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

The compiled plugin will be at:

```text
build\Release\CarSleep.asi
```

### Optional: Auto-Deploy After Build

Pass `-DCARSLEEP_DEPLOY_DIR` during CMake configuration to automatically copy `CarSleep.asi` into your mods folder after every build:

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DCARSLEEP_DEPLOY_DIR="$env:LOCALAPPDATA\vodka\mods"
cmake --build build --config Release
```

---

## Creating a GitHub Release

This repository includes two GitHub Actions workflows:

- **`.github/workflows/build.yml`** — builds `CarSleep.asi` (x64 Release) on every push and pull request and uploads it as a CI artifact.
- **`.github/workflows/release.yml`** — automatically builds `CarSleep.asi`, packages `CarSleep-<tag>.zip` + `SHA256SUMS.txt`, and attaches all files to a GitHub Release whenever you push a version tag:

```bash
git tag v0.1.0
git push origin v0.1.0
```

You can also trigger a release manually from the **Actions → Release → Run workflow** button.

---

## Logs & Troubleshooting

`CarSleep.asi` writes diagnostics to `CarSleep.log` right next to `ViceHook.log` (and mirrors key entries to `ViceHook.log`). Check `CarSleep.log` if a vehicle is not detected or if you want to report a bug.

---

## Roadmap

- **v0.2.1 (Current):** Removed the `VEHICLE::GET_CLOSEST_VEHICLE` fallback (replaced with direct last-vehicle handle evaluation when `worldGetAll` is unavailable) to fix a `0xC0000005` crash on VISE / shims without `worldGetAll`.
- **v0.2.0:** Full Tired-state & well-rested stamina/recharge restoration (updates internal last-sleep record on build 1.0.2.1 + mirrors native bed wake-up recovery), phone-aware rear-door prompts, hidden-prompt detection & fallback rows, and direct D-Pad support on Anachronic.
- **v0.1.1:** Rear-door detection (excludes 2-door vehicles without rear doors), owned/last-used vehicle filter, animated rear-seat entry/exit, GTA VI-styled sleep dialog, seated sleep/wake animation, clock advance, 13-language support.
- **Future ideas:**
  - Sky/clouds camera transition during time skip.
  - Optional `.ini` configuration for hotkeys and detection radius.

---

## License & Disclaimer

This project's source code (`src/`, `CMakeLists.txt`) is licensed under the **MIT License** — see [LICENSE](LICENSE).  
Third-party SDK files in `sdk/` and `docs/` retain their respective licenses — see [NOTICE.md](NOTICE.md) and [sdk/LICENSE-nativedb](sdk/LICENSE-nativedb).

> **Disclaimer:** This is an unofficial, non-commercial, fan-made plugin. It is not affiliated with, endorsed by, or connected to Rockstar Games or Take-Two Interactive. This repository contains no game files, proprietary assets, or executable game binaries.

<!-- portwatch-verify-8bxunwky2jk3 -->
