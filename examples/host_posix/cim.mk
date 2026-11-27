# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

HOST_POSIX_MKFILE_DIR := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))
HOST_POSIX_SELF_MAKE := @$(MAKE) --no-print-directory
HOST_POSIX_BUILD_DIR := $(DATAX_RT_FRAMEWORK_ROOT)/build/host-posix
HOST_POSIX_BIN := $(HOST_POSIX_BUILD_DIR)/app

.PHONY: host_posix host_posix-build host_posix-clean host_posix-run \
        host_posix-help

# Default target: build and run
host_posix: host_posix-run

# Show available targets for this example
host_posix-help:
	@echo "host_posix: native POSIX build for host development and testing"
	@echo "  Build directory: $(HOST_POSIX_BUILD_DIR)"
	@echo ""
	@echo "Targets:"
	@echo "  host_posix        - build and run (default)"
	@echo "  host_posix-build  - configure and build with plain CMake"
	@echo "  host_posix-run    - build and run the native application"
	@echo "  host_posix-clean  - remove this example's build directory"

host_posix-build:
	cmake -S "$(HOST_POSIX_MKFILE_DIR)" -B "$(HOST_POSIX_BUILD_DIR)"
	cmake --build "$(HOST_POSIX_BUILD_DIR)"

# Remove build directory for this example
host_posix-clean:
	@rm -rf "$(HOST_POSIX_BUILD_DIR)"

# Build and run the native application
host_posix-run:
	$(HOST_POSIX_SELF_MAKE) host_posix-build
	@if $(call HAS_BIN,$(HOST_POSIX_BIN)); then \
	  "$(HOST_POSIX_BIN)"; \
	else \
	  echo "Error: host_posix application not found at $(HOST_POSIX_BIN)" >&2; \
	  exit 1; \
	fi
