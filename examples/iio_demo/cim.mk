# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

IIO_DEMO_MKFILE_DIR := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))
IIO_DEMO_SELF_MAKE := @$(MAKE) --no-print-directory
IIO_DEMO_BUILD_DIR := $(DATAX_RT_FRAMEWORK_ROOT)/build/maxim-iio-demo
IIO_DEMO_BIN := $(IIO_DEMO_BUILD_DIR)/zephyr/zephyr.elf

.PHONY: iio_demo iio_demo-build iio_demo-pre-flash iio_demo-flash iio_demo-clean iio_demo-run \
        iio_demo-help

# Default target: build, prepare, and flash
iio_demo: iio_demo-run

# Show available targets for this example
iio_demo-help:
	@echo "iio_demo: IIO (Industrial I/O) interface demonstration on MAXIM max32690"
	@echo "  Build directory: $(IIO_DEMO_BUILD_DIR)"
	@echo ""
	@echo "Targets:"
	@echo "  iio_demo            - build, prepare, and flash (default)"
	@echo "  iio_demo-build      - configure and build with plain CMake"
	@echo "  iio_demo-pre-flash  - report that no board preparation is required"
	@echo "  iio_demo-flash      - flash the built application"
	@echo "  iio_demo-run        - build, prepare, and flash"
	@echo "  iio_demo-clean      - remove this example's build directory"

iio_demo-build:
	cmake -S "$(IIO_DEMO_MKFILE_DIR)" -B "$(IIO_DEMO_BUILD_DIR)"
	cmake --build "$(IIO_DEMO_BUILD_DIR)"

# Optional hardware preparation step
iio_demo-pre-flash:
	@echo "[iio_demo] APARD32690 requires no separate pre-flash step"

iio_demo-flash:
	@if ! $(call HAS_BIN,$(IIO_DEMO_BIN)); then \
	  echo "[iio_demo] Error: binary not found at $(IIO_DEMO_BIN); run 'make iio_demo-build' first" >&2; \
	  exit 1; \
	else \
	  echo "[iio_demo] Flashing device..."; \
	  cmake --build "$(IIO_DEMO_BUILD_DIR)" --target dxrt_flash; \
	fi

# Remove build directory for this example
iio_demo-clean:
	@rm -rf "$(IIO_DEMO_BUILD_DIR)"

# Build, prepare, and flash
iio_demo-run:
	$(IIO_DEMO_SELF_MAKE) iio_demo-build
	$(IIO_DEMO_SELF_MAKE) iio_demo-pre-flash
	$(IIO_DEMO_SELF_MAKE) iio_demo-flash
