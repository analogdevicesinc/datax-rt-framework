# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

E8_CAMERA_MKFILE_DIR := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))
E8_CAMERA_SELF_MAKE := @$(MAKE) --no-print-directory
E8_CAMERA_BUILD_DIR := $(DATAX_RT_FRAMEWORK_ROOT)/build/hp-e8-camera
E8_CAMERA_HP_BIN := $(E8_CAMERA_BUILD_DIR)/zephyr/zephyr.bin
E8_CAMERA_FLASH := $(DATAX_RT_FRAMEWORK_ROOT)/lib/target/alif/ae822fa0e5597ls0/ensemble_e8_dk/scripts/flash.sh
# The person detector, read in place from MRAM: <file>@<address> lines from alif_ethos_models()
E8_CAMERA_HP_XIP := $(E8_CAMERA_BUILD_DIR)/ethos/xip_images.txt

.PHONY: e8_camera e8_camera-build e8_camera-pre-flash e8_camera-flash e8_camera-clean \
        e8_camera-run e8_camera-help

e8_camera: e8_camera-run

e8_camera-help:
	@echo "e8_camera: the OV5675 camera module on J16 + person detection on the RTSS-HP's"
	@echo "           Ethos-U55; RGB preview frames and detections streamed over UDP"
	@echo "  Boards:"
	@echo "    ensemble_e8_dk/ae822fa0e5597ls0/rtss_hp  -> hp-e8-camera    (Cortex-M55)"
	@echo ""
	@echo "Targets:"
	@echo "  e8_camera             - build and flash (default)"
	@echo "  e8_camera-build       - configure and build with plain CMake"
	@echo "  e8_camera-pre-flash   - nothing to prepare"
	@echo "  e8_camera-flash       - flash the HP and the model (MRAM); the other cores boot the toolkit's stubs"
	@echo "  e8_camera-run         - build and flash"
	@echo "  e8_camera-clean       - remove the build directory"

e8_camera-pre-flash:
	@echo "[e8_camera] Nothing to prepare"

e8_camera-build:
	cmake -S "$(E8_CAMERA_MKFILE_DIR)" -B "$(E8_CAMERA_BUILD_DIR)"
	cmake --build "$(E8_CAMERA_BUILD_DIR)"

# dxrt_flash writes only the image; the model goes in the same TOC package, so call flash.sh
e8_camera-flash:
	@for b in "$(E8_CAMERA_HP_BIN)" "$(E8_CAMERA_HP_XIP)"; do \
	  $(call HAS_BIN,$$b) || { echo "[e8_camera] Error: binary not found at $$b; run 'make e8_camera-build' first" >&2; exit 1; }; \
	done
	"$(E8_CAMERA_FLASH)" --hp "$(E8_CAMERA_HP_BIN)" $$(sed 's/^/--xip /' "$(E8_CAMERA_HP_XIP)")

e8_camera-run:
	$(E8_CAMERA_SELF_MAKE) e8_camera-build
	$(E8_CAMERA_SELF_MAKE) e8_camera-flash

e8_camera-clean:
	@rm -rf "$(E8_CAMERA_BUILD_DIR)"
