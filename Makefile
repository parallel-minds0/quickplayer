# SPDX-License-Identifier: GPL-3.0-only
.DEFAULT_GOAL := all
.DELETE_ON_ERROR:

triple := $(shell $(CC) -dumpmachine)
ifneq ($(firstword $(subst -, ,$(triple))),x86_64)
$(error Expected an x86_64 compiler, got $(triple))
endif

ts := vendor/tinyscheme
flags := -std=gnu11 -I$(ts) -Ivendor -DCELL_SEGSIZE=65536 -DUSE_DL=0
CFLAGS ?= -O2

ifneq ($(findstring mingw,$(triple)),)
platform := windows
exe := .exe
SDL2_DIR ?= build/SDL2-2.30.11/x86_64-w64-mingw32
MPV_DIR ?= build/mpv
flags += -include io.h -DUSE_STRLWR=0
host_flags := -I$(SDL2_DIR)/include/SDL2
host_libs := -mwindows -L$(SDL2_DIR)/lib -lSDL2 $(MPV_DIR)/libmpv.dll.a -lcomdlg32 -lshell32
dlls := $(SDL2_DIR)/bin/SDL2.dll $(MPV_DIR)/libmpv-2.dll
else ifneq ($(findstring linux,$(triple)),)
platform := linux
launcher := packaging/quickplayer.desktop packaging/register-player.sh
flags += -include unistd.h
host_flags = $(shell pkg-config --cflags sdl2)
host_libs = $(shell pkg-config --libs sdl2) -lmpv
else
$(error Unsupported compiler target $(triple))
endif

obj := build/$(platform)-x86_64
VERSION ?= 0.0.1-pre-alpha.3
ifeq ($(platform),windows)
WINDRES ?= windres
resource := $(obj)/quickplayer-$(VERSION).o
$(resource): packaging/quickplayer.rc packaging/quickplayer.ico | $(obj)
	$(WINDRES) -DQP_VERSION=$(VERSION) -i $< -o $@
endif
out := dist/quickplayer-$(platform)-x86_64
player := $(out)/quickplayer$(exe)
cli := $(out)/tinyscheme$(exe)
runtime := $(wildcard *.scm) $(ts)/init.scm README.md BUILD.md LICENSE \
           native/mpv-GPL.txt native/SDL2-LICENSE.txt native/stb-LICENSE.txt

.PHONY: all bundle test self-test run clean
all: bundle
bundle: $(player) $(cli) $(dlls)
	cp $(runtime) $(dlls) $(launcher) $(out)/
	cp vendor/nanosvg/LICENSE.txt $(out)/NanoSVG-LICENSE.txt
	cp $(ts)/COPYING $(out)/TinyScheme-LICENSE.txt
	cp -R assets platform $(out)/

$(obj) $(out):
	mkdir -p $@

$(obj)/host.o: native/host.c
$(obj)/embedded.o $(obj)/cli.o: $(ts)/scheme.c
$(obj)/host.o $(obj)/embedded.o: flags += -DUSE_INTERFACE=1 -DSTANDALONE=0
$(obj)/host.o: flags += $(host_flags)
$(obj)/host.o $(obj)/embedded.o $(obj)/cli.o: | $(obj)
	$(CC) $(CPPFLAGS) $(flags) $(CFLAGS) -MMD -MP -c $< -o $@

$(player): $(obj)/host.o $(obj)/embedded.o $(resource) | $(out)
	$(CC) $(LDFLAGS) $^ $(host_libs) -lm $(LDLIBS) -o $@

$(cli): $(obj)/cli.o | $(out)
	$(CC) $(LDFLAGS) $^ -lm $(LDLIBS) -o $@

test: $(cli)
	TINYSCHEMEINIT=$(ts)/init.scm $(cli) platform-test.scm
	TINYSCHEMEINIT=$(ts)/init.scm $(cli) controls-test.scm
	TINYSCHEMEINIT=$(ts)/init.scm $(cli) repl-test.scm
	TINYSCHEMEINIT=$(ts)/init.scm $(cli) timeline-test.scm
	TINYSCHEMEINIT=$(ts)/init.scm $(cli) tracks-test.scm
	TINYSCHEMEINIT=$(ts)/init.scm $(cli) project-test.scm

self-test: bundle
	$(player) --self-test

run: bundle
	$(player)

clean:
	rm -rf $(obj) $(out)

-include $(wildcard $(obj)/*.d)

.PHONY: rpm deb tar portable
rpm deb tar portable: bundle
	bash packaging/linux.sh $@ $(VERSION)
