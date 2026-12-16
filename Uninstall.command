#!/bin/zsh
# SPDX-License-Identifier: GPL-3.0-only
set -eu
target="gui/$(id -u)/local.lidsleepguard"
base="$HOME/Library/Application Support/LidSleepGuard"
agent="$HOME/Library/LaunchAgents/local.lidsleepguard.plist"
if (( EUID == 0 )) || [[ -L "$base" || -L "$agent" ]]; then
    echo "Check the account and installation paths before removing files." >&2
    exit 1
fi
if [[ ! -f "$agent" ]] || [[ "$(plutil -extract ProgramArguments.0 raw "$agent")" != "$base/LidSleepGuard" ]]; then
    echo "No matching LidSleepGuard installation found." >&2
    exit 1
fi
if /bin/launchctl print "$target" >/dev/null 2>&1; then
    /bin/launchctl bootout "$target"
fi
rm -f "$agent" "$base/LidSleepGuard" "$HOME/Library/Logs/LidSleepGuard.log"
if [[ -d "$base" ]]; then rmdir "$base" || echo "Keeping the folder because other files remain."; fi
echo "Removed LidSleepGuard for the current user."
