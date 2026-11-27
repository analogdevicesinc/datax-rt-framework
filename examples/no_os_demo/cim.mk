# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

NO_OS_DEMO_MKFILE_DIR := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))
NO_OS_DEMO_SELF_MAKE := @$(MAKE) --no-print-directory
NO_OS_DEMO_BUILD_DIR := $(DATAX_RT_FRAMEWORK_ROOT)/build/no-os-demo
NO_OS_DEMO_BIN := $(NO_OS_DEMO_BUILD_DIR)/no_os_demo.elf

.PHONY: no_os_demo no_os_demo-build no_os_demo-pre-flash no_os_demo-flash no_os_demo-clean no_os_demo-run \
        no_os_demo-help

# Default target: build, prepare, and flash
no_os_demo: no_os_demo-run

# Show available targets for this example
no_os_demo-help:
	@echo "no_os_demo: bare-metal no-OS demonstration on MAXIM max32690"
	@echo "  Build directory: $(NO_OS_DEMO_BUILD_DIR)"
	@echo ""
	@echo "Targets:"
	@echo "  no_os_demo            - build, prepare, and flash (default)"
	@echo "  no_os_demo-build      - configure and build with plain CMake"
	@echo "  no_os_demo-pre-flash  - report that no board preparation is required"
	@echo "  no_os_demo-flash      - flash the built application"
	@echo "  no_os_demo-run        - build, prepare, and flash"
	@echo "  no_os_demo-clean      - remove this example's build directory"

no_os_demo-build:
	cmake -S "$(NO_OS_DEMO_MKFILE_DIR)" -B "$(NO_OS_DEMO_BUILD_DIR)"
	cmake --build "$(NO_OS_DEMO_BUILD_DIR)"

# Optional hardware preparation step
no_os_demo-pre-flash:
	@echo "[no_os_demo] APARD32690 requires no separate pre-flash step"

no_os_demo-flash:
	@if ! $(call HAS_BIN,$(NO_OS_DEMO_BIN)); then \
	  echo "[no_os_demo] Error: binary not found at $(NO_OS_DEMO_BIN); run 'make no_os_demo-build' first" >&2; \
	  exit 1; \
	else \
	  echo "[no_os_demo] Flashing device..."; \
	  cmake --build "$(NO_OS_DEMO_BUILD_DIR)" --target dxrt_flash; \
	fi

# Remove build directory for this example
no_os_demo-clean:
	@rm -rf "$(NO_OS_DEMO_BUILD_DIR)"

# Build, prepare, and flash
no_os_demo-run:
	$(NO_OS_DEMO_SELF_MAKE) no_os_demo-build
	$(NO_OS_DEMO_SELF_MAKE) no_os_demo-pre-flash
	$(NO_OS_DEMO_SELF_MAKE) no_os_demo-flash
