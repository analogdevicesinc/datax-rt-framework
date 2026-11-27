# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

E8_M55_CHAIN_MKFILE_DIR := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))
E8_M55_CHAIN_SELF_MAKE := @$(MAKE) --no-print-directory
# cmake has no source-dir flag for --preset/--build --preset; cd so it finds CMakePresets.json.
E8_M55_CHAIN_CMAKE := cd "$(E8_M55_CHAIN_MKFILE_DIR)" && cmake

# All boards this example supports; used to loop when no single one is selected.
E8_M55_CHAIN_ALL_TARGETS := ensemble_e8_dk/ae822fa0e5597ls0/rtss_he ensemble_e8_dk/ae822fa0e5597ls0/rtss_hp

# Lazy (=): only evaluated when referenced, so an override meant for another example's cim.mk can't trigger $(error) at parse time.
E8_M55_CHAIN_PRESET = $(strip \
  $(if $(filter ensemble_e8_dk/ae822fa0e5597ls0/rtss_he,$(DXRT_TARGET)), \
    he-e8-m55-chain, \
  $(if $(filter ensemble_e8_dk/ae822fa0e5597ls0/rtss_hp,$(DXRT_TARGET)), \
    hp-e8-m55-chain, \
    $(error [e8_m55_chain] Unknown DXRT_TARGET '$(DXRT_TARGET)'; expected one of '$(E8_M55_CHAIN_ALL_TARGETS)'))))

E8_M55_CHAIN_HE_BIN := $(DATAX_RT_FRAMEWORK_ROOT)/build/he-e8-m55-chain/zephyr/zephyr.bin
E8_M55_CHAIN_HP_BIN := $(DATAX_RT_FRAMEWORK_ROOT)/build/hp-e8-m55-chain/zephyr/zephyr.bin
E8_M55_CHAIN_FLASH := $(DATAX_RT_FRAMEWORK_ROOT)/lib/target/alif/ae822fa0e5597ls0/ensemble_e8_dk/scripts/flash.sh

# Non-empty only if DXRT_TARGET was explicitly overridden
ifeq ($(origin DXRT_TARGET),command line)
E8_M55_CHAIN_TARGET_OVERRIDDEN := 1
else ifeq ($(origin DXRT_TARGET),environment)
E8_M55_CHAIN_TARGET_OVERRIDDEN := 1
else ifeq ($(origin DXRT_TARGET),environment override)
E8_M55_CHAIN_TARGET_OVERRIDDEN := 1
else
E8_M55_CHAIN_TARGET_OVERRIDDEN :=
endif

.PHONY: e8_m55_chain e8_m55_chain-build e8_m55_chain-pre-flash e8_m55_chain-flash e8_m55_chain-clean \
        e8_m55_chain-run e8_m55_chain-help

# Default target: build and flash all boards
e8_m55_chain: e8_m55_chain-run

# Show available targets for this example
e8_m55_chain-help:
	@echo "e8_m55_chain: sine on the RTSS-HE, gain and sink on the RTSS-HP (manager, IIO on UART4), over shared memory"
	@echo "  Boards:"
	@echo "    ensemble_e8_dk/ae822fa0e5597ls0/rtss_he  -> he-e8-m55-chain    (Cortex-M55)"
	@echo "    ensemble_e8_dk/ae822fa0e5597ls0/rtss_hp  -> hp-e8-m55-chain    (Cortex-M55, manager)"
	@echo "  Override DXRT_TARGET=<board> to build or clean just one board."
	@echo ""
	@echo "Targets:"
	@echo "  e8_m55_chain             - build and flash all boards (default)"
	@echo "  e8_m55_chain-build       - configure and build all boards, or just DXRT_TARGET if overridden"
	@echo "  e8_m55_chain-pre-flash   - nothing to prepare"
	@echo "  e8_m55_chain-flash       - flash every core in one TOC package, whatever DXRT_TARGET is"
	@echo "  e8_m55_chain-run         - build and flash"
	@echo "  e8_m55_chain-clean       - remove the build directories, or just DXRT_TARGET's if overridden"

# The SE boots every core from one TOC package and app-write-mram replaces the whole package, so
# flashing a single core would leave the others on the toolkit's stubs: always flash them all.
e8_m55_chain-pre-flash:
	@echo "[e8_m55_chain] Nothing to prepare"

e8_m55_chain-flash:
	@for b in "$(E8_M55_CHAIN_HE_BIN)" "$(E8_M55_CHAIN_HP_BIN)"; do \
	  $(call HAS_BIN,$$b) || { echo "[e8_m55_chain] Error: binary not found at $$b; run 'make e8_m55_chain-build' first" >&2; exit 1; }; \
	done
	"$(E8_M55_CHAIN_FLASH)" --he "$(E8_M55_CHAIN_HE_BIN)" --hp "$(E8_M55_CHAIN_HP_BIN)"

e8_m55_chain-run:
	$(E8_M55_CHAIN_SELF_MAKE) e8_m55_chain-build
	$(E8_M55_CHAIN_SELF_MAKE) e8_m55_chain-flash

# DXRT_TARGET override acts on one board; otherwise loop over all of them.
ifeq ($(E8_M55_CHAIN_TARGET_OVERRIDDEN),1)

# Configure and build using CMake preset
e8_m55_chain-build:
	$(E8_M55_CHAIN_CMAKE) --workflow --preset "$(E8_M55_CHAIN_PRESET)"

# Remove build directory for this example
e8_m55_chain-clean:
	@rm -rf "$(DATAX_RT_FRAMEWORK_ROOT)/build/$(E8_M55_CHAIN_PRESET)"

else

e8_m55_chain-build:
	@for t in $(E8_M55_CHAIN_ALL_TARGETS); do \
	  $(MAKE) --no-print-directory e8_m55_chain-build DXRT_TARGET="$$t" || exit 1; \
	done

e8_m55_chain-clean:
	@for t in $(E8_M55_CHAIN_ALL_TARGETS); do \
	  $(MAKE) --no-print-directory e8_m55_chain-clean DXRT_TARGET="$$t" || exit 1; \
	done

endif
