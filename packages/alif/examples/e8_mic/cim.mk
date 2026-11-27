# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

E8_MIC_MKFILE_DIR := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))
E8_MIC_SELF_MAKE := @$(MAKE) --no-print-directory
E8_MIC_BUILD_DIR := $(DATAX_RT_FRAMEWORK_ROOT)/build/hp-e8-mic
E8_MIC_HP_BIN := $(E8_MIC_BUILD_DIR)/zephyr/zephyr.bin

.PHONY: e8_mic e8_mic-build e8_mic-pre-flash e8_mic-flash \
        e8_mic-clean e8_mic-run e8_mic-help

# Default target: build and flash
e8_mic: e8_mic-run

# Show available targets for this example
e8_mic-help:
	@echo "e8_mic: the DevKit's onboard PDM microphones -> level sink on the RTSS-HP (IIO on UART4)"
	@echo "  Boards:"
	@echo "    ensemble_e8_dk/ae822fa0e5597ls0/rtss_hp  -> hp-e8-mic    (Cortex-M55, manager)"
	@echo ""
	@echo "Targets:"
	@echo "  e8_mic             - build and flash (default)"
	@echo "  e8_mic-build       - configure and build with plain CMake"
	@echo "  e8_mic-pre-flash   - nothing to prepare"
	@echo "  e8_mic-flash       - flash the HP (the A32 and HE boot the toolkit's stubs)"
	@echo "  e8_mic-run         - build and flash"
	@echo "  e8_mic-clean       - remove the build directory"

e8_mic-pre-flash:
	@echo "[e8_mic] Nothing to prepare"

e8_mic-build:
	cmake -S "$(E8_MIC_MKFILE_DIR)" -B "$(E8_MIC_BUILD_DIR)"
	cmake --build "$(E8_MIC_BUILD_DIR)"

e8_mic-flash:
	@$(call HAS_BIN,$(E8_MIC_HP_BIN)) || { echo "[e8_mic] Error: binary not found at $(E8_MIC_HP_BIN); run 'make e8_mic-build' first" >&2; exit 1; }
	cmake --build "$(E8_MIC_BUILD_DIR)" --target dxrt_flash

e8_mic-run:
	$(E8_MIC_SELF_MAKE) e8_mic-build
	$(E8_MIC_SELF_MAKE) e8_mic-flash

e8_mic-clean:
	@rm -rf "$(E8_MIC_BUILD_DIR)"
