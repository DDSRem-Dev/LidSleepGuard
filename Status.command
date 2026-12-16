#!/bin/zsh
# SPDX-License-Identifier: GPL-3.0-only
target="gui/$(id -u)/local.lidsleepguard"
bin="$HOME/Library/Application Support/LidSleepGuard/LidSleepGuard"
logfile="$HOME/Library/Logs/LidSleepGuard.log"
if /bin/launchctl print "$target" 2>/dev/null | grep -q 'state = running'; then
    echo "LidSleepGuard is running."
else
    echo "LidSleepGuard is not running."
fi
if [[ -x "$bin" ]]; then
    "$bin" --version || true
    "$bin" --status
    echo "AC=1 means plugged in. LidClosed=1 means closed. SleepDisabled=1 means sleep is disabled."
fi
if [[ -f "$logfile" ]]; then tail -15 "$logfile"; fi
/usr/bin/pmset -g stats
/usr/sbin/sysctl kern.sleeptime kern.waketime
