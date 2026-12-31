@echo off
REM SPDX-License-Identifier: GPL-3.0-or-later
REM Powerdrome Static Recomp v0.1 - Windows Click-to-Launch / Drag-and-Drop Wrapper
setlocal
cd /d "%~dp0"

if exist "%~dp0PowerDromeRecomp_Launcher.exe" (
    start "" "%~dp0PowerDromeRecomp_Launcher.exe" %*
    exit /b 0
)

where python >nul 2>nul
if %errorlevel% neq 0 (
    where py >nul 2>nul
    if %errorlevel% neq 0 (
        echo Native launcher not built yet and Python 3 was not found.
        echo Run the PowerShell setup script directly to build:
        echo   pwsh -File scripts\setup.ps1
        echo Or install Python 3 for the source-checkout UI: https://www.python.org/downloads/
        pause
        exit /b 1
    )
    py -3 "%~dp0powerdrome_launcher.py" %*
    exit /b %errorlevel%
)

python "%~dp0powerdrome_launcher.py" %*
