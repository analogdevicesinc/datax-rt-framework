# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

CONV1D_NODE_MKFILE_DIR := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))
CONV1D_NODE_SELF_MAKE := @$(MAKE) --no-print-directory
CONV1D_NODE_BUILD_DIR := $(DATAX_RT_FRAMEWORK_ROOT)/build/conv1d-node
CONV1D_NODE_BIN := $(CONV1D_NODE_BUILD_DIR)/app

.PHONY: conv1d_node conv1d_node-build conv1d_node-clean conv1d_node-run conv1d_node-help

conv1d_node: conv1d_node-run

conv1d_node-help:
	@echo "conv1d_node: generated Conv1D algorithm in an ExternalNode"
	@echo "  Build directory: $(CONV1D_NODE_BUILD_DIR)"
	@echo ""
	@echo "Targets:"
	@echo "  conv1d_node        - build and run (default)"
	@echo "  conv1d_node-build  - configure and build with plain CMake"
	@echo "  conv1d_node-run    - build and run the native application"
	@echo "  conv1d_node-clean  - remove this example's build directory"

conv1d_node-build:
	cmake -S "$(CONV1D_NODE_MKFILE_DIR)" -B "$(CONV1D_NODE_BUILD_DIR)"
	cmake --build "$(CONV1D_NODE_BUILD_DIR)"

conv1d_node-clean:
	@rm -rf "$(CONV1D_NODE_BUILD_DIR)"

conv1d_node-run:
	$(CONV1D_NODE_SELF_MAKE) conv1d_node-build
	@if $(call HAS_BIN,$(CONV1D_NODE_BIN)); then \
	  "$(CONV1D_NODE_BIN)"; \
	else \
	  echo "Error: conv1d_node application not found at $(CONV1D_NODE_BIN)" >&2; \
	  exit 1; \
	fi
