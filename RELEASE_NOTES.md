## First public release

LidSleepGuard watches for a MacBook that stays awake after you close its lid and disconnect external power. It checks again after eight seconds and can send one sleep request. Opening the lid or reconnecting power cancels pending work.

Download **LidSleepGuard-1.0.0-macOS-universal.zip** for macOS 13 or later. The archive includes the Apple silicon and Intel binary, complete source, GPLv3 license, and three scripts for installation, status, and removal. Use the [installation guide](https://github.com/DDSRem-Dev/LidSleepGuard/blob/v1.0.0/README.md#install) to verify the archive or build locally.

**Before installing**, check the behavior table in the README. The helper prevents ordinary idle system sleep while the lid is open or power is connected. This can increase battery use. macOS retains control of thermal and low-battery protection.

The binary is ad hoc signed. It has no Apple Developer ID signature or notarization. Test on a ventilated desk before relying on sleep during travel. Hardware testing has been limited to Apple silicon.
