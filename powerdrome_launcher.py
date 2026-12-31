#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""
Powerdrome — Static Recompilation v0.1
Cross-Platform BYOA Builder & Launcher UI (Windows, macOS, Linux)

No copyrighted game data or pre-built game executables are bundled with this
repository. Supply your own legally obtained Amiga copy of Powerdrome (.adf,
WHDLoad .lha, .zip, or extracted folder) to verify, build locally, and launch
directly from the main folder.
"""

from __future__ import annotations

import hashlib
import os
import platform
import shutil
import subprocess
import sys
import tempfile
import threading
import webbrowser
import zipfile
from pathlib import Path

try:
    import tkinter as tk
    from tkinter import filedialog, messagebox, ttk
except ImportError:
    print("Error: Python Tkinter is not installed.", file=sys.stderr)
    print("  Ubuntu/Debian: sudo apt install python3-tk", file=sys.stderr)
    print("  Fedora:        sudo dnf install python3-tkinter", file=sys.stderr)
    print("  Arch Linux:    sudo pacman -S tk", file=sys.stderr)
    print("  Or use the CLI script: ./scripts/setup.sh", file=sys.stderr)
    sys.exit(1)

# Optional native drag-and-drop support if tkinterdnd2 is installed
try:
    from tkinterdnd2 import DND_FILES, TkinterDnD  # type: ignore
    HAS_DND = True
except Exception:
    HAS_DND = False
    DND_FILES = None
    TkinterDnD = None

VERSION = "0.1"
REPO_ROOT = Path(__file__).resolve().parent
SETTINGS_FILE = REPO_ROOT / "powerdrome_settings.cfg"

# Verified SHA-256 checksums matching CHECKSUMS.md (hashes only — zero copyrighted data)
KNOWN_SHA256: dict[str, str] = {
    "38415dad4241385836529534a10d2c6bee006d7a7e8bafecfcd5acc882fd7c74": "Amiga Floppy Disk (Powerdrome.adf)",
    "acd1df8a23e273ae51626b02812e4a37944dfdb5e552a0d395cea3b4797b1e49": "WHDLoad v1.0 Archive (Powerdrome_v1.0_0140.lha)",
    "e7e4570b3e6288d9abd282b76d2d0a12848bf98576f1d064feee33b357ec3f62": "WHDLoad v2.0b Archive (Powerdrome_v2.0b_0140.lha)",
    "c3ba58fc8f4ed410b0483e8d2ea4a7ffc1a4770b1cbcd5dafec6a618b23c7ab7": "HD-Install Archive (Powerdrome_v1.0_HD_JOTD_0140.lha)",
}

DEPENDENCY_LINKS = [
    ("CMake 3.20+", "https://cmake.org/download/", "Cross-platform C++ build generator"),
    ("Git", "https://git-scm.com/downloads", "Fetches open-source SDL2 and stb automatically"),
    ("Visual Studio Build Tools (Windows)", "https://visualstudio.microsoft.com/visual-cpp-build-tools/", "Free MSVC C++20 compiler (Desktop C++ workload)"),
    ("Xcode Command Line Tools (macOS)", "https://developer.apple.com/xcode/resources/", "Run: xcode-select --install"),
    ("Python 3 (with Tkinter)", "https://www.python.org/downloads/", "Powers this cross-platform graphical launcher"),
    ("Homebrew (macOS package manager)", "https://brew.sh/", "Optional one-click installer for CMake & Git"),
]

# Dark Navy / Mint-Teal Palette (matching Wings of Fury Static Recomp v0.1)
BG_ROOT     = "#0b1120"
BG_CARD     = "#111c33"
BG_CARD_HI  = "#162440"
BORDER_SUB  = "#243452"
ACCENT_MINT = "#7cf3d4"
ACCENT_HOV  = "#9bf9e0"
ACCENT_TEXT = "#072026"
TEXT_MAIN   = "#f1f5f9"
TEXT_MUTED  = "#94a3b8"
TEXT_DIM    = "#64748b"
STATUS_OK   = "#34d399"
STATUS_WARN = "#fbbf24"
STATUS_ERR  = "#f87171"

ARCHIVE_EXTS = {".adf", ".lha", ".lzh", ".zip"}


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(65536), b""):
            h.update(chunk)
    return h.hexdigest().lower()


def find_vs_cl() -> str | None:
    if shutil.which("cl"):
        return shutil.which("cl")
    vswhere = (
        Path(os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)"))
        / "Microsoft Visual Studio"
        / "Installer"
        / "vswhere.exe"
    )
    if vswhere.exists():
        try:
            out = subprocess.check_output(
                [
                    str(vswhere),
                    "-latest",
                    "-products",
                    "*",
                    "-requires",
                    "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
                    "-property",
                    "installationPath",
                ],
                text=True,
                stderr=subprocess.DEVNULL,
            ).strip()
            if out:
                return out
        except Exception:
            pass
    return None


def check_dependencies() -> list[tuple[str, bool, bool, str]]:
    """Returns list of (name, ok, required, detail)."""
    sysname = platform.system()
    results: list[tuple[str, bool, bool, str]] = []

    cmake_path = shutil.which("cmake")
    results.append(("CMake 3.20+", cmake_path is not None, True, cmake_path or "Not found"))

    git_path = shutil.which("git")
    results.append(("Git", git_path is not None, True, git_path or "Not found"))

    if sysname == "Windows":
        msvc = find_vs_cl()
        results.append(
            ("MSVC C++20", msvc is not None, True, "Visual Studio C++ Tools found" if msvc else "Install VS Build Tools")
        )
    elif sysname == "Darwin":
        clang = shutil.which("clang++")
        results.append(("Xcode Clang++", clang is not None, True, clang or "Run: xcode-select --install"))
    else:
        cxx = shutil.which("g++") or shutil.which("clang++")
        results.append(("GCC / Clang C++20", cxx is not None, True, cxx or "Install g++ or clang"))

    results.append(("Built-in ADF/LHA", True, False, "Native C++ readers (no external 7z needed)"))
    return results


def read_saved_assets_path() -> Path | None:
    if not SETTINGS_FILE.is_file():
        return None
    try:
        for line in SETTINGS_FILE.read_text(encoding="utf-8", errors="replace").splitlines():
            if line.startswith("assetsPath="):
                val = line.split("=", 1)[1].strip()
                if not val:
                    continue
                p = Path(val)
                if not p.is_absolute():
                    p = (REPO_ROOT / p).resolve()
                if p.exists():
                    return p
    except OSError:
        pass
    return None


def save_assets_path(asset_path: Path) -> None:
    """Persist assetsPath cleanly in powerdrome_settings.cfg without overwriting other settings."""
    entries: dict[str, str] = {}
    order: list[str] = []
    if SETTINGS_FILE.is_file():
        for line in SETTINGS_FILE.read_text(encoding="utf-8", errors="replace").splitlines():
            if "=" in line:
                k, v = line.split("=", 1)
                k = k.strip()
                if k not in entries:
                    order.append(k)
                entries[k] = v.strip()

    try:
        rel = asset_path.resolve().relative_to(REPO_ROOT.resolve())
        stored = str(rel)
    except ValueError:
        stored = str(asset_path.resolve())

    if "assetsPath" not in entries:
        order.append("assetsPath")
    entries["assetsPath"] = stored
    SETTINGS_FILE.write_text("\n".join(f"{k}={entries[k]}" for k in order) + "\n", encoding="utf-8")


def is_valid_asset_source(path: Path) -> tuple[bool, str]:
    if not path.exists():
        return False, "Path does not exist."
    if path.is_dir():
        archives = [p for p in path.iterdir() if p.is_file() and p.suffix.lower() in {".adf", ".lha", ".lzh"}]
        if archives:
            return True, f"{path.name}/ ({len(archives)} Amiga archive{'s' if len(archives) != 1 else ''})"
        for p in path.rglob("*"):
            if p.is_file() and p.name.lower() == "champ0.trk":
                return True, f"{path.name}/ (extracted HD files)"
        return False, "Folder contains no .ADF, .LHA, or extracted PDData/Champ0.Trk."
    ext = path.suffix.lower()
    if ext in ARCHIVE_EXTS:
        return True, path.name
    return False, f"Unsupported file '{path.suffix}'. Choose a .ADF, .LHA, .ZIP, or folder."


def detect_local_assets() -> Path | None:
    saved = read_saved_assets_path()
    if saved and is_valid_asset_source(saved)[0]:
        return saved
    orig = REPO_ROOT / "OriginalAssets"
    if orig.is_dir() and is_valid_asset_source(orig)[0]:
        return orig
    for p in sorted(REPO_ROOT.iterdir()):
        if p.is_file() and p.suffix.lower() in {".adf", ".lha", ".lzh"}:
            return p
    return None


def find_built_exe() -> Path | None:
    ext = ".exe" if platform.system() == "Windows" else ""
    candidates = [
        REPO_ROOT / f"powerdrome{ext}",
        REPO_ROOT / "build" / "Release" / f"powerdrome{ext}",
        REPO_ROOT / "build" / f"powerdrome{ext}",
    ]
    for c in candidates:
        if c.is_file():
            return c
    return None


def stage_root_executable() -> Path | None:
    """Ensure the locally built powerdrome executable is copied into the main repo root folder."""
    ext = ".exe" if platform.system() == "Windows" else ""
    root_exe = REPO_ROOT / f"powerdrome{ext}"
    build_candidates = [
        REPO_ROOT / "build" / "Release" / f"powerdrome{ext}",
        REPO_ROOT / "build" / f"powerdrome{ext}",
    ]
    newest_build: Path | None = None
    for c in build_candidates:
        if c.is_file():
            if newest_build is None or c.stat().st_mtime > newest_build.stat().st_mtime:
                newest_build = c

    if newest_build is not None:
        try:
            need_copy = (
                not root_exe.is_file()
                or newest_build.stat().st_mtime > root_exe.stat().st_mtime
                or newest_build.stat().st_size != root_exe.stat().st_size
            )
            if need_copy:
                shutil.copy2(newest_build, root_exe)
                if platform.system() != "Windows":
                    root_exe.chmod(root_exe.stat().st_mode | 0o755)
        except OSError:
            return root_exe if root_exe.is_file() else newest_build
        return root_exe

    return root_exe if root_exe.is_file() else None


def open_folder_in_os(path: Path) -> None:
    path.mkdir(parents=True, exist_ok=True)
    sysname = platform.system()
    if sysname == "Windows":
        os.startfile(str(path))  # type: ignore[attr-defined]
    elif sysname == "Darwin":
        subprocess.Popen(["open", str(path)])
    else:
        subprocess.Popen(["xdg-open", str(path)])


class PowerdromeLauncherApp:
    def __init__(self, root: tk.Tk, initial_asset: str | None = None) -> None:
        self.root = root
        self.root.title(f"Powerdrome: Static Recomp v{VERSION}")
        self.root.geometry("880x620")
        self.root.minsize(780, 560)
        self.root.configure(bg=BG_ROOT)

        self.selected_asset: Path | None = None
        self.active_proc: subprocess.Popen[str] | None = None
        self.cancel_flag = False
        self.busy = False
        self.log_visible = False

        self._configure_styles()
        self._build_ui()
        stage_root_executable()
        self._refresh_deps()
        self._refresh_ready_state()

        self.root.bind("<Return>", lambda _e: self._on_enter_key() if not self.busy else None)
        self.root.bind("<F5>", lambda _e: self._on_build_or_play() if not self.busy else None)
        self.root.bind("<Escape>", lambda _e: self._on_exit())

        if initial_asset and Path(initial_asset).exists():
            self._set_selected_asset(Path(initial_asset))

    def _configure_styles(self) -> None:
        style = ttk.Style()
        try:
            style.theme_use("clam")
        except Exception:
            pass
        style.configure(
            "Mint.Horizontal.TProgressbar",
            troughcolor=BG_CARD,
            bordercolor=BORDER_SUB,
            background=ACCENT_MINT,
            lightcolor=ACCENT_MINT,
            darkcolor=ACCENT_MINT,
            thickness=10,
        )

    def _build_ui(self) -> None:
        # Header Bar
        hdr = tk.Frame(self.root, bg=BG_ROOT, padx=32, pady=22)
        hdr.pack(fill="x")

        bar = tk.Frame(hdr, bg=ACCENT_MINT, width=5, height=30)
        bar.pack(side="left", padx=(0, 14))
        bar.pack_propagate(False)

        tk.Label(
            hdr,
            text="POWERDROME  /  AMIGA 1989",
            bg=BG_ROOT,
            fg=TEXT_MAIN,
            font=("Segoe UI", 16, "bold"),
        ).pack(side="left")

        tk.Label(
            hdr,
            text=f"STATIC RECOMP  v{VERSION}",
            bg=BG_ROOT,
            fg=ACCENT_MINT,
            font=("Segoe UI", 11, "bold"),
        ).pack(side="right")

        # Main Card
        card_outer = tk.Frame(self.root, bg=BORDER_SUB, padx=1, pady=1)
        card_outer.pack(fill="both", expand=True, padx=32, pady=(4, 14))

        self.card = tk.Frame(card_outer, bg=BG_CARD, padx=28, pady=28)
        self.card.pack(fill="both", expand=True)

        if HAS_DND and hasattr(self.card, "drop_target_register"):
            self.card.drop_target_register(DND_FILES)  # type: ignore[attr-defined]
            self.card.dnd_bind("<<Drop>>", self._on_dnd_drop)  # type: ignore[attr-defined]

        self.drop_title = tk.Label(
            self.card,
            text="Drop or choose your Amiga disk here",
            bg=BG_CARD,
            fg=TEXT_MAIN,
            font=("Segoe UI", 19, "bold"),
        )
        self.drop_title.pack(pady=(12, 6))

        self.drop_sub = tk.Label(
            self.card,
            text="Select your legally obtained Powerdrome .ADF, WHDLoad .LHA, .ZIP, or extracted folder.\n"
                 "Nothing copyrighted is included in this repository — everything builds locally on your machine.",
            bg=BG_CARD,
            fg=TEXT_MUTED,
            font=("Segoe UI", 10),
            justify="center",
        )
        self.drop_sub.pack(pady=(0, 18))

        btn_row = tk.Frame(self.card, bg=BG_CARD)
        btn_row.pack(pady=(0, 12))

        self.choose_btn = tk.Button(
            btn_row,
            text="Choose Amiga Disk / Archive",
            command=self._on_primary_btn,
            bg=ACCENT_MINT,
            fg=ACCENT_TEXT,
            activebackground=ACCENT_HOV,
            activeforeground=ACCENT_TEXT,
            relief="flat",
            bd=0,
            padx=26,
            pady=12,
            font=("Segoe UI", 11, "bold"),
            cursor="hand2",
        )
        self.choose_btn.pack(side="left", padx=6)

        self.folder_btn = tk.Button(
            btn_row,
            text="Choose Folder...",
            command=self._on_choose_folder,
            bg=BG_CARD_HI,
            fg=TEXT_MAIN,
            activebackground=BORDER_SUB,
            activeforeground=TEXT_MAIN,
            relief="flat",
            bd=0,
            padx=16,
            pady=12,
            font=("Segoe UI", 10),
            cursor="hand2",
        )
        self.folder_btn.pack(side="left", padx=6)

        self.asset_status_lbl = tk.Label(
            self.card,
            text="No disk selected yet. See CHECKSUMS.md for verified releases.",
            bg=BG_CARD,
            fg=TEXT_DIM,
            font=("Segoe UI", 10),
        )
        self.asset_status_lbl.pack(pady=(4, 14))

        # Action Row
        act_row = tk.Frame(self.card, bg=BG_CARD)
        act_row.pack(pady=(0, 12))

        self.build_play_btn = tk.Button(
            act_row,
            text="Build & Play Powerdrome",
            command=self._on_secondary_action,
            bg="#1d4ed8",
            fg="#ffffff",
            activebackground="#2563eb",
            activeforeground="#ffffff",
            relief="flat",
            bd=0,
            padx=22,
            pady=10,
            font=("Segoe UI", 10, "bold"),
            cursor="hand2",
            state="disabled",
        )
        self.build_play_btn.pack(side="left", padx=5)

        self.export_btn = tk.Button(
            act_row,
            text="Export Editable PNGs & WAVs",
            command=self._on_export_assets,
            bg=BG_CARD_HI,
            fg=TEXT_MAIN,
            activebackground=BORDER_SUB,
            activeforeground=TEXT_MAIN,
            relief="flat",
            bd=0,
            padx=14,
            pady=10,
            font=("Segoe UI", 9),
            cursor="hand2",
        )
        self.export_btn.pack(side="left", padx=5)

        self.cancel_btn = tk.Button(
            act_row,
            text="Cancel",
            command=self._on_cancel,
            bg="#7f1d1d",
            fg="#ffffff",
            activebackground="#991b1b",
            activeforeground="#ffffff",
            relief="flat",
            bd=0,
            padx=14,
            pady=10,
            font=("Segoe UI", 9, "bold"),
            cursor="hand2",
        )

        # Progress bar & step label
        self.progress = ttk.Progressbar(
            self.card,
            style="Mint.Horizontal.TProgressbar",
            orient="horizontal",
            mode="determinate",
            maximum=100,
            value=0,
        )
        self.progress.pack(fill="x", padx=24, pady=(2, 4))

        self.step_lbl = tk.Label(
            self.card,
            text="Ready.",
            bg=BG_CARD,
            fg=TEXT_MUTED,
            font=("Segoe UI", 9),
        )
        self.step_lbl.pack()

        # Dependency Bar
        dep_frame = tk.Frame(
            self.root, bg=BG_CARD, padx=16, pady=10, highlightbackground=BORDER_SUB, highlightthickness=1
        )
        dep_frame.pack(fill="x", padx=32, pady=(0, 10))

        dep_top = tk.Frame(dep_frame, bg=BG_CARD)
        dep_top.pack(fill="x")

        tk.Label(
            dep_top, text="BUILD DEPENDENCIES", bg=BG_CARD, fg=TEXT_DIM, font=("Segoe UI", 8, "bold")
        ).pack(side="left")

        tk.Button(
            dep_top,
            text="Download Links...",
            command=self._show_dep_links,
            bg=BG_CARD,
            fg=ACCENT_MINT,
            activebackground=BG_CARD_HI,
            activeforeground=ACCENT_HOV,
            relief="flat",
            bd=0,
            font=("Segoe UI", 9, "underline"),
            cursor="hand2",
        ).pack(side="right", padx=(8, 0))

        self.install_deps_btn = tk.Button(
            dep_top,
            text="Install Missing Dependencies",
            command=self._on_install_deps,
            bg=BG_CARD_HI,
            fg=STATUS_WARN,
            activebackground=BORDER_SUB,
            activeforeground=STATUS_WARN,
            relief="flat",
            bd=0,
            padx=10,
            pady=3,
            font=("Segoe UI", 9, "bold"),
            cursor="hand2",
        )
        self.install_deps_btn.pack(side="right", padx=6)

        tk.Button(
            dep_top,
            text="Recheck",
            command=self._refresh_deps,
            bg=BG_CARD_HI,
            fg=TEXT_MUTED,
            activebackground=BORDER_SUB,
            activeforeground=TEXT_MAIN,
            relief="flat",
            bd=0,
            padx=8,
            pady=3,
            font=("Segoe UI", 8),
            cursor="hand2",
        ).pack(side="right", padx=4)

        self.dep_badges_row = tk.Frame(dep_frame, bg=BG_CARD)
        self.dep_badges_row.pack(fill="x", pady=(6, 0))

        # Collapsible Log Output
        self.log_frame = tk.Frame(self.root, bg=BG_ROOT, padx=32)
        self.log_text = tk.Text(
            self.log_frame,
            height=8,
            bg="#060a14",
            fg="#cbd5e1",
            insertbackground=ACCENT_MINT,
            relief="flat",
            font=("Consolas", 9),
            state="disabled",
        )
        self.log_text.pack(fill="both", expand=True)

        # Footer Bar
        ftr = tk.Frame(self.root, bg=BG_ROOT, padx=32, pady=12)
        ftr.pack(fill="x", side="bottom")

        self.footer_hint_lbl = tk.Label(
            ftr,
            text="Enter  Choose file   •   F5  Build & Play   •   Esc  Exit   •   GNU GPL v3.0",
            bg=BG_ROOT,
            fg=TEXT_DIM,
            font=("Segoe UI", 9),
        )
        self.footer_hint_lbl.pack(side="left")

        for label, cb in (
            ("Log", self._toggle_log),
            ("shaders/", lambda: open_folder_in_os(REPO_ROOT / "shaders")),
            ("overrides/", lambda: open_folder_in_os(REPO_ROOT / "overrides")),
        ):
            tk.Button(
                ftr,
                text=label,
                command=cb,
                bg=BG_ROOT,
                fg=TEXT_MUTED,
                activebackground=BG_CARD,
                activeforeground=TEXT_MAIN,
                relief="flat",
                bd=0,
                padx=8,
                font=("Segoe UI", 9),
                cursor="hand2",
            ).pack(side="right")

    def _log(self, line: str) -> None:
        def append() -> None:
            self.log_text.configure(state="normal")
            self.log_text.insert("end", line + "\n")
            self.log_text.see("end")
            self.log_text.configure(state="disabled")

        self.root.after(0, append)

    def _toggle_log(self) -> None:
        self.log_visible = not self.log_visible
        if self.log_visible:
            self.log_frame.pack(fill="both", expand=False, pady=(0, 6))
        else:
            self.log_frame.pack_forget()

    def _refresh_deps(self) -> None:
        for w in self.dep_badges_row.winfo_children():
            w.destroy()
        deps = check_dependencies()
        for name, ok, req, _detail in deps:
            fg = STATUS_OK if ok else (STATUS_ERR if req else STATUS_WARN)
            sym = "✓" if ok else ("✗" if req else "○")
            tk.Label(
                self.dep_badges_row,
                text=f"{sym} {name}",
                bg=BG_CARD_HI,
                fg=fg,
                padx=10,
                pady=3,
                font=("Segoe UI", 9),
            ).pack(side="left", padx=(0, 8))

    def _is_game_built(self) -> tuple[bool, Path | None, Path | None]:
        exe = find_built_exe()
        assets = detect_local_assets()
        return (exe is not None and assets is not None), exe, assets

    def _format_asset_display(self, asset: Path) -> str:
        try:
            rel = asset.resolve().relative_to(REPO_ROOT.resolve())
            return str(rel).replace("\\", "/") + ("/" if asset.is_dir() else "")
        except ValueError:
            return asset.name + ("/" if asset.is_dir() else "")

    def _on_enter_key(self) -> None:
        ready, exe, _assets = self._is_game_built()
        if ready and exe and self.selected_asset is None:
            self._launch_game(exe)
        elif self.selected_asset is not None:
            self._on_build_or_play()
        else:
            self._on_choose_file()

    def _on_primary_btn(self) -> None:
        ready, exe, _assets = self._is_game_built()
        if ready and exe and self.selected_asset is None:
            self._launch_game(exe)
        else:
            self._on_choose_file()

    def _on_secondary_action(self) -> None:
        ready, _exe, _assets = self._is_game_built()
        if ready and self.selected_asset is None:
            self._on_choose_file()
        else:
            self._on_build_or_play()

    def _refresh_ready_state(self) -> None:
        ready, exe, assets = self._is_game_built()
        if ready and exe and assets and self.selected_asset is None:
            exe_display = exe.name
            asset_disp = self._format_asset_display(assets)
            self.drop_title.configure(text="Powerdrome is Ready to Play")
            self.drop_sub.configure(
                text=f"Local native build detected ({exe_display} is ready in the main folder).\n"
                     f"Click Play below, double-click {exe_display} directly anytime, or pick a disk to rebuild."
            )
            self.choose_btn.configure(
                text="▶  Play Powerdrome",
                bg=ACCENT_MINT,
                fg=ACCENT_TEXT,
                activebackground=ACCENT_HOV,
                activeforeground=ACCENT_TEXT,
                state="normal",
            )
            self.folder_btn.configure(text="Rebuild from Folder...", state="normal")
            self.build_play_btn.configure(
                text="Rebuild from Disk / Archive...",
                bg=BG_CARD_HI,
                fg=TEXT_MAIN,
                activebackground=BORDER_SUB,
                activeforeground=TEXT_MAIN,
                state="normal",
            )
            self.asset_status_lbl.configure(
                text=f"✓ Built & Ready  —  {exe_display}  +  {asset_disp}",
                fg=STATUS_OK,
            )
            self.footer_hint_lbl.configure(
                text="Enter  Play   •   F5  Play   •   Esc  Exit   •   GNU GPL v3.0"
            )
        elif self.selected_asset is not None:
            self.drop_title.configure(
                text="Ready to Rebuild Powerdrome" if ready else "Ready to Build Powerdrome"
            )
            self.drop_sub.configure(
                text="Select your legally obtained Powerdrome .ADF, WHDLoad .LHA, .ZIP, or extracted folder.\n"
                     "Nothing copyrighted is included in this repository — everything builds locally on your machine."
            )
            self.choose_btn.configure(
                text="Choose Different Disk / Archive",
                bg=BG_CARD_HI,
                fg=TEXT_MAIN,
                activebackground=BORDER_SUB,
                activeforeground=TEXT_MAIN,
                state="normal",
            )
            self.folder_btn.configure(text="Choose Folder...", state="normal")
            self.build_play_btn.configure(
                text="Rebuild & Play Powerdrome" if ready else "Build & Play Powerdrome",
                bg=ACCENT_MINT,
                fg=ACCENT_TEXT,
                activebackground=ACCENT_HOV,
                activeforeground=ACCENT_TEXT,
                state="normal",
            )
            self.footer_hint_lbl.configure(
                text="Enter  Build & Play   •   F5  Build & Play   •   Esc  Exit   •   GNU GPL v3.0"
            )
        else:
            # Check if assets exist locally even though exe isn't built yet
            if assets is not None:
                self.selected_asset = assets
                ok, desc = is_valid_asset_source(assets)
                if ok:
                    self.asset_status_lbl.configure(
                        text=f"✓ Local assets detected ({desc}) — click Build & Play!",
                        fg=STATUS_OK,
                    )
                    self._refresh_ready_state()
                    return
            self.drop_title.configure(text="Drop or choose your Amiga disk here")
            self.drop_sub.configure(
                text="Select your legally obtained Powerdrome .ADF, WHDLoad .LHA, .ZIP, or extracted folder.\n"
                     "Nothing copyrighted is included in this repository — everything builds locally on your machine."
            )
            self.choose_btn.configure(
                text="Choose Amiga Disk / Archive",
                bg=ACCENT_MINT,
                fg=ACCENT_TEXT,
                activebackground=ACCENT_HOV,
                activeforeground=ACCENT_TEXT,
                state="normal",
            )
            self.folder_btn.configure(text="Choose Folder...", state="normal")
            self.build_play_btn.configure(
                text="Build & Play Powerdrome",
                bg="#1d4ed8",
                fg="#ffffff",
                activebackground="#2563eb",
                activeforeground="#ffffff",
                state="disabled",
            )
            self.footer_hint_lbl.configure(
                text="Enter  Choose file   •   F5  Build & Play   •   Esc  Exit   •   GNU GPL v3.0"
            )

    def _on_dnd_drop(self, event: object) -> None:
        if self.busy:
            return
        raw = getattr(event, "data", "")
        if not raw:
            return
        cleaned = raw.strip()
        if cleaned.startswith("{") and "}" in cleaned:
            cleaned = cleaned[1 : cleaned.index("}")]
        else:
            cleaned = cleaned.split()[0]
        p = Path(cleaned)
        if p.exists():
            self._set_selected_asset(p)

    def _on_choose_file(self) -> None:
        if self.busy:
            return
        path = filedialog.askopenfilename(
            title="Select Powerdrome Amiga Disk or Archive",
            filetypes=[
                ("Amiga Disk / Archive", "*.adf *.lha *.lzh *.zip"),
                ("All Files", "*.*"),
            ],
        )
        if path:
            self._set_selected_asset(Path(path))

    def _on_choose_folder(self) -> None:
        if self.busy:
            return
        path = filedialog.askdirectory(title="Select Folder Containing Powerdrome .ADF/.LHA or Extracted Files")
        if path:
            self._set_selected_asset(Path(path))

    def _set_selected_asset(self, path: Path) -> None:
        ok, desc = is_valid_asset_source(path)
        if not ok:
            messagebox.showwarning("Invalid Powerdrome Asset", desc)
            return
        self.selected_asset = path
        if path.is_dir():
            self.asset_status_lbl.configure(text=f"✓ Selected folder: {desc}", fg=ACCENT_MINT)
        else:
            digest = sha256_file(path)
            matched = KNOWN_SHA256.get(digest)
            if matched:
                self.asset_status_lbl.configure(
                    text=f"✓ Verified ({matched})  —  {path.name}", fg=STATUS_OK
                )
            else:
                self.asset_status_lbl.configure(
                    text=f"○ Selected: {path.name} (SHA-256: {digest[:16]}... — custom/unlisted release)",
                    fg=STATUS_WARN,
                )
        self._refresh_ready_state()

    def _show_dep_links(self) -> None:
        win = tk.Toplevel(self.root)
        win.title("Required & Optional Dependencies — Download Links")
        win.geometry("650x390")
        win.configure(bg=BG_ROOT)
        win.transient(self.root)

        tk.Label(
            win,
            text="Build Dependencies & Official Download Links",
            bg=BG_ROOT,
            fg=TEXT_MAIN,
            font=("Segoe UI", 13, "bold"),
            pady=14,
        ).pack()
        tk.Label(
            win,
            text="SDL2 and stb are fetched automatically by CMake during build. ADF & LHA readers are built in.",
            bg=BG_ROOT,
            fg=TEXT_MUTED,
            font=("Segoe UI", 9),
        ).pack(pady=(0, 10))

        for name, url, desc in DEPENDENCY_LINKS:
            row = tk.Frame(win, bg=BG_CARD, padx=14, pady=8, highlightbackground=BORDER_SUB, highlightthickness=1)
            row.pack(fill="x", padx=20, pady=4)
            tk.Label(row, text=name, bg=BG_CARD, fg=TEXT_MAIN, font=("Segoe UI", 10, "bold")).pack(side="left")
            tk.Button(
                row,
                text="Open Download Page",
                command=lambda u=url: webbrowser.open(u),
                bg=ACCENT_MINT,
                fg=ACCENT_TEXT,
                relief="flat",
                bd=0,
                padx=10,
                pady=4,
                font=("Segoe UI", 8, "bold"),
                cursor="hand2",
            ).pack(side="right")
            tk.Label(row, text=f"  ({desc})", bg=BG_CARD, fg=TEXT_DIM, font=("Segoe UI", 8)).pack(side="left")

    def _on_install_deps(self) -> None:
        if self.busy:
            return
        sysname = platform.system()
        if sysname == "Windows":
            if not shutil.which("winget"):
                messagebox.showinfo(
                    "Install Dependencies",
                    "winget was not found. Opening Download Links so you can install CMake, Git, and VS Build Tools.",
                )
                self._show_dep_links()
                return
            cmd = [
                "pwsh" if shutil.which("pwsh") else "powershell",
                "-NoProfile",
                "-ExecutionPolicy",
                "Bypass",
                "-File",
                str(REPO_ROOT / "scripts" / "setup.ps1"),
                "-InstallDepsOnly",
            ]
            msg = "Run Windows winget installer to install any missing build tools (CMake, Git, Visual Studio C++ Build Tools)?"
        elif sysname == "Darwin":
            cmd = ["bash", str(REPO_ROOT / "scripts" / "setup.sh"), "--install-deps-only"]
            msg = "Install missing macOS build tools using Xcode Command Line Tools / Homebrew (cmake, git)?"
        else:
            cmd = ["bash", str(REPO_ROOT / "scripts" / "setup.sh"), "--install-deps-only"]
            msg = "Install missing Linux build dependencies (cmake, git, g++, OpenGL & SDL2 dev packages) using your system package manager?"

        if not messagebox.askyesno("Install Missing Dependencies", msg):
            return
        if not self.log_visible:
            self._toggle_log()
        self._set_busy(True, "Installing missing dependencies...")
        threading.Thread(target=self._run_dep_install_thread, args=(cmd,), daemon=True).start()

    def _run_dep_install_thread(self, cmd: list[str]) -> None:
        try:
            rc = self._run_logged(cmd)
            self.root.after(0, self._refresh_deps)
            if rc == 0:
                self._finish_ui("Dependencies installed. Ready to build!", 100)
            else:
                self._finish_ui("Dependency installer exited with errors — check Log or Download Links.", 0)
        except Exception as exc:
            self._log(f"Error: {exc}")
            self._finish_ui("Dependency install failed — use Download Links.", 0)

    def _on_export_assets(self) -> None:
        if self.busy:
            return
        exe = find_built_exe()
        assets = self.selected_asset or detect_local_assets()
        if not exe or not assets:
            messagebox.showinfo(
                "Export Editable PNGs & WAVs",
                "Build once from your Amiga disk first so powerdrome and your asset path are ready.",
            )
            return

        out_dir = REPO_ROOT / "exported_assets"
        if not self.log_visible:
            self._toggle_log()
        self._set_busy(True, "Exporting all Amiga artwork PNGs, BOB sprites, and SFX WAVs...")

        def worker() -> None:
            rc = self._run_logged([str(exe), "--assets", str(assets), "--export-assets", str(out_dir)])
            if rc == 0:
                self._finish_ui(f"Exported editable PNGs & WAVs to {out_dir.name}/!", 100)
                self.root.after(0, lambda: open_folder_in_os(out_dir))
            else:
                self._finish_ui("Asset export failed — check Log.", 0)

        threading.Thread(target=worker, daemon=True).start()

    def _on_build_or_play(self) -> None:
        if self.busy:
            return
        ready, exe, _assets = self._is_game_built()
        if self.selected_asset is None and ready and exe:
            self._launch_game(exe)
            return

        if self.selected_asset is None:
            self._on_choose_file()
            return

        missing_req = [name for name, ok, req, _ in check_dependencies() if req and not ok]
        if missing_req:
            if messagebox.askyesno(
                "Missing Dependencies",
                f"Required tools are missing: {', '.join(missing_req)}.\n\n"
                "Would you like to open the Download Links window (or click 'Install Missing Dependencies')?",
            ):
                self._show_dep_links()
            return

        if not self.log_visible:
            self._toggle_log()
        self.cancel_flag = False
        self._set_busy(True, "[1/3] Preparing Amiga asset...")
        threading.Thread(target=self._build_pipeline_thread, args=(self.selected_asset,), daemon=True).start()

    def _set_busy(self, busy: bool, status: str) -> None:
        def update() -> None:
            self.busy = busy
            st = "disabled" if busy else "normal"
            self.choose_btn.configure(state=st)
            self.folder_btn.configure(state=st)
            self.build_play_btn.configure(state=st)
            self.export_btn.configure(state=st)
            self.step_lbl.configure(text=status)
            if busy:
                self.cancel_btn.pack(side="left", padx=5)
            else:
                self.cancel_btn.pack_forget()

        self.root.after(0, update)

    def _set_progress(self, pct: int, status: str) -> None:
        def update() -> None:
            self.progress["value"] = pct
            self.step_lbl.configure(text=status)

        self.root.after(0, update)

    def _finish_ui(self, status: str, pct: int) -> None:
        def update() -> None:
            self.progress["value"] = pct
            self._set_busy(False, status)
            self._refresh_ready_state()

        self.root.after(0, update)

    def _on_cancel(self) -> None:
        self.cancel_flag = True
        if self.active_proc and self.active_proc.poll() is None:
            self.active_proc.terminate()
        self._log("[Cancelled by user]")

    def _run_logged(self, cmd: list[str]) -> int:
        self._log("$ " + " ".join(cmd))
        self.active_proc = subprocess.Popen(
            cmd,
            cwd=str(REPO_ROOT),
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
            encoding="utf-8",
            errors="replace",
        )
        assert self.active_proc.stdout is not None
        for line in self.active_proc.stdout:
            self._log(line.rstrip())
            if self.cancel_flag:
                self.active_proc.terminate()
                break
        rc = self.active_proc.wait()
        self.active_proc = None
        return rc

    def _prepare_asset(self, source: Path) -> Path:
        """If user provided a .zip, unpack to ./extracted/ locally; otherwise use directly."""
        if source.is_file() and source.suffix.lower() == ".zip":
            dest = REPO_ROOT / "extracted" / source.stem
            dest.mkdir(parents=True, exist_ok=True)
            self._log(f"[Assets] Unpacking ZIP archive to {dest} ...")
            with zipfile.ZipFile(source, "r") as zf:
                zf.extractall(dest)
            for p in dest.rglob("*"):
                if p.is_file() and p.suffix.lower() in {".adf", ".lha", ".lzh"}:
                    return p
            return dest
        return source

    def _stop_running_game(self) -> None:
        if platform.system() == "Windows":
            subprocess.run(
                ["taskkill", "/F", "/IM", "powerdrome.exe"],
                stdout=subprocess.DEVNULL,
                stderr=subprocess.DEVNULL,
            )

    def _build_pipeline_thread(self, source: Path) -> None:
        try:
            self._set_progress(15, "[1/3] Saving asset configuration & checking files...")
            resolved = self._prepare_asset(source)
            ok, desc = is_valid_asset_source(resolved)
            if not ok:
                self._finish_ui(f"Invalid asset: {desc}", 0)
                return
            save_assets_path(resolved)
            self._log(f"[Config] Saved assetsPath -> {resolved}")

            self._stop_running_game()

            self._set_progress(35, "[2/3] Configuring CMake (fetching SDL2 + stb if needed)...")
            cfg_cmd = ["cmake", "-S", str(REPO_ROOT), "-B", str(REPO_ROOT / "build")]
            if platform.system() != "Windows":
                cfg_cmd.append("-DCMAKE_BUILD_TYPE=Release")
            if self._run_logged(cfg_cmd) != 0 or self.cancel_flag:
                self._finish_ui("CMake configure failed — check Log.", 0)
                return

            self._set_progress(65, "[3/3] Compiling native powerdrome (C++20 / OpenGL 3.3)...")
            jobs = str(os.cpu_count() or 4)
            bld_cmd = ["cmake", "--build", str(REPO_ROOT / "build"), "--config", "Release", "--parallel", jobs]
            if self._run_logged(bld_cmd) != 0 or self.cancel_flag:
                self._finish_ui("Native build failed — check Log.", 0)
                return

            exe = stage_root_executable()
            if not exe:
                self._finish_ui("Build succeeded but powerdrome executable was not found.", 0)
                return

            self.selected_asset = None
            self._log(f"[Done] Built & staged in main folder: {exe}")
            self._finish_ui(f"Ready! Built {exe.name} in main folder.", 100)
            self.root.after(200, lambda: self._launch_game(exe))
        except Exception as exc:
            self._log(f"[ERROR] {exc}")
            self._finish_ui(f"Build error: {exc}", 0)

    def _launch_game(self, exe: Path) -> None:
        self._log(f"[Launch] Starting {exe} ...")
        try:
            subprocess.Popen([str(exe)], cwd=str(REPO_ROOT))
            self.step_lbl.configure(text=f"Launched {exe.name}!")
        except Exception as exc:
            messagebox.showerror("Launch Error", f"Failed to launch {exe}:\n{exc}")

    def _on_exit(self) -> None:
        if self.busy:
            self._on_cancel()
        self.root.destroy()


def main() -> None:
    initial_asset = sys.argv[1] if len(sys.argv) > 1 else None
    if HAS_DND and TkinterDnD is not None:
        root = TkinterDnD.Tk()
    else:
        root = tk.Tk()
    PowerdromeLauncherApp(root, initial_asset=initial_asset)
    root.mainloop()


if __name__ == "__main__":
    main()
