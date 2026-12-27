# Use relative build paths so MSYS2 also works from folders containing spaces.
.DEFAULT_GOAL := all
.SUFFIXES:
.PHONY: all tests preview package clean cia 3ds release

COMMON := library metadata scan app batch
UI := draw ui dialogs
TARGET := Octet
HOSTCXX ?= g++
HOSTFLAGS := -std=c++17 -O2 -Wall -Wextra -Wpedantic -Iinclude
COMMON_SRC := $(addprefix src/,$(addsuffix .cpp,$(COMMON)))
UI_SRC := $(addprefix src/,$(addsuffix .cpp,$(UI)))
HEADERS := $(wildcard include/*.hpp)
PYTHON ?= python
MAKEROM ?= makerom
BANNERTOOL ?= bannertool

build dist:
	@mkdir -p $@

build/tests: $(COMMON_SRC) tests/core.cpp tests/fixture.hpp $(HEADERS) | build
	$(HOSTCXX) $(HOSTFLAGS) $(COMMON_SRC) tests/core.cpp -o $@

tests: build/tests
	./build/tests

build/preview: $(COMMON_SRC) $(UI_SRC) tests/preview.cpp tests/fixture.hpp tests/art.hpp tests/banner.hpp $(HEADERS) assets/font.bin src/assets.S | build
	$(HOSTCXX) $(HOSTFLAGS) $(COMMON_SRC) $(UI_SRC) tests/preview.cpp src/assets.S -o $@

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
OBJ := $(addprefix build/,$(addsuffix .o,$(COMMON) $(UI) main console assets))

build/%.o: src/%.cpp Makefile | build
	$(CXX) $(CXXFLAGS) -MMD -MP -c $< -o $@

build/assets.o: src/assets.S assets/font.bin assets/OFL-Rubik.txt | build
	$(CC) $(ARCH) -c $< -o $@

build/$(TARGET).elf: $(OBJ)
	$(CXX) $(LDFLAGS) -Wl,-Map,build/$(TARGET).map $^ $(LIBS) -o $@

build/$(TARGET).smdh: assets/icon.png Makefile | build
	smdhtool --create "Octet" "Nintendo 3DS + DSiWare" "Octet" $< $@

dist/$(TARGET).3dsx: build/$(TARGET).elf build/$(TARGET).smdh | dist
	3dsxtool $< $@ --smdh=build/$(TARGET).smdh

all: dist/$(TARGET).3dsx
build/Octet.bnr: assets/banner.png assets/jingle.wav | build
	$(BANNERTOOL) makebanner -i $< -a assets/jingle.wav -o $@

PACKAGE_INPUT := build/Octet.elf build/Octet.smdh build/Octet.bnr assets/octet.rsf Makefile
PACKAGE_FLAGS := -target t -elf build/Octet.elf -rsf assets/octet.rsf -DOCTET_ID=0xEC761 \
                 -icon build/Octet.smdh -banner build/Octet.bnr -exefslogo

dist/Octet.cia: $(PACKAGE_INPUT) | dist
	$(MAKEROM) -f cia -o $@ $(PACKAGE_FLAGS) -ver 2049

dist/Octet.3ds: $(PACKAGE_INPUT) | dist
	$(MAKEROM) -f cci -o $@ $(PACKAGE_FLAGS)

cia: dist/Octet.cia
3ds: dist/Octet.3ds
release: all cia 3ds
package: release tests
	$(PYTHON) tools/package.py

-include $(OBJ:.o=.d)
else
all package cia 3ds release:
	@echo "Installer devkitPro (3ds-dev) et définir DEVKITPRO." ; exit 1
endif

clean:
	$(RM) $(OBJ) $(OBJ:.o=.d) build/Octet.map build/Octet.elf build/Octet.smdh build/Octet.bnr \
		build/tests build/tests.exe build/preview build/preview.exe
