# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

E8_LINUX_CHAIN_MKFILE_DIR := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))
E8_LINUX_CHAIN_SELF_MAKE := @$(MAKE) --no-print-directory
# cmake has no source-dir flag for --preset/--build --preset; cd so it finds CMakePresets.json.
E8_LINUX_CHAIN_CMAKE := cd "$(E8_LINUX_CHAIN_MKFILE_DIR)" && cmake

# All boards this example supports; used to loop when no single one is selected.
E8_LINUX_CHAIN_ALL_TARGETS := ensemble_e8_dk/ae822fa0e5597ls0/rtss_he ensemble_e8_dk/ae822fa0e5597ls0/rtss_hp \
                              ensemble_e8_dk/ae822fa0e5597ls0/apss host

# Lazy (=): only evaluated when referenced, so an override meant for another example's cim.mk can't trigger $(error) at parse time.
E8_LINUX_CHAIN_PRESET = $(strip \
  $(if $(filter ensemble_e8_dk/ae822fa0e5597ls0/rtss_he,$(DXRT_TARGET)), \
    he-e8-linux-chain, \
  $(if $(filter ensemble_e8_dk/ae822fa0e5597ls0/rtss_hp,$(DXRT_TARGET)), \
    hp-e8-linux-chain, \
  $(if $(filter ensemble_e8_dk/ae822fa0e5597ls0/apss,$(DXRT_TARGET)), \
    a32-e8-linux-chain, \
  $(if $(filter host,$(DXRT_TARGET)), \
    pc-e8-linux-chain, \
    $(error [e8_linux_chain] Unknown DXRT_TARGET '$(DXRT_TARGET)'; expected one of '$(E8_LINUX_CHAIN_ALL_TARGETS)'))))))

E8_LINUX_CHAIN_BUILD := $(DATAX_RT_FRAMEWORK_ROOT)/build
E8_LINUX_CHAIN_HE_BIN := $(E8_LINUX_CHAIN_BUILD)/he-e8-linux-chain/zephyr/zephyr.bin
E8_LINUX_CHAIN_HP_BIN := $(E8_LINUX_CHAIN_BUILD)/hp-e8-linux-chain/zephyr/zephyr.bin
E8_LINUX_CHAIN_A32_BIN := $(E8_LINUX_CHAIN_BUILD)/a32-e8-linux-chain/app
E8_LINUX_CHAIN_PC_BIN := $(E8_LINUX_CHAIN_BUILD)/pc-e8-linux-chain/app
E8_LINUX_CHAIN_BOARD := $(DATAX_RT_FRAMEWORK_ROOT)/lib/target/alif/ae822fa0e5597ls0/ensemble_e8_dk
# $(ALIF_APSS_IMAGES), from sdk.yml, holds Alif's prebuilt-images/DevKit from the APSS-v2.3.0
# release: the BASE kernel (USB gadget) and devicetree, the TINY rootfs (BASE's doesn't fit next to
# the M55 images)
E8_LINUX_CHAIN_IMAGES := $(E8_LINUX_CHAIN_BUILD)/e8-linux-chain-images
# The A32's USB serial gadget, second port (ttyGS1)
E8_LINUX_CHAIN_PC_TTY ?= /dev/serial/by-id/usb-Linux_*_Gadget_Serial_v2.4-if02

# Non-empty only if DXRT_TARGET was explicitly overridden
ifeq ($(origin DXRT_TARGET),command line)
E8_LINUX_CHAIN_TARGET_OVERRIDDEN := 1
else ifeq ($(origin DXRT_TARGET),environment)
E8_LINUX_CHAIN_TARGET_OVERRIDDEN := 1
else ifeq ($(origin DXRT_TARGET),environment override)
E8_LINUX_CHAIN_TARGET_OVERRIDDEN := 1
else
E8_LINUX_CHAIN_TARGET_OVERRIDDEN :=
endif

.PHONY: e8_linux_chain e8_linux_chain-build e8_linux_chain-images e8_linux_chain-pre-flash \
        e8_linux_chain-flash e8_linux_chain-clean e8_linux_chain-run e8_linux_chain-pc \
        e8_linux_chain-help

# Default target: build and flash all boards, then run the PC host
e8_linux_chain: e8_linux_chain-run

# Show available targets for this example
e8_linux_chain-help:
	@echo "e8_linux_chain: sine on the RTSS-HE -> gain on the RTSS-HP (manager, IIO on UART4) -> gain on"
	@echo "the APSS (Linux) -> sink on a PC on the MCU USB (J2)"
	@echo "  Boards:"
	@echo "    ensemble_e8_dk/ae822fa0e5597ls0/rtss_he  -> he-e8-linux-chain   (Cortex-M55)"
	@echo "    ensemble_e8_dk/ae822fa0e5597ls0/rtss_hp  -> hp-e8-linux-chain   (Cortex-M55, manager)"
	@echo "    ensemble_e8_dk/ae822fa0e5597ls0/apss     -> a32-e8-linux-chain  (Cortex-A32 Linux, needs"
	@echo "                                                ALIF_APSS_SYSROOT)"
	@echo "    host                                     -> pc-e8-linux-chain   (the PC)"
	@echo "  Override DXRT_TARGET=<board> to build or clean just one board."
	@echo ""
	@echo "Targets:"
	@echo "  e8_linux_chain             - build, flash and run the PC host (default)"
	@echo "  e8_linux_chain-build       - configure and build all boards, or just DXRT_TARGET if overridden"
	@echo "  e8_linux_chain-images      - the Linux devicetree and rootfs (with the A32 program), from"
	@echo "                               ALIF_APSS_IMAGES (Alif's prebuilt-images/DevKit)"
	@echo "  e8_linux_chain-pre-flash   - nothing to prepare"
	@echo "  e8_linux_chain-flash       - flash Linux, the HE and the HP in one TOC package, whatever DXRT_TARGET is"
	@echo "  e8_linux_chain-run         - build, flash and run the PC host"
	@echo "  e8_linux_chain-pc          - reboot the board over J-Link and run the PC host on the gadget's"
	@echo "                               second port (E8_LINUX_CHAIN_PC_TTY)"
	@echo "  e8_linux_chain-clean       - remove the build directories, or just DXRT_TARGET's if overridden"

e8_linux_chain-images:
	@$(call HAS_BIN,$(E8_LINUX_CHAIN_A32_BIN)) || { echo "[e8_linux_chain] Error: binary not found at $(E8_LINUX_CHAIN_A32_BIN); run 'make e8_linux_chain-build' first" >&2; exit 1; }
	@[ -d "$(ALIF_APSS_IMAGES)/BASE_IMAGES" ] || { echo "[e8_linux_chain] Error: set ALIF_APSS_IMAGES to Alif's prebuilt-images/DevKit" >&2; exit 1; }
	@mkdir -p "$(E8_LINUX_CHAIN_IMAGES)"
	"$(E8_LINUX_CHAIN_BOARD)/linux/mkdtb.sh" "$(ALIF_APSS_IMAGES)/BASE_IMAGES/devkit-e8.dtb" \
	  "$(E8_LINUX_CHAIN_IMAGES)/devkit-e8.dtb"
	cp "$(E8_LINUX_CHAIN_A32_BIN)" "$(E8_LINUX_CHAIN_IMAGES)/e8-linux-chain"
	"$(E8_LINUX_CHAIN_BOARD)/linux/mkrootfs.sh" \
	  "$(ALIF_APSS_IMAGES)/TINY_IMAGES/alif-tiny-image-devkit-e8.rootfs.cramfs-xip" \
	  "$(E8_LINUX_CHAIN_IMAGES)/rootfs.cramfs-xip" "$(E8_LINUX_CHAIN_IMAGES)/e8-linux-chain"

# The SE boots every core from one TOC package and app-write-mram replaces the whole package, so
# flashing a single core would leave the others on the toolkit's stubs: always flash them all.
e8_linux_chain-pre-flash:
	@echo "[e8_linux_chain] Nothing to prepare"

e8_linux_chain-flash: e8_linux_chain-images
	@for b in "$(E8_LINUX_CHAIN_HE_BIN)" "$(E8_LINUX_CHAIN_HP_BIN)"; do \
	  $(call HAS_BIN,$$b) || { echo "[e8_linux_chain] Error: binary not found at $$b; run 'make e8_linux_chain-build' first" >&2; exit 1; }; \
	done
	"$(E8_LINUX_CHAIN_BOARD)/scripts/flash.sh" --bl32 "$(ALIF_APSS_IMAGES)/BASE_IMAGES/bl32.bin" \
	  --kernel "$(ALIF_APSS_IMAGES)/BASE_IMAGES/xipImage" \
	  --dtb "$(E8_LINUX_CHAIN_IMAGES)/devkit-e8.dtb" --rootfs "$(E8_LINUX_CHAIN_IMAGES)/rootfs.cramfs-xip" \
	  --he "$(E8_LINUX_CHAIN_HE_BIN)" --hp "$(E8_LINUX_CHAIN_HP_BIN)"

e8_linux_chain-run:
	$(E8_LINUX_CHAIN_SELF_MAKE) e8_linux_chain-build
	$(E8_LINUX_CHAIN_SELF_MAKE) e8_linux_chain-flash
	$(E8_LINUX_CHAIN_SELF_MAKE) e8_linux_chain-pc

# The hosts take the PC once per boot (a restarted PC would need the manager to LOAD it again), so
# every PC run starts from a reboot (reset.sh), then waits for the gadget to go and come back.
e8_linux_chain-pc:
	@$(call HAS_BIN,$(E8_LINUX_CHAIN_PC_BIN)) || { echo "[e8_linux_chain] Error: binary not found at $(E8_LINUX_CHAIN_PC_BIN); run 'make e8_linux_chain-build DXRT_TARGET=host' first" >&2; exit 1; }
	@"$(E8_LINUX_CHAIN_BOARD)/scripts/reset.sh" || { echo "[e8_linux_chain] Error: J-Link reset failed" >&2; exit 1; }
	@tty() { for t in $(E8_LINUX_CHAIN_PC_TTY); do [ -e "$$t" ] && echo "$$t"; done | head -1; }; \
	for i in $$(seq 100); do [ -z "$$(tty)" ] && break; sleep 0.1; done; \
	for i in $$(seq 600); do [ -n "$$(tty)" ] && break; sleep 0.1; done; \
	t=$$(tty); [ -n "$$t" ] || { echo "[e8_linux_chain] Error: no $(E8_LINUX_CHAIN_PC_TTY) after the reboot" >&2; exit 1; }; \
	exec "$(E8_LINUX_CHAIN_PC_BIN)" "$$t"

# DXRT_TARGET override acts on one board; otherwise loop over all of them.
ifeq ($(E8_LINUX_CHAIN_TARGET_OVERRIDDEN),1)

# Configure and build using CMake preset
e8_linux_chain-build:
	$(E8_LINUX_CHAIN_CMAKE) --workflow --preset "$(E8_LINUX_CHAIN_PRESET)"

# Remove build directory for this example
e8_linux_chain-clean:
	@rm -rf "$(E8_LINUX_CHAIN_BUILD)/$(E8_LINUX_CHAIN_PRESET)"

else

e8_linux_chain-build:
	@for t in $(E8_LINUX_CHAIN_ALL_TARGETS); do \
	  $(MAKE) --no-print-directory e8_linux_chain-build DXRT_TARGET="$$t" || exit 1; \
	done

e8_linux_chain-clean:
	@for t in $(E8_LINUX_CHAIN_ALL_TARGETS); do \
	  $(MAKE) --no-print-directory e8_linux_chain-clean DXRT_TARGET="$$t" || exit 1; \
	done
	@rm -rf "$(E8_LINUX_CHAIN_IMAGES)"

endif
