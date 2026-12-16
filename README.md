# LidSleepGuard

[![CI](https://github.com/DDSRem-Dev/LidSleepGuard/actions/workflows/ci.yml/badge.svg)](https://github.com/DDSRem-Dev/LidSleepGuard/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/DDSRem-Dev/LidSleepGuard)](https://github.com/DDSRem-Dev/LidSleepGuard/releases/latest)
[![License](https://img.shields.io/badge/license-GPL--3.0--only-blue)](LICENSE)

Close your MacBook while it is plugged in, then disconnect the charger. Some remote access tools allow sleep again at that point, but macOS can miss the lid-close event. LidSleepGuard gives the Mac a second chance to sleep.

**[Download the latest release](https://github.com/DDSRem-Dev/LidSleepGuard/releases/latest)** · [Install](#install) · [Test safely](#test-safely) · [Uninstall](#uninstall)

## Fixing missed sleep with UU Remote

LidSleepGuard can fix a sleep issue seen with **NetEase UU Remote (UU 远程)** when its keep-awake option is set to **Only when using the power adapter**. If you **close the lid first, then unplug the charger**, your MacBook may stay awake on battery even after UU Remote allows sleep again. This can drain the battery and cause heat buildup while the lid is closed.

You can keep your existing UU Remote settings. Eight seconds after you unplug, LidSleepGuard checks whether the Mac has already slept. If the lid is still closed, the Mac is running on battery, and macOS permits sleep, it can send one sleep request. Opening the lid or reconnecting power cancels the pending request.

If `pmset -g` continues to show `SleepDisabled 1` on battery, check UU Remote’s keep-awake setting and any other apps that manage sleep. LidSleepGuard leaves that system setting unchanged. [Test the behavior on a desk](#test-safely) before putting your MacBook in a bag.

## Behavior

| Lid | Power | What the helper does |
| --- | --- | --- |
| Open | Battery or external | Cancels pending requests and prevents ordinary idle system sleep |
| Closed | External | Cancels pending requests and prevents ordinary idle system sleep |
| Closed | Battery | Releases its idle assertion and checks whether the Mac needs a sleep request |

**Consider the trade-off.** An open MacBook can stay awake on battery for longer than usual. Sleep interrupts remote connections and running tasks. If you depend on automatic idle sleep with the lid open, try the dry run first.

The helper runs as a per-user LaunchAgent. It leaves macOS power preferences, screen locking, fan settings, and remote access apps untouched. It cannot guarantee closed-lid operation on AC or override macOS thermal protection, low-battery sleep, or manual sleep. No administrator password, network connection, or remote access app is required at runtime.

## Install

Use a MacBook with macOS 13 or later and a logged-in desktop session. The universal binary contains arm64 and x86_64 builds. Physical testing has been limited to Apple silicon. The installer checks for the required power and lid properties before making changes.

1. Download the **macOS-universal.zip** archive and **SHA256SUMS** from the [same release](https://github.com/DDSRem-Dev/LidSleepGuard/releases/latest). In Terminal, run `shasum -a 256 -c SHA256SUMS` in the download directory. Check that the archive reports `OK`.
2. Extract the ZIP. Keep the folder intact. Open `Install.command` as your normal user.
3. Open `Status.command` to check the running agent, recent events, and sleep counters. The agent starts automatically at login.

The binary uses an ad hoc signature and has no Apple Developer ID signature or notarization. If Gatekeeper blocks it, use the source build below. Keep system security checks enabled.

### Build from source or try a dry run

Install Xcode Command Line Tools with `xcode-select --install` if needed. Then run

```sh
git clone https://github.com/DDSRem-Dev/LidSleepGuard.git
cd LidSleepGuard
make test
./build/LidSleepGuard --status
./build/LidSleepGuard --dry-run
```

The dry run prints decisions without holding a power assertion or requesting sleep. Press Control-C to stop it. Run `./Install.command` when ready. If building from the universal archive, run `make clean` before `make test` to rebuild the bundled binary.

## Test safely

Save your work and keep the laptop on a hard, ventilated surface. Record the sleep count and last sleep time with `Status.command`.

1. Plug in, close the lid, wait 10 seconds, and disconnect every power source, including a powered dock or display.
2. Wait one minute. Open the lid and leave the charger disconnected for another 40 seconds.
3. Run `Status.command` again. Look for a new sleep time after disconnecting power and verify that the Mac stays awake after reopening. To see the actual sleep reason, run

```sh
pmset -g log | grep -E 'Entering Sleep|Wake from|DarkWake from' | tail -20
```

A request accepted by macOS does not prove the Mac went to sleep. A background wake can also increase the counters. If the machine gets unusually hot, repeatedly sleeps after reopening, or reports `Thermal Emergency Sleep`, stop testing, shut it down, and let it cool. If this recurs, run Apple Diagnostics or contact Apple Support. Never test in a bag.

## How it works

The agent uses IOKit lid and power notifications and reconciles state every 30 seconds while running. It does not schedule wakes. A new lid closure on battery or a switch to battery with the lid already closed starts an eight-second grace period.

If the lid is still closed, the battery is the only power source, the console user is unchanged, and the kernel sleep timestamp has not advanced, the agent checks system policy. It can check again at 16 and 24 seconds if sleep is disabled or lid sleep is unavailable. It sends at most one request per transition. It skips requests when required readings are missing or inconsistent.

The agent writes local event timestamps and state changes to `~/Library/Logs/LidSleepGuard.log`. Use `pmset -g assertions` to check for other apps holding sleep assertions. A dock that still supplies power counts as external power.

## Uninstall

Run `Uninstall.command` as the same user. It unloads the job and removes its binary, LaunchAgent, and local log. To upgrade, uninstall the old copy first. The installer refuses to overwrite an existing installation.

| Item | Location |
| --- | --- |
| Binary | `~/Library/Application Support/LidSleepGuard/LidSleepGuard` |
| Login agent | `~/Library/LaunchAgents/local.lidsleepguard.plist` |
| Log | `~/Library/Logs/LidSleepGuard.log` |

## Contributing

Run `make test` for simulated lid and power events, architecture checks, and installer tests in a temporary home directory. Run `make package` to build the universal ZIP and SHA-256 checksum in `dist/`. For a release, update `VERSION` and `RELEASE_NOTES.md`, then push a matching version tag such as `v1.0.0`.

[Report an issue](https://github.com/DDSRem-Dev/LidSleepGuard/issues/new/choose) with your macOS version, Mac model, and order of lid and power events. Redact personal data and avoid posting full system logs.

## License

[GNU General Public License, version 3 only](LICENSE) (SPDX `GPL-3.0-only`).
