#!/bin/zsh
# SPDX-License-Identifier: GPL-3.0-only
set -eu
cd "${0:A:h:h}"
name="LidSleepGuard-$(cat VERSION)-macOS-universal"
stage="$(mktemp -d)"
trap 'rm -rf "$stage"' EXIT
dest="$stage/$name"
mkdir -p "$dest"/{build,src,tests,scripts} dist
cp Install.command Uninstall.command Status.command VERSION LICENSE README.md Makefile "$dest/"
cp build/LidSleepGuard "$dest/build/"
cp src/LidSleepGuard.c "$dest/src/"
cp tests/installer.zsh "$dest/tests/"
cp scripts/package.zsh "$dest/scripts/"
(cd "$stage" && /usr/bin/zip -Xqr "$name.zip" "$name")
mv "$stage/$name.zip" dist/
cd dist
shasum -a 256 "$name.zip" > SHA256SUMS
shasum -a 256 -c SHA256SUMS
unzip -tq "$name.zip"
