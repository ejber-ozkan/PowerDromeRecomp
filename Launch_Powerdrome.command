#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Powerdrome Static Recomp v0.1 — macOS Click-to-Launch Wrapper
set -euo pipefail
cd "$(dirname "$0")"

if [ -x "./PowerDromeRecomp_Launcher" ]; then
    exec "./PowerDromeRecomp_Launcher" "$@"
fi

if ! command -v python3 >/dev/null 2>&1; then
    echo "Native launcher not built yet and Python 3 was not found."
    echo "Download Python: https://www.python.org/downloads/macos/  (or: brew install python)"
    echo "Or run the CLI script directly: ./scripts/setup.sh"
    exit 1
fi

exec python3 "./powerdrome_launcher.py" "$@"
