# SPDX-License-Identifier: GPL-3.0-only
VERSION := $(shell cat VERSION)
CFLAGS := -std=c11 -D_DARWIN_C_SOURCE -Wall -Wextra -Werror -O2 -mmacosx-version-min=13.0
FRAMEWORKS := -framework CoreFoundation -framework IOKit
BIN := build/LidSleepGuard
.PHONY: all test package clean

all: $(BIN)

$(BIN): src/LidSleepGuard.c Makefile VERSION
	mkdir -p build
	xcrun clang $(CFLAGS) -DVERSION='"$(VERSION)"' -arch arm64 -arch x86_64 $< $(FRAMEWORKS) -o $@
	codesign --force --sign - --identifier io.github.ddsrem-dev.LidSleepGuard $@

test: $(BIN)
	$(BIN) --test
	$(BIN) --version | grep -Fx "LidSleepGuard $(VERSION)"
	lipo -archs $(BIN) | grep -w arm64 | grep -w x86_64
	codesign --verify --strict --all-architectures $(BIN)
	@for script in *.command scripts/*.zsh tests/*.zsh; do /bin/zsh -n "$$script" || exit 1; done
	/bin/zsh tests/installer.zsh

package: test
	/bin/zsh scripts/package.zsh

clean:
	rm -rf build dist
