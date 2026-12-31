# PowerDromeRecomp — v0.1

A cross-platform (**Windows, macOS, Linux**) clean-room **C++20 / OpenGL 3.3 static recompilation** of the Commodore Amiga 3D hover-racer **Powerdrome (1989, Electronic Arts / Michael Powell)**, licensed under **GNU GPL v3.0**.

> ### Important Copyright & Bring Your Own Assets (BYOA) Notice
> This repository contains **zero copyrighted game data, disk images, artwork, tracks, sound effects, music, or lifted binaries**. We do **not** distribute pre-built game executables.
>
> To play, supply your own legally obtained Amiga copy of *Powerdrome* (`.adf`, WHDLoad `.lha`, `.zip`, or extracted folder — see [CHECKSUMS.md](CHECKSUMS.md)) and use the included cross-platform GUI Launcher or setup scripts to verify and compile locally on your own machine.

---

## Features in v0.1

### Clean-Room C++20 / OpenGL 3.3 Engine & Asset Decoders
- **Built-In Amiga Readers (Zero External Extractors):** Natively reads AmigaDOS OFS `.adf` floppy images, `-lh0-`/`-lh5-` `.lha` archives (including nested WHDLoad `Disk.1`), and loose extracted folders directly at runtime.
- **Authentic Asset Decoding:** Full IFF ILBM / ByteRun1 artwork loader, `PanelComp` RLE cockpit gauge decoder, `boblib` / `BobLib2` sprite libraries (remapped through `COCKPIT`'s authentic 16-color palette for `JOY0..4` animated joystick, `STARTLT0..7` starting lights, `DAMG0..56`, `FLAG1..3`, and lightning bolts), `.Trk` 3D trough track loader (all 7 championship planets + `Pits.Trk`), `.Msh` animated moving track gates (`Champ2`/`3`/`4`), and `Demo.Lap` flythrough playback.
- **High-Refresh Interpolated 3D Rendering:** Fixed 50 Hz Amiga physics simulation decoupled from silky **60 / 120 / 144+ FPS** interpolated 3D rendering, grounded rival drop-shadows, working rear-view mirror (top mirror & large MFD mirror toggle), and dynamic weather lightning storms (`F9`).

### Cross-Platform Native C++20 GUI Builder & Launcher (`PowerDromeRecomp_Launcher`)
- **Zero-Python, Zero-PyInstaller Native Launcher (`tools/pd_launcher/`):** Compiled directly as a clean native C++20 binary (**SDL2 + OpenGL 3.3 + Dear ImGui**) with proper Windows `VERSIONINFO` metadata and `asInvoker` UAC manifest (`launcher.rc` / `launcher.manifest`) — fast startup, tiny footprint, native OS drag-and-drop and file/folder pickers, and zero PyInstaller self-extracting bootloader AV false positives.
- **Source-Checkout Fallback (`powerdrome_launcher.py`):** The click-to-launch wrappers (**Windows** `Launch_Powerdrome.bat`, **macOS** `Launch_Powerdrome.command`, **Linux** `Launch_Powerdrome.sh`) automatically run `./PowerDromeRecomp_Launcher(.exe)` when built, and fall back to `powerdrome_launcher.py` (Python 3 + Tkinter) on a fresh source checkout:
  - Drop or select your `.adf`, `.lha`, `.zip`, or extracted folder with SHA-256 verification against [CHECKSUMS.md](CHECKSUMS.md).
  - Live **Build Dependencies** checker with official **Download Links...** dialog and one-click **Install Missing Dependencies** (`winget` / Homebrew + Xcode CLT / `apt` / `dnf` / `pacman`).
  - Stages both `powerdrome(.exe)` and `PowerDromeRecomp_Launcher(.exe)` directly into the **main root folder** so you can double-click either anytime.
  - One-click **Export Editable PNGs & WAVs** button, progress bar, collapsible build log, and quick links to `overrides/` and `shaders/`.
- **Native In-App Drag & Drop Onboarding:** Launching `powerdrome` before selecting assets opens a built-in SDL2 drag-and-drop screen to mount your `.adf` / `.lha` / folder immediately.

### Authentic 1989 Gameplay, Menus & Track Mechanics
- **Dual Menu Systems (`F5`):** Switch live anytime between the **Original Amiga Console Menus** (`PDArtwork/Options` with live 2D track mini-map, red-LED hardware buttons, and right-window hover labels + `PDArtwork/TuneUp` with ship monitor tooltips) and heavily-dimmed **Modern Recomp Overlay Menus** (full scrollable Settings with visual scrollbar, High Scores, Championship, Datalink).
- **Authentic Race → Qualifying → RoboPit → Grid Lifecycle:** Races and Championships open in the animated **RoboPit** bay (`PitBack` + `TopRacer0` + `Inset`) for qualifying & ship tune-up (`O`), launch through the 3D `Pits.Trk` exit tunnel onto the circuit, and line you up in your earned staggered starting grid slot (1st–5th) with the 5-light `STAND BY FOR START` sequence.
- **Exact Flashing Pit-Entry Portals & Blackout Tunnels:** Every track's exact `PD` pit-entry flashing Red/Black Left-Wall portal (`Champ0..6` & `Pits.Trk`) and pit-exit merge segment, plus `Champ3` (Otyaka)'s darkened blackout tunnel (`segs 75–89`) and underground tunnel resonance.
- **Full Original Amiga Shortcuts:** Conflict-free separation (`F1`–`F10` for Recomp toggles; authentic Amiga keys `E` Engine On/Off, `L-Shift` Afterburners + twin engine temp/overheat blowout, `R-Shift` Align Down Track, `Z/X/C` Centering Field `0..9`, `T/P/L` Lap Times / Positions / Lead Time, `V` Cockpit, `N` Large Mirror, `Y` Pitch Lock, `U` Wall Proximity Sonar, `B` Rescue/RoboPit, `H`/`Backspace` Relocation Shuttle, `Shift+Q` Quit/End Qualifying, and RoboPit repair keys `1/3/4/6/8`, `O`, `*/K`, `Space`).

### Visual Enhancements, Shaders & Controls
- **Display Modes (`F1`):** Toggle live between **Modern HD 16:9** and **Original Amiga 4:3** (`320×200` pillarboxed/letterboxed).
- **Procedural GLSL HD Materials (`F7`):** Zero-asset procedural bump-mapped metallic wall armor, rivets, ribs, glowing safety rails, anti-grav floor chevrons, ship hull plating, and planetary FBM sky clouds.
- **5 Free Open-Source GLSL Shaders (`F2`, hot-reload with `R`):**
  1. `Bloom + ACES + FXAA`
  2. `CRT-Lottes (Scanlines + Shadow Mask)`
  3. `Amiga 12-Bit Bayer Dither (HD-2D)`
  4. `Sci-Fi Overdrive (HD CAS + Dual Bloom)`
  5. `Raw Sharp Passthrough`
- **Unified Controls:** Full **Keyboard**, **Mouse + Keyboard** (`Tab`), and **Xbox / PlayStation / Switch Gamepad** support with live sensitivity and deadzone tuning.
- **UDP Datalink Multiplayer:** Host or join 2-player LAN/Internet races over UDP replacing the 1989 Amiga serial null-modem link.

### Authentic 4-Channel Paula Audio, Title Music & Custom Overrides
- **100% Exact `PD` Sound Banks & Triggers:** All 32 original Amiga samples from `PDData/Sounds`, `Sounds2`, `Sounds3`, `PDSounds/Cheer`, and `PDSounds/Thunder` wired to their exact 68000 triggers: phase-offset stereo twin engines (`40/64` cruise → `60/64` afterburner, 50 Hz VBL turbine wind-down on `E` off or single-engine blowout), nearest-rival 3D Doppler flybys, starter whine, wall/ship impacts, 3-way random blowout explosions, distance-scaled wall proximity sonar (`U`), overheat alarm, RoboPit servo pitch-ramps + hydraulic clamp/release/refuel, per-button pitched menu clicks, anti-grav pad hum, thunderclaps, and stereo victory crowd cheer.
- **Original Procedural Title Screen Music:** Dynamically reads the original note/pattern/period tables from your own `PD` executable at runtime and runs the 4-channel `Sounds3` generative synth sequencer on the Title screen (zero copyrighted music data in repo).
- **Bring Your Own Images & Audio (`overrides/`):** Click **Export Editable PNGs & WAVs** (or run `--export-assets exported_assets`) to export all 113 PNGs and 19 original SFX WAVs. Drop custom PNG/TGA/JPG textures into `overrides/` or HD `.wav` SFX into `overrides/PDSounds/` and toggle **`SOUND FX PACK`** (`ORIGINAL AMIGA` ↔ `NEW HD`) live in Settings (`F10`)!

---

## Dependencies & Download Links

> **Open-source C++ libraries fetched automatically by CMake during build:** [SDL2 (`release-2.30.10`)](https://github.com/libsdl-org/SDL), [Dear ImGui (`v1.91.8`)](https://github.com/ocornut/imgui), and [stb](https://github.com/nothings/stb). You do not need to download them manually.

| Dependency | Required? | Download Link | Notes |
| :--- | :--- | :--- | :--- |
| **CMake 3.20+** | Required | https://cmake.org/download/ | Cross-platform C++ build generator |
| **Git** | Required | https://git-scm.com/downloads | Used by CMake FetchContent for SDL2 & stb |
| **C++20 Compiler** | Required | **Windows:** [Visual Studio 2022 Build Tools](https://visualstudio.microsoft.com/visual-cpp-build-tools/) *(Desktop C++ workload)*<br>**macOS:** [Xcode Command Line Tools](https://developer.apple.com/xcode/resources/) (`xcode-select --install`)<br>**Linux:** GCC 12+ or Clang 15+ | Compiles your local `powerdrome` binary |
| **Python 3 (with Tkinter)** | Optional *(for GUI Launcher)* | https://www.python.org/downloads/ | Powers `powerdrome_launcher.py` (pre-installed on most macOS/Linux systems) |

### Optional One-Command Dependency Installers

Both the **GUI Launcher** (**Install Missing Dependencies** button) and the **CLI setup scripts** (`-InstallDepsOnly` / `--install-deps-only`) can install missing tools automatically:

- **Windows (PowerShell + `winget`):**
  ```powershell
  pwsh -File scripts\setup.ps1 -InstallDepsOnly
  ```
- **macOS (Xcode CLT + [Homebrew](https://brew.sh/)):**
  ```bash
  ./scripts/setup.sh --install-deps-only
  ```
- **Linux (`apt`, `dnf`, or `pacman` — installs compiler, CMake, Git, OpenGL/X11/Wayland/ALSA/PulseAudio dev libs, and `python3-tk`):**
  ```bash
  ./scripts/setup.sh --install-deps-only
  ```

---

## Quick Start

### Option 1 — Cross-Platform GUI Launcher (Recommended)
- **Windows:** Double-click `Launch_Powerdrome.bat` (or drag your `.adf` / `.lha` / `.zip` onto `Launch_Powerdrome.bat`)
- **macOS:** Double-click `Launch_Powerdrome.command` (or run `python3 powerdrome_launcher.py`)
- **Linux:** Run `./Launch_Powerdrome.sh` (or `python3 powerdrome_launcher.py`)

Select your legally obtained Powerdrome `.adf`, `.lha`, `.zip`, or folder (or confirm your local `OriginalAssets/`), then click **Build & Play Powerdrome**.

Once built, **`powerdrome.exe`** (Windows) or **`./powerdrome`** (macOS/Linux) is placed right in the **main root folder** so you can double-click or launch it directly anytime, and the GUI launcher automatically opens in **Ready to Play** mode on future runs.

### Option 2 — CLI Setup Scripts
- **Windows (PowerShell):**
  ```powershell
  pwsh -File scripts\setup.ps1 "C:\path\to\Powerdrome.adf"
  ```
- **macOS / Linux:**
  ```bash
  ./scripts/setup.sh /path/to/Powerdrome.adf
  ```

### Option 3 — Manual CMake Build
```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel

# Run directly from the main folder (or pass --assets /path/to/Powerdrome.adf)
./powerdrome
```

---

## Controls Quick Reference

### Recomp Enhancement Hotkeys (`F1`–`F10`)

| Key | Action |
| :--- | :--- |
| `F1` | Toggle Modern HD 16:9 ↔ Original Amiga 4:3 |
| `F2` | Cycle 5 OpenGL GLSL Post-Processing Shaders |
| `F3` / `V` | Toggle 3D Cockpit + Mirror Overlay |
| `F4` | Cycle Decoded Amiga Artwork Gallery |
| `F5` | Toggle Original Amiga Console Menus ↔ Modern Recomp Menus |
| `F6` / `Y` | Toggle Pitch Lock (Y-Lock) |
| `F7` | Toggle Procedural GLSL HD Textures |
| `F8` | Toggle Amiga 4.4 kHz Paula Low-Pass Filter |
| `F9` | Toggle Dynamic Lightning Storm Weather |
| `F10` | Open / Close Settings Menu |
| `M` | Mute / Unmute Audio |
| `R` | Hot-Reload GLSL Shaders |
| `Tab` | Switch Keyboard+Gamepad ↔ Mouse+Keyboard Control |

### Flight & Authentic Amiga In-Race Shortcuts

| Action | Keyboard | Gamepad (Xbox / PS4 / PS5) |
| :--- | :--- | :--- |
| Steer Left / Right | `A` / `D` or `Left` / `Right` | Left Stick or D-Pad |
| Throttle / Brake | `W` / `S` or `Up` / `Down` | Right Trigger / Left Trigger |
| Afterburners (Boost) | `Left Shift` | `A` / `Cross` |
| Align Down Track | `Right Shift` | Centering Field |
| Engine On / Off | `E` | — |
| Centering Field (`0..9`) | `Z` (Off), `X` (`-`), `C` (`+`) | Settings |
| Lap Times / Positions / Lead | `T` / `P` / `L` | — |
| Large MFD Mirror / Wall Beep | `N` / `U` | Settings |
| Rescue to RoboPit / Relocate | `B` / `H` or `Backspace` | Pause Menu |
| Quit Session / End Qualifying | `Shift+Q` | Pause Menu |
| RoboPit Repairs & Launch | `1/3` Eng, `4/6` Wings, `8` Nose, `O` Tune-Up, `*/K` Inset, `Space` Exit | — |

---

## Supported Original Releases & Third-Party Licenses

- Verified Amiga release hashes: [CHECKSUMS.md](CHECKSUMS.md)
- Open-source dependencies & attributions: [THIRD_PARTY_LICENSES.md](THIRD_PARTY_LICENSES.md)
- Project License: **GNU General Public License v3.0 (GPL-3.0-or-later)** — see [LICENSE](LICENSE).
