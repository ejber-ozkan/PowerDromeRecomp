#!/usr/bin/env pwsh
# SPDX-License-Identifier: GPL-3.0-or-later
# PowerDromeRecomp v0.1 - Windows Setup & Dependency Installer (BYOA)
#
# Usage:
#   pwsh -File scripts\setup.ps1                          # Interactive setup & build
#   pwsh -File scripts\setup.ps1 path\to\Powerdrome.adf   # Save asset path & build
#   pwsh -File scripts\setup.ps1 -InstallDepsOnly         # Check & optionally install build deps via winget

param(
    [string]$AssetPath = "",
    [switch]$InstallDepsOnly,
    [switch]$AutoInstallDeps,
    [switch]$SkipLaunch
)

$ErrorActionPreference = "Stop"
$RepoRoot = Split-Path -Parent $PSScriptRoot
Set-Location $RepoRoot

Write-Host "=== PowerDromeRecomp v0.1 - Windows Setup ===" -ForegroundColor Cyan
Write-Host "GNU GPL v3.0 - Bring Your Own Assets (no copyrighted files included)`n" -ForegroundColor DarkGray

function Test-VsCompiler {
    if (Get-Command cl -ErrorAction SilentlyContinue) { return $true }
    $vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
    if (Test-Path $vswhere) {
        $inst = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath 2>$null
        if (-not [string]::IsNullOrWhiteSpace($inst)) { return $true }
    }
    return $false
}

function Ensure-Dependencies {
    $missing = @()
    if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) {
        $missing += [pscustomobject]@{ Name="CMake 3.20+"; WingetId="Kitware.CMake"; Url="https://cmake.org/download/"; Required=$true }
    }
    if (-not (Get-Command git -ErrorAction SilentlyContinue)) {
        $missing += [pscustomobject]@{ Name="Git"; WingetId="Git.Git"; Url="https://git-scm.com/downloads"; Required=$true }
    }
    if (-not (Test-VsCompiler)) {
        $missing += [pscustomobject]@{ Name="Visual Studio 2022 C++ Build Tools"; WingetId="Microsoft.VisualStudio.2022.BuildTools"; Url="https://visualstudio.microsoft.com/visual-cpp-build-tools/"; Required=$true }
    }
    if (-not (Get-Command python -ErrorAction SilentlyContinue) -and -not (Get-Command py -ErrorAction SilentlyContinue)) {
        $missing += [pscustomobject]@{ Name="Python 3 (optional, for GUI Launcher)"; WingetId="Python.Python.3.12"; Url="https://www.python.org/downloads/"; Required=$false }
    }

    if ($missing.Count -eq 0) {
        Write-Host "[OK] All required & optional build dependencies are installed." -ForegroundColor Green
        return
    }

    Write-Host "Missing dependencies detected:" -ForegroundColor Yellow
    foreach ($m in $missing) {
        $tag = if ($m.Required) { "[REQUIRED]" } else { "[OPTIONAL]" }
        Write-Host "  $tag $($m.Name) -> Download: $($m.Url)" -ForegroundColor $(if ($m.Required) { "Red" } else { "Yellow" })
    }

    $hasWinget = [bool](Get-Command winget -ErrorAction SilentlyContinue)
    if ($hasWinget) {
        $doInstall = $AutoInstallDeps -or $InstallDepsOnly
        if (-not $doInstall) {
            $ans = Read-Host "`nInstall missing dependencies automatically via winget? [y/N]"
            $doInstall = ($ans -match "^[Yy]")
        }
        if ($doInstall) {
            foreach ($m in $missing) {
                Write-Host "`nInstalling $($m.Name) ($($m.WingetId))..." -ForegroundColor Cyan
                if ($m.WingetId -eq "Microsoft.VisualStudio.2022.BuildTools") {
                    winget install -e --id $m.WingetId --accept-source-agreements --accept-package-agreements --override "--quiet --wait --norestart --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended"
                } else {
                    winget install -e --id $m.WingetId --accept-source-agreements --accept-package-agreements
                }
            }
            Write-Host "`nRefresh your terminal (PATH) after installing new tools before building." -ForegroundColor Green
        }
    } else {
        Write-Host "`nwinget not found - install the missing tools using the official download links above." -ForegroundColor Yellow
    }

    if ($InstallDepsOnly) { return }
    if (-not (Get-Command cmake -ErrorAction SilentlyContinue) -or -not (Get-Command git -ErrorAction SilentlyContinue) -or -not (Test-VsCompiler)) {
        Write-Error "Required build tools are still missing. Install them via the links above, open a new terminal, and re-run."
        exit 1
    }
}

function Save-AssetsPath([string]$SelectedPath) {
    $cfgPath = Join-Path $RepoRoot "powerdrome_settings.cfg"
    $map = [ordered]@{}
    if (Test-Path $cfgPath) {
        foreach ($l in (Get-Content $cfgPath -ErrorAction SilentlyContinue)) {
            $eq = $l.IndexOf('=')
            if ($eq -gt 0) { $map[$l.Substring(0, $eq).Trim()] = $l.Substring($eq + 1).Trim() }
        }
    }
    $map["assetsPath"] = $SelectedPath
    $lines = foreach ($k in $map.Keys) { "$k=$($map[$k])" }
    Set-Content -Path $cfgPath -Value $lines -Encoding ASCII
}

Ensure-Dependencies
if ($InstallDepsOnly) { exit 0 }

if ([string]::IsNullOrWhiteSpace($AssetPath)) {
    # Auto-detect existing local OriginalAssets folder or saved assetsPath
    $origDir = Join-Path $RepoRoot "OriginalAssets"
    $detected = ""
    if (Test-Path $origDir) {
        $found = Get-ChildItem $origDir -File -ErrorAction SilentlyContinue |
                 Where-Object { $_.Extension -in ".adf",".ADF",".lha",".LHA",".lzh" } |
                 Select-Object -First 1
        if ($found) { $detected = "OriginalAssets" }
    }

    Write-Host "Tip: For the cross-platform graphical launcher UI, double-click: .\Launch_Powerdrome.bat" -ForegroundColor DarkCyan
    if ($detected) {
        Write-Host "Detected local Amiga assets in: $detected" -ForegroundColor Green
        $in = Read-Host "Press ENTER to use '$detected', or enter another path to your .ADF/.LHA/.ZIP/folder"
        $AssetPath = if ([string]::IsNullOrWhiteSpace($in)) { $detected } else { $in }
    } else {
        Write-Host "Supply your legally obtained Amiga copy of Powerdrome (.adf, .lha, .zip, or extracted folder)."
        Write-Host "See CHECKSUMS.md for verified releases (or press ENTER to drag & drop in-game later)."
        $AssetPath = Read-Host "Path to original asset"
    }
}

$AssetPath = $AssetPath.Trim('"').Trim("'")
if (-not [string]::IsNullOrWhiteSpace($AssetPath)) {
    if (-not (Test-Path $AssetPath)) {
        Write-Error "Path not found: $AssetPath"
        exit 1
    }
    if ($AssetPath.EndsWith(".zip", [System.StringComparison]::OrdinalIgnoreCase)) {
        $unpack = Join-Path $RepoRoot "extracted\unpacked_zip"
        if (Test-Path $unpack) { Remove-Item -Recurse -Force $unpack }
        Expand-Archive -Path $AssetPath -DestinationPath $unpack -Force
        $found = Get-ChildItem -Recurse -File $unpack | Where-Object { $_.Extension -in ".adf",".ADF",".lha",".LHA",".lzh" } | Select-Object -First 1
        $AssetPath = if ($found) { $found.FullName } else { $unpack }
    }
    Save-AssetsPath $AssetPath
    Write-Host "[Config] Saved assetsPath=$AssetPath to powerdrome_settings.cfg" -ForegroundColor Green
}

# Stop running instance if locked on Windows
Get-Process powerdrome -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue

Write-Host "`n[1/2] Configuring CMake (fetching SDL2 + stb automatically if needed)..." -ForegroundColor Yellow
cmake -S $RepoRoot -B (Join-Path $RepoRoot "build")
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "`n[2/2] Compiling native powerdrome (C++20 / OpenGL 3.3 Release)..." -ForegroundColor Yellow
cmake --build (Join-Path $RepoRoot "build") --config Release --parallel
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$BuiltExe = if (Test-Path "build\Release\powerdrome.exe") { "build\Release\powerdrome.exe" } elseif (Test-Path "build\powerdrome.exe") { "build\powerdrome.exe" } else { $null }
if ($BuiltExe) {
    Copy-Item -Force $BuiltExe (Join-Path $RepoRoot "powerdrome.exe")
}

Write-Host "`nDone! Launch directly via .\powerdrome.exe (or .\Launch_Powerdrome.bat)" -ForegroundColor Green
if (-not $SkipLaunch -and (Test-Path (Join-Path $RepoRoot "powerdrome.exe"))) {
    Start-Process -FilePath (Join-Path $RepoRoot "powerdrome.exe") -WorkingDirectory $RepoRoot
}
