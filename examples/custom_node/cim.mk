# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

CUSTOM_NODE_MKFILE_DIR := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))
CUSTOM_NODE_BUILD_DIR := $(DATAX_RT_FRAMEWORK_ROOT)/build/custom-node

.PHONY: custom_node custom_node-build custom_node-run custom_node-clean custom_node-help

custom_node: custom_node-run

custom_node-help:
	@echo "custom_node: build and check a moving-average node on the host"
	@echo "  custom_node        - build and run (default)"
	@echo "  custom_node-build  - configure and build with plain CMake"
	@echo "  custom_node-run    - build and run the checked application"
	@echo "  custom_node-clean  - remove this example's build directory"
	@echo "  Tests: ctest --test-dir $(CUSTOM_NODE_BUILD_DIR) --output-on-failure"

custom_node-build:
	cmake -S "$(CUSTOM_NODE_MKFILE_DIR)" -B "$(CUSTOM_NODE_BUILD_DIR)"
	cmake --build "$(CUSTOM_NODE_BUILD_DIR)"

custom_node-run: custom_node-build
	"$(CUSTOM_NODE_BUILD_DIR)/app"

custom_node-clean:
	@rm -rf "$(CUSTOM_NODE_BUILD_DIR)"
