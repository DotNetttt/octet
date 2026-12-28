# Use relative build paths so MSYS2 also works from folders containing spaces.
.DEFAULT_GOAL := all
.SUFFIXES:
.PHONY: all tests preview package clean cia 3ds release

COMMON := library metadata scan app batch nds shortcut forwarder
UI := draw ui dialogs forwarder_ui
TARGET := Octet
HOSTCXX ?= g++
HOSTCC ?= cc
SHA2 := third_party/sha-2
HOSTFLAGS := -std=c++17 -O2 -Wall -Wextra -Wpedantic -Iinclude
COMMON_SRC := $(addprefix src/,$(addsuffix .cpp,$(COMMON)))
UI_SRC := $(addprefix src/,$(addsuffix .cpp,$(UI)))
HEADERS := $(wildcard include/*.hpp include/*.h)
PYTHON ?= python
MAKEROM ?= makerom
BANNERTOOL ?= bannertool

build dist:
	@mkdir -p $@

build/host_sha.o: $(SHA2)/sha-256.c $(SHA2)/sha-256.h | build
	$(HOSTCC) -std=c99 -O2 -c $< -o $@

build/tests: build/host_sha.o $(COMMON_SRC) tests/core.cpp tests/forwarder.cpp tests/banner.hpp tests/fixture.hpp $(HEADERS) | build
	$(HOSTCXX) $(HOSTFLAGS) $(COMMON_SRC) tests/core.cpp tests/forwarder.cpp build/host_sha.o -o $@

# A source-only checkout still exercises navigation and invalid inputs.
# CI uses the exact launcher from the published 3DSX.
TEST_LAUNCHER ?= $(firstword $(wildcard dist/Octet.3dsx build/shortcut.cia))
tests: build/tests
	./build/tests $(TEST_LAUNCHER)

build/preview: build/host_sha.o $(COMMON_SRC) $(UI_SRC) tests/preview.cpp tests/fixture.hpp tests/art.hpp tests/banner.hpp $(HEADERS) assets/font.bin src/assets.S | build
	$(HOSTCXX) $(HOSTFLAGS) $(COMMON_SRC) $(UI_SRC) tests/preview.cpp src/assets.S build/host_sha.o -o $@

preview: build/preview
	./build/preview
	$(PYTHON) tools/preview.py

# Native-only targets work without devkitPro.
ifneq ($(strip $(DEVKITPRO)),)
include $(DEVKITPRO)/devkitARM/3ds_rules
ARCH := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
CXXFLAGS := $(ARCH) -std=gnu++17 -D__3DS__ -g -O2 -Wall -Wextra -Wshadow -Wno-psabi \
	-fno-rtti -fno-exceptions -ffunction-sections -fdata-sections -mword-relocations \
	-Iinclude -isystem $(CTRULIB)/include
LDFLAGS := -specs=3dsx.specs -g $(ARCH) -Wl,--gc-sections -L$(CTRULIB)/lib
LIBS := -lctru -lm
OBJ := $(addprefix build/,$(addsuffix .o,$(COMMON) $(UI) main console assets template sha))

build/%.o: src/%.cpp Makefile | build
	$(CXX) $(CXXFLAGS) -MMD -MP -c $< -o $@

build/assets.o: src/assets.S assets/font.bin assets/OFL-Rubik.txt | build
	$(CC) $(ARCH) -c $< -o $@

# This small homebrew application carries one SD-relative path. Its code
# stays uncompressed so the path slot has a fixed length in the package.
build/launcher.o: forwarder/launcher.c include/nds.h | build
	$(CC) $(ARCH) -std=gnu11 -D__3DS__ -Os -Wall -Wextra -ffunction-sections -fdata-sections \
		-Iinclude -isystem $(CTRULIB)/include -c $< -o $@

build/path.o: forwarder/path.S include/nds.h | build
	$(CC) $(ARCH) -Iinclude -c $< -o $@

build/launcher.elf: build/launcher.o build/path.o
	$(CC) $(LDFLAGS) $^ $(LIBS) -o $@

build/shortcut.cia: build/launcher.elf build/Octet.smdh build/Octet.bnr assets/octet.rsf Makefile
	$(MAKEROM) -f cia -o $@ -target t -elf $< -rsf assets/octet.rsf -DOCTET_ID=0xDFEBA \
		-DAPP_TITLE=OctetNDS -DAPP_PRODUCT=CTR-H-ONDF -DAPP_COMPRESS=false -DAPP_REVISION=1 \
		-icon build/Octet.smdh -banner build/Octet.bnr -exefslogo -ver 1024

build/sha.o: $(SHA2)/sha-256.c $(SHA2)/sha-256.h | build
	$(CC) $(ARCH) -std=c99 -O2 -c $< -o $@

build/template.o: src/shortcut.S build/shortcut.cia
	$(CC) $(ARCH) -c $< -o $@

build/$(TARGET).elf: $(OBJ)
	$(CXX) $(LDFLAGS) -Wl,-Map,build/$(TARGET).map $^ $(LIBS) -o $@

build/$(TARGET).smdh: assets/icon.png Makefile | build
	smdhtool --create "Octet" "Nintendo 3DS + DSiWare" "Octet" $< $@

dist/$(TARGET).3dsx: build/$(TARGET).elf build/$(TARGET).smdh | dist
	3dsxtool $< $@ --smdh=build/$(TARGET).smdh

all: dist/$(TARGET).3dsx
build/Octet.bnr: assets/banner.cgfx assets/jingle.wav Makefile | build
	$(BANNERTOOL) makebanner -ci $< -a assets/jingle.wav -o $@

PACKAGE_INPUT := build/Octet.elf build/Octet.smdh build/Octet.bnr assets/octet.rsf Makefile
PACKAGE_FLAGS := -target t -elf build/Octet.elf -rsf assets/octet.rsf -DOCTET_ID=0xEC761 \
                 -DAPP_TITLE=Octet -DAPP_PRODUCT=CTR-P-OCTE -DAPP_COMPRESS=true -DAPP_REVISION=4 \
                 -icon build/Octet.smdh -banner build/Octet.bnr -exefslogo

dist/Octet.cia: $(PACKAGE_INPUT) | dist
	$(MAKEROM) -f cia -o $@ $(PACKAGE_FLAGS) -ver 2064

dist/Octet.3ds: $(PACKAGE_INPUT) | dist
	$(MAKEROM) -f cci -o $@ $(PACKAGE_FLAGS)

cia: dist/Octet.cia
3ds: dist/Octet.3ds
release: all cia 3ds
package: release build/tests
	./build/tests build/shortcut.cia
	$(PYTHON) tools/package.py

-include $(OBJ:.o=.d)
else
all package cia 3ds release:
	@echo "Installer devkitPro (3ds-dev) et définir DEVKITPRO." ; exit 1
endif

clean:
	$(RM) $(OBJ) $(OBJ:.o=.d) build/Octet.map build/Octet.elf build/Octet.smdh build/Octet.bnr \
		build/host_sha.o build/launcher.o build/path.o build/launcher.elf build/shortcut.cia \
		build/tests build/tests.exe build/preview build/preview.exe
