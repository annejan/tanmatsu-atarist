# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
#
# The app on the PC: main/'s own files, the engine and the port kit's menu.
#   make -j2                 build/atarist-host and build/test_disks
#   make test                the tests of the zip reader, the disks, the badge's picture code,
#                          the STE's picture registers, the sound's pace and the keyboard
#   make emutos              the first start: an empty card and EmuTOS (tools/get-emutos.sh gets it)
#   make run CARD=<folder> SCRIPT=scripts/x.txt SHOTS=<folder>
# The BSP's and hid-host's headers come from a badge build's
# managed_components (run "make build DEVICE=tanmatsu" once), or MANAGED=.

ROOT    := ..
ST      := $(ROOT)/external/esp32ste/components/atari_st
EMU     := $(ROOT)/external/esp32emu/components
KIT     := $(ROOT)/port-kit/components
MANAGED ?= $(ROOT)/managed_components
BUILD   ?= build

# The 68000 as the badge has it (sdkconfigs/general)
ENGINE  := -DM68K_PREFETCH -DM68K_BUS_SLOTS -DM68K_DIVIDE_TIMING -DM68K_FAULT_ADDRESS -DEMUDBG_OFF
FRAME   := $(ROOT)/frame
INC     := -I$(ROOT)/main -I$(FRAME) -I$(ST)/include -I$(KIT)/tpk_menu/include -I$(KIT)/tpk_menu/src -I$(KIT)/tpk_menu/test/stubs \
           -I$(KIT)/tpk_badge_hid/include -I$(MANAGED)/badgeteam__badge-bsp -I$(MANAGED)/badgeteam__hid-host/include
ENG_INC := -I$(ST)/include -I$(ST) -I$(EMU)/musashi -I$(EMU)/musashi/musashi -I$(EMU)/musashi/generated \
           -I$(EMU)/emudbg/include -I$(EMU)/diskspace/include -I$(EMU)/z8530/include -I$(EMU)/am7990/include
SAN     ?=
# (SoftFloat is not built: main/machine.c has the wrapped functions. A link
# that fails for a floatx80 function says that something still needs it.)
CFLAGS  := -O2 -g -MMD -ffunction-sections -fdata-sections $(SAN)
WARN    := -Wall -Wextra -Werror

APP     := app.c control.c machine.c settings.c stmenu.c
FRM     := disks.c drives.c gamemenu.c padmouse.c safefile.c script.c settingsfile.c toast.c zip.c host.c
MENU    := tpk_menu.c tpk_menu_draw.c tpk_menu_font.c
ENG     := $(filter-out tt%.c falcon%.c,$(notdir $(wildcard $(ST)/*.c)))
OBJ     := $(APP:%.c=$(BUILD)/app/%.o) $(FRM:%.c=$(BUILD)/frame/%.o) $(MENU:%.c=$(BUILD)/menu/%.o) $(ENG:%.c=$(BUILD)/st/%.o) \
           $(BUILD)/m68k/m68kcpu.o $(BUILD)/m68k/m68kops.o $(BUILD)/m68k/m68kdasm.o $(BUILD)/m68k/m68k_dbg.o \
           $(BUILD)/chips/fat.o $(BUILD)/chips/z8530.o $(BUILD)/chips/am7990.o

all: $(BUILD)/atarist-host $(BUILD)/test_disks

WRAP    := -Wl,--gc-sections,--wrap=m68040_fpu_op0,--wrap=m68040_fpu_op1,--wrap=acia_write
$(BUILD)/atarist-host: $(OBJ)
	$(CC) $(CFLAGS) $(WRAP) $^ -lm -o $@
# The same app, and it logs each byte from and to the keyboard processor
$(BUILD)/atarist-ikbdlog: $(OBJ) ikbdlog.c
	$(CC) $(CFLAGS) $(WARN) $(WRAP) $^ -lm -o $@
$(BUILD)/test_disks: $(FRAME)/test_disks.c $(FRAME)/zip.c $(FRAME)/disks.c $(FRAME)/zip.h $(FRAME)/disks.h
	@mkdir -p $(BUILD)
	$(CC) -O1 -g $(WARN) -fsanitize=address,undefined -I$(ROOT)/main -I$(FRAME) $(filter %.c,$^) -o $@

$(BUILD)/frame/%.o: $(FRAME)/%.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $(WARN) $(INC) -c $< -o $@
$(BUILD)/app/%.o: $(ROOT)/main/%.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $(WARN) $(INC) -c $< -o $@
$(BUILD)/menu/%.o: $(KIT)/tpk_menu/src/%.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $(INC) -c $< -o $@
# Copies of the engine's files with our changes, as main/CMakeLists.txt makes them
PATCHED := $(patsubst $(ROOT)/patches/esp32ste-%.patch,%,$(wildcard $(ROOT)/patches/esp32ste-*.patch))
$(PATCHED:%=$(BUILD)/engine/%.c): $(BUILD)/engine/%.c: $(ST)/%.c $(ROOT)/patches/esp32ste-%.patch
	@mkdir -p $(@D)
	patch --quiet --fuzz=0 --no-backup-if-mismatch -o $@ $^
$(PATCHED:%=$(BUILD)/st/%.o): $(BUILD)/st/%.o: $(BUILD)/engine/%.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -w $(ENGINE) $(ENG_INC) -c $< -o $@
$(BUILD)/st/%.o: $(ST)/%.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -w $(ENGINE) $(ENG_INC) -c $< -o $@
$(BUILD)/m68k/%.o: $(EMU)/musashi/musashi/%.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -w $(ENGINE) $(ENG_INC) -c $< -o $@
$(BUILD)/m68k/m68kops.o: $(EMU)/musashi/generated/m68kops.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -w $(ENGINE) $(ENG_INC) -c $< -o $@
$(BUILD)/m68k/m68k_dbg.o: $(EMU)/musashi/m68k_dbg.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -w $(ENGINE) $(ENG_INC) -c $< -o $@
$(BUILD)/chips/%.o: $(EMU)/diskspace/%.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -w $(ENG_INC) -c $< -o $@
$(BUILD)/chips/%.o: $(EMU)/z8530/%.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -w $(ENG_INC) -c $< -o $@
$(BUILD)/chips/%.o: $(EMU)/am7990/%.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -w $(ENG_INC) -c $< -o $@

# frame/badge.c itself, in front of a display that checks the pictures
BADGE_INC := -I$(FRAME)/test_stubs $(INC) $(foreach c,audio audio_ring crashlog display heartbeat sdlog,-I$(KIT)/tpk_$(c)/include)
$(BUILD)/test_badge: $(FRAME)/test_badge.c $(FRAME)/badge.c $(wildcard $(FRAME)/test_stubs/*.h $(FRAME)/test_stubs/*/*.h)
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $(WARN) $(BADGE_INC) $< -Wl,--gc-sections -o $@

# The engine's video.c by itself, line by line and cycle by cycle
$(BUILD)/test_video: test_video.c $(BUILD)/engine/video.c
	$(CC) $(CFLAGS) $(ENGINE) -I$(BUILD)/engine $(ENG_INC) $< -Wl,--gc-sections -o $@

# The sound's pace, with a model of a machine that is too slow
$(BUILD)/test_soundpace: $(FRAME)/test_soundpace.c $(FRAME)/soundpace.h
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $(WARN) $< -o $@

# Taps on the gamepad while the app does not look
$(BUILD)/test_padqueue: $(FRAME)/test_padqueue.c $(FRAME)/padqueue.h
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $(WARN) $(BADGE_INC) $< -o $@

test: $(BUILD)/test_padqueue $(BUILD)/test_disks $(BUILD)/test_badge $(BUILD)/test_soundpace $(BUILD)/test_video $(BUILD)/atarist-ikbdlog
	$(BUILD)/test_padqueue
	$(BUILD)/test_soundpace
	$(BUILD)/test_video
	python3 -I test_keyboard.py $(BUILD)/atarist-ikbdlog $(BUILD)/keyboard
	$(BUILD)/test_badge
	python3 -I $(FRAME)/test_disks.py $(BUILD)/test_disks

# The first start with an empty card and the free TOS of tools/get-emutos.sh
EMUTOS  ?= $(ROOT)/dist/emutos
emutos: $(BUILD)/atarist-host
	for s in keys pad mouse; do \
	    c=$(BUILD)/emutos/$$s; rm -rf $$c; \
	    mkdir -p $$c/card/apps/com.annejan.atarist $$c/shots && \
	    cp $(EMUTOS)/*.img $(EMUTOS)/*.txt $$c/card/apps/com.annejan.atarist && \
	    $(BUILD)/atarist-host $$c/card scripts/emutos-$$s.txt $$c/shots > $$c/log.txt && \
	    grep -q "the player left" $$c/log.txt && echo "emutos, $$s: ok" || exit 1; \
	done

run: $(BUILD)/atarist-host
	$(BUILD)/atarist-host $(CARD) $(SCRIPT) $(SHOTS)

clean:
	rm -rf $(BUILD)

-include $(shell find $(BUILD) -name '*.d' 2>/dev/null)
.PHONY: all test emutos run clean
