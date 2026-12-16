#!/bin/zsh
# SPDX-License-Identifier: GPL-3.0-only
# Exercise the shipping scripts in a temporary home without registering a job.
set -eu
cd "${0:A:h:h}"
sandbox="$(mktemp -d)"
trap 'rm -rf "$sandbox"' EXIT
export HOME="$sandbox/Test User"
mkdir -p "$HOME" "$sandbox/build"
for script in Install.command Uninstall.command Status.command; do
    sed 's|/bin/launchctl|./fake-launchctl|g' "$script" > "$sandbox/$script"
done
cd "$sandbox"
cat > fake-launchctl <<'MOCK'
#!/bin/zsh
case "$1" in
    bootstrap) [[ "$3" == "$HOME/Library/LaunchAgents/local.lidsleepguard.plist" && -f "$3" && -z "${FAIL_BOOT:-}" ]] || exit 1
               touch job ;;
    print) [[ -f job ]] || exit 1
           echo 'state = running' ;;
    bootout) rm job ;;
    *) exit 1 ;;
esac
MOCK
printf '#!/bin/zsh\nexit 0\n' > build/LidSleepGuard
chmod +x fake-launchctl build/LidSleepGuard
base="$HOME/Library/Application Support/LidSleepGuard"
agent="$HOME/Library/LaunchAgents/local.lidsleepguard.plist"
if FAIL_BOOT=1 /bin/zsh Install.command; then exit 1; fi
[[ ! -e "$agent" && ! -e "$base" ]] || exit 1
/bin/zsh Install.command
[[ -f job && -x "$base/LidSleepGuard" ]] || exit 1
[[ "$(plutil -extract ProgramArguments.1 raw "$agent")" == --watch ]] || exit 1
if /bin/zsh Install.command 2>/dev/null; then exit 1; fi
/bin/zsh Uninstall.command
[[ ! -e job && ! -e "$base" && ! -e "$agent" ]] || exit 1
echo "Install, rollback, duplicate install and uninstall tests passed."
