# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

EXTERNAL_ALGORITHM_MKFILE_DIR := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))
EXTERNAL_ALGORITHM_SELF_MAKE := @$(MAKE) --no-print-directory
EXTERNAL_ALGORITHM_BUILD_DIR := $(DATAX_RT_FRAMEWORK_ROOT)/build/external-algorithm
EXTERNAL_ALGORITHM_BIN := $(EXTERNAL_ALGORITHM_BUILD_DIR)/app

.PHONY: external_algorithm external_algorithm-build external_algorithm-clean external_algorithm-run external_algorithm-help

external_algorithm: external_algorithm-run

external_algorithm-help:
	@echo "external_algorithm: C gain algorithm wrapped in a module with an ExternalNode"
	@echo "  Build directory: $(EXTERNAL_ALGORITHM_BUILD_DIR)"
	@echo ""
	@echo "Targets:"
	@echo "  external_algorithm        - build and run (default)"
	@echo "  external_algorithm-build  - configure and build with plain CMake"
	@echo "  external_algorithm-run    - build and run the native application"
	@echo "  external_algorithm-clean  - remove this example's build directory"

external_algorithm-build:
	cmake -S "$(EXTERNAL_ALGORITHM_MKFILE_DIR)" -B "$(EXTERNAL_ALGORITHM_BUILD_DIR)"
	cmake --build "$(EXTERNAL_ALGORITHM_BUILD_DIR)"

external_algorithm-clean:
	@rm -rf "$(EXTERNAL_ALGORITHM_BUILD_DIR)"

external_algorithm-run:
	$(EXTERNAL_ALGORITHM_SELF_MAKE) external_algorithm-build
	@if $(call HAS_BIN,$(EXTERNAL_ALGORITHM_BIN)); then \
	  "$(EXTERNAL_ALGORITHM_BIN)"; \
	else \
	  echo "Error: external_algorithm application not found at $(EXTERNAL_ALGORITHM_BIN)" >&2; \
	  exit 1; \
	fi
