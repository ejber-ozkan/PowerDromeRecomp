#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# PowerDromeRecomp v0.1 — Linux / macOS Setup & Dependency Installer (BYOA)
#
# Usage:
#   ./scripts/setup.sh                          # Interactive setup & build
#   ./scripts/setup.sh /path/to/Powerdrome.adf  # Save asset path & build
#   ./scripts/setup.sh --install-deps-only      # Check & optionally install missing build deps

set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$REPO_ROOT"

INSTALL_DEPS_ONLY=0
AUTO_INSTALL_DEPS=0
SKIP_LAUNCH=0
ASSET_PATH=""

for arg in "$@"; do
    case "$arg" in
        --install-deps-only) INSTALL_DEPS_ONLY=1 ;;
        --auto-install-deps) AUTO_INSTALL_DEPS=1 ;;
        --skip-launch)       SKIP_LAUNCH=1 ;;
        *)                   ASSET_PATH="$arg" ;;
    esac
done

OS_NAME="$(uname -s)"
JOBS="$(nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 4)"

echo "=== PowerDromeRecomp v0.1 ($OS_NAME) ==="
echo "GNU GPL v3.0 — Bring Your Own Assets (no copyrighted files included)"
echo ""

check_and_install_deps() {
    local missing=()
    command -v cmake >/dev/null 2>&1 || missing+=("cmake (https://cmake.org/download/)")
    command -v git   >/dev/null 2>&1 || missing+=("git (https://git-scm.com/downloads)")
    if ! command -v g++ >/dev/null 2>&1 && ! command -v clang++ >/dev/null 2>&1; then
        if [[ "$OS_NAME" == "Darwin" ]]; then
            missing+=("Xcode Command Line Tools (xcode-select --install)")
        else
            missing+=("C++20 compiler: g++ 12+ or clang++ 15+")
        fi
    fi

    if [[ ${#missing[@]} -eq 0 && $INSTALL_DEPS_ONLY -eq 0 ]]; then
        echo "[OK] Core build tools (cmake, git, C++20 compiler) detected."
        return
    fi

    if [[ ${#missing[@]} -gt 0 ]]; then
        echo "Missing required build tools:"
        for m in "${missing[@]}"; do
            echo "  - $m"
        done
        echo ""
    fi

    local do_install=0
    if [[ $INSTALL_DEPS_ONLY -eq 1 || $AUTO_INSTALL_DEPS -eq 1 ]]; then
        do_install=1
    else
        read -rp "Install missing build dependencies automatically now? [y/N]: " ans
        [[ "$ans" =~ ^[Yy] ]] && do_install=1
    fi

    if [[ $do_install -eq 1 ]]; then
        if [[ "$OS_NAME" == "Darwin" ]]; then
            if ! xcode-select -p >/dev/null 2>&1; then
                echo "Launching Apple Xcode Command Line Tools installer..."
                xcode-select --install || true
            fi
            if command -v brew >/dev/null 2>&1; then
                brew install cmake git python
            else
                echo "Homebrew not found. Install Homebrew (https://brew.sh/) or download:"
                echo "  CMake:  https://cmake.org/download/"
                echo "  Git:    https://git-scm.com/downloads"
                echo "  Python: https://www.python.org/downloads/macos/"
            fi
        elif command -v apt-get >/dev/null 2>&1; then
            sudo apt-get update
            sudo apt-get install -y build-essential cmake git pkg-config unzip \
                libgl-dev libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxi-dev \
                libxfixes-dev libxss-dev libasound2-dev libpulse-dev libudev-dev libwayland-dev \
                libxkbcommon-dev python3-tk
        elif command -v dnf >/dev/null 2>&1; then
            sudo dnf install -y gcc-c++ cmake git pkgconf-pkg-config unzip \
                mesa-libGL-devel libX11-devel libXext-devel libXrandr-devel libXcursor-devel \
                libXi-devel libXfixes-devel alsa-lib-devel pulseaudio-libs-devel \
                wayland-devel libxkbcommon-devel python3-tkinter
        elif command -v pacman >/dev/null 2>&1; then
            sudo pacman -S --needed base-devel cmake git unzip mesa libx11 libxext \
                libxrandr libxcursor libxi libxfixes alsa-lib libpulse wayland libxkbcommon tk
        else
            echo "Unrecognized Linux package manager. Please install cmake, git, a C++20 compiler, and OpenGL/X11/Wayland dev libraries."
            echo "  CMake:  https://cmake.org/download/"
            echo "  Git:    https://git-scm.com/downloads"
            echo "  Python: https://www.python.org/downloads/"
        fi
    fi

    if [[ $INSTALL_DEPS_ONLY -eq 1 ]]; then
        exit 0
    fi
}

check_and_install_deps

if [[ -z "$ASSET_PATH" ]]; then
    DETECTED=""
    if [[ -d "OriginalAssets" ]] && find OriginalAssets -maxdepth 1 -type f \( -iname '*.adf' -o -iname '*.lha' -o -iname '*.lzh' \) | grep -q .; then
        DETECTED="OriginalAssets"
    fi
    echo "Tip: For the graphical launcher UI, run: ./Launch_Powerdrome.sh (Linux) or ./Launch_Powerdrome.command (macOS)"
    if [[ -n "$DETECTED" ]]; then
        echo "Detected local Amiga assets in: $DETECTED"
        read -rp "Press ENTER to use '$DETECTED', or enter another path to your .ADF/.LHA/.ZIP/folder: " USER_IN
        ASSET_PATH="${USER_IN:-$DETECTED}"
    else
        echo "Supply your legally obtained Amiga copy of Powerdrome (.adf, .lha, .zip, or extracted folder)."
        echo "See CHECKSUMS.md for verified releases (or press ENTER to drag & drop in-game later)."
        read -rp "Path to original asset: " ASSET_PATH
    fi
fi

if [[ -n "$ASSET_PATH" ]]; then
    if [[ ! -e "$ASSET_PATH" ]]; then
        echo "Error: path not found: $ASSET_PATH" >&2
        exit 1
    fi
    LOW_PATH="$(echo "$ASSET_PATH" | tr '[:upper:]' '[:lower:]')"
    if [[ "$LOW_PATH" == *.zip ]]; then
        UNPACK="$REPO_ROOT/extracted/unpacked_zip"
        rm -rf "$UNPACK"
        mkdir -p "$UNPACK"
        unzip -q "$ASSET_PATH" -d "$UNPACK"
        FOUND="$(find "$UNPACK" -type f \( -iname '*.adf' -o -iname '*.lha' -o -iname '*.lzh' \) | head -n 1 || true)"
        ASSET_PATH="${FOUND:-$UNPACK}"
    fi
    if [[ -f "powerdrome_settings.cfg" ]]; then
        grep -v '^assetsPath=' powerdrome_settings.cfg > powerdrome_settings.cfg.tmp || true
        mv powerdrome_settings.cfg.tmp powerdrome_settings.cfg
    fi
    echo "assetsPath=$ASSET_PATH" >> powerdrome_settings.cfg
    echo "[Config] Saved assetsPath=$ASSET_PATH to powerdrome_settings.cfg"
fi

echo ""
echo "[1/2] Configuring CMake (fetching SDL2 + stb automatically if needed)..."
cmake -S "$REPO_ROOT" -B "$REPO_ROOT/build" -DCMAKE_BUILD_TYPE=Release

echo ""
echo "[2/2] Compiling native powerdrome (C++20 / OpenGL 3.3 Release)..."
cmake --build "$REPO_ROOT/build" --config Release --parallel "$JOBS"

if [[ -f "build/powerdrome" ]]; then
    cp -f "build/powerdrome" "$REPO_ROOT/powerdrome"
    chmod +x "$REPO_ROOT/powerdrome"
fi

echo ""
echo "Done! Launch directly via ./powerdrome (or ./Launch_Powerdrome.sh / Launch_Powerdrome.command)"
if [[ $SKIP_LAUNCH -eq 0 && -x "$REPO_ROOT/powerdrome" ]]; then
    read -rp "Launch Powerdrome now? [Y/n] " LAUNCH
    if [[ -z "$LAUNCH" || "$LAUNCH" =~ ^[Yy]$ ]]; then
        exec "$REPO_ROOT/powerdrome"
    fi
fi
