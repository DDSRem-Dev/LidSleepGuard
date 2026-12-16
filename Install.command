#!/bin/zsh
# SPDX-License-Identifier: GPL-3.0-only
set -eu
umask 077
cd "${0:A:h}"
base="$HOME/Library/Application Support/LidSleepGuard"
label=local.lidsleepguard
agent="$HOME/Library/LaunchAgents/$label.plist"
logfile="$HOME/Library/Logs/LidSleepGuard.log"
domain="gui/$(id -u)"
if (( EUID == 0 )); then
    echo "Run this as your desktop user without sudo." >&2
    exit 1
fi
if [[ -e "$agent" || -L "$agent" || -e "$base" || -L "$base" || -L "$logfile" ]]; then
    echo "Existing files found. Check Status.command and uninstall the previous version first." >&2
    exit 1
fi
if [[ ! -x build/LidSleepGuard ]]; then
    /usr/bin/make all
fi
bin="$PWD/build/LidSleepGuard"
"$bin" --version
"$bin" --test >/dev/null 2>&1
if ! "$bin" --status; then
    echo "Unable to verify laptop sensors or the active console session. Nothing installed." >&2
    exit 1
fi

tmp="$(mktemp -d)"
p="$tmp/agent.plist"
created=0
loaded=0
done_ok=0
cleanup() {
    if (( created && !done_ok )); then
        if (( loaded )); then /bin/launchctl bootout "$domain/$label" 2>/dev/null || true; fi
        rm -f "$agent" "$base/LidSleepGuard"
        rmdir "$base" 2>/dev/null || true
    fi
    rm -f "$p"
    rmdir "$tmp" 2>/dev/null || true
}
trap cleanup EXIT
plutil -create xml1 "$p"
plutil -insert Label -string "$label" "$p"
plutil -insert ProgramArguments -array "$p"
plutil -insert ProgramArguments.0 -string "$base/LidSleepGuard" "$p"
plutil -insert ProgramArguments.1 -string --watch "$p"
plutil -insert StandardErrorPath -string "$logfile" "$p"
plutil -insert RunAtLoad -bool true "$p"
plutil -insert KeepAlive -bool true "$p"
plutil -insert ThrottleInterval -integer 30 "$p"
plutil -insert LimitLoadToSessionType -string Aqua "$p"
plutil -lint "$p" >/dev/null
mkdir -p "$HOME/Library/LaunchAgents" "$HOME/Library/Logs" "${base:h}"
mkdir "$base"
created=1
/usr/bin/install -m 700 "$bin" "$base/LidSleepGuard"
/usr/bin/install -m 600 "$p" "$agent"
/bin/launchctl bootstrap "$domain" "$agent"
loaded=1
sleep 1
if ! /bin/launchctl print "$domain/$label" | grep -q 'state = running'; then
    echo "Agent did not start. Check $logfile and Login Items in System Settings." >&2
    exit 1
fi
done_ok=1
echo "LidSleepGuard is running. Open Status.command to check it."
