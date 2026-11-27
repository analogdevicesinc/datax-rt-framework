# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

################################################################################
# Workspace activation
#
# Build commands need the environment from `source dxrt-setup.sh`, which also supplies the
# package roots read below. Setup and help goals run before the workspace is provisioned or
# activated, so they are exempt. realpath tolerates a workspace reached through a symlink.
################################################################################
DXRT_SDK_UNACTIVATED_GOALS := sdk-envsetup install-% sdk-help %-help datax-rt-framework-west-% \
    datax-rt-framework-zephyr-pip-deps
DXRT_SDK_ACTIVATED := $(if $(filter $(realpath $(WORKSPACE)),\
    $(realpath $(DATAX_RT_FRAMEWORK_WORKSPACE))),yes)
ifneq ($(DXRT_SDK_ACTIVATED),yes)
ifneq ($(filter-out $(DXRT_SDK_UNACTIVATED_GOALS),$(or $(MAKECMDGOALS),all)),)
$(error Workspace $(WORKSPACE) is not activated in this shell. \
    Run: source $(WORKSPACE)/dxrt-setup.sh)
endif
endif

################################################################################
# Examples and packages
#
# Framework examples (examples/*) and workspace apps (apps/*) are always part of the SDK build.
# Explicit DATAX_RT_PACKAGE_PATH roots expose package examples to the workspace.
# Examples select their own build dependencies through DXRT_REQUIRED_PACKAGE_IDS.
################################################################################
dxrt_empty :=
dxrt_space := $(dxrt_empty) $(dxrt_empty)
DXRT_SDK_PACKAGE_DIRS := $(sort $(subst :,$(dxrt_space),$(DATAX_RT_PACKAGE_PATH)))
$(foreach dir,$(DXRT_SDK_PACKAGE_DIRS),$(if $(wildcard $(dir)/dxrt-package.yaml \
    $(dir)/targets/. $(dir)/modules/CMakeLists.txt),,\
    $(error DATAX_RT_PACKAGE_PATH entry '$(dir)' is not a package root)))

# The framework checkout is linked or cloned into the workspace after `cim init`.
ifeq ($(wildcard $(DATAX_RT_FRAMEWORK_DIR)),)
$(warning Framework checkout not found at $(DATAX_RT_FRAMEWORK_DIR). To build your own checkout, \
    link it: ln -s /path/to/datax-rt-framework $(DATAX_RT_FRAMEWORK_DIR))
endif

# The example directories whose cim.mk files are included, in the order they are listed.
# The external-package tutorial container is excluded; its nested package is
# enabled explicitly through DATAX_RT_PACKAGE_PATH, not as a framework example.
DXRT_SDK_FRAMEWORK_EXAMPLE_DIRS := $(filter-out %/external_package/,$(wildcard \
    $(DATAX_RT_FRAMEWORK_DIR)/examples/*/))
DXRT_SDK_EXAMPLE_DIRS := $(sort $(DXRT_SDK_FRAMEWORK_EXAMPLE_DIRS) $(wildcard apps/*/)) \
    $(foreach dir,$(DXRT_SDK_PACKAGE_DIRS),$(sort $(wildcard $(dir)/examples/*/)))
DXRT_SDK_EXAMPLE_DIRS := $(patsubst %/,%,$(DXRT_SDK_EXAMPLE_DIRS))
DXRT_SDK_EXAMPLES := $(notdir $(DXRT_SDK_EXAMPLE_DIRS))

include $(wildcard $(addsuffix /cim.mk,$(DXRT_SDK_PACKAGE_DIRS)))
include $(wildcard $(addsuffix /cim.mk,$(DXRT_SDK_EXAMPLE_DIRS)))

.PHONY: sdk-run datax-rt-framework-build datax-rt-framework-clean datax-rt-framework-test \
        datax-rt-framework-flash datax-rt-framework-run datax-rt-framework-help \
        datax-rt-framework-west-config datax-rt-framework-west-sync \
        datax-rt-framework-zephyr-pip-deps

# DXRT_TARGET is deliberately not defaulted here: build-wide recipes such as sdk-build,
# sdk-clean and sdk-help run without a target. An example that needs one fails when its recipe
# uses it (see examples/*/cim.mk).

# Shared helpers for examples' cim.mk files.

# Usage: $(call HAS_CMAKE_TARGET,<cmake-invocation>,<preset>,<target-name>)
HAS_CMAKE_TARGET = $(1) --build --preset "$(2)" --target help 2>/dev/null | grep -qw $(3)
# Usage: $(call HAS_BIN,<path>)
HAS_BIN = [ -f "$(1)" ]

sdk-run:
	@$(MAKE) --no-print-directory datax-rt-framework-run

datax-rt-framework-build:
	@if [ "$(origin DXRT_EXAMPLE)" = "command line" ] || [ "$(origin DXRT_EXAMPLE)" = "environment" ] || [ "$(origin DXRT_EXAMPLE)" = "environment override" ]; then \
	  $(MAKE) --no-print-directory $(DXRT_EXAMPLE)-build; \
	else \
	  echo "No DXRT_EXAMPLE override; building all examples and apps..."; \
	  if [ -z "$(DXRT_SDK_EXAMPLES)" ]; then \
	    echo "ERROR: no examples found under $(DATAX_RT_FRAMEWORK_DIR)/examples or apps/." >&2; \
	    exit 1; \
	  fi; \
	  failed=""; \
	  for name in $(DXRT_SDK_EXAMPLES); do \
	    echo "=== Building $$name ==="; \
	    $(MAKE) --no-print-directory $$name-build || failed="$$failed $$name"; \
	  done; \
	  if [ -n "$$failed" ]; then \
	    echo "Failed to build:$$failed" >&2; \
	    exit 1; \
	  fi; \
	fi

datax-rt-framework-clean:
	@if [ "$(origin DXRT_EXAMPLE)" = "command line" ] || [ "$(origin DXRT_EXAMPLE)" = "environment" ] || [ "$(origin DXRT_EXAMPLE)" = "environment override" ]; then \
	  $(MAKE) --no-print-directory $(DXRT_EXAMPLE)-clean; \
	else \
	  echo "No DXRT_EXAMPLE override; removing entire build directory..."; \
	  rm -rf "$(DATAX_RT_FRAMEWORK_ROOT)/build"; \
	fi

datax-rt-framework-test:
	cd "$(DATAX_RT_FRAMEWORK_ROOT)" && cmake --workflow --preset tests-linux

datax-rt-framework-flash:
	@if $(MAKE) -n $(DXRT_EXAMPLE)-flash >/dev/null 2>&1; then \
	  $(MAKE) --no-print-directory $(DXRT_EXAMPLE)-flash; \
	else \
	  echo "$(DXRT_EXAMPLE) has no flash target (host-only example)"; \
	fi

datax-rt-framework-run:
	@$(MAKE) --no-print-directory $(DXRT_EXAMPLE)-run

datax-rt-framework-help:
	@echo "Workspace:"
	@echo "  source dxrt-setup.sh   activate the workspace in your shell (required before building)"
	@echo "  make sdk-envsetup      provision the complete workspace"
	@echo ""
	@echo "Current example: DXRT_EXAMPLE=$(DXRT_EXAMPLE)"
	@echo "  make sdk-build         build DXRT_EXAMPLE, or ALL examples/apps if DXRT_EXAMPLE is not overridden"
	@echo "  make sdk-clean         clean DXRT_EXAMPLE, or the entire build directory if DXRT_EXAMPLE is not overridden"
	@echo "  make sdk-test          run the host unit and integration tests (cmake --workflow --preset tests-linux)"
	@echo "  make sdk-run           build, prepare, and flash/run DXRT_EXAMPLE (always a single example)"
	@echo "  make sdk-flash         flash DXRT_EXAMPLE   (embedded examples only; always a single example)"
	@echo "  make sdk-help          show this, or DXRT_EXAMPLE=<name> for its own -help"
	@echo ""
	@echo "Override the default with DXRT_EXAMPLE=<name>. build/clean fall back to acting on ALL"
	@echo "examples/apps when not overridden; run/flash always act on a single example."
	@echo ""
	@echo "Multi-board examples act on every board unless you pick one: make sdk-build DXRT_EXAMPLE=<name> DXRT_TARGET=<board/soc/subsystem>"
	@echo "DXRT_TARGET has no default; an example that needs one reports its supported values."
	@echo ""
	@echo "Or drive one directly: make <name> / <name>-build / <name>-run / <name>-flash / <name>-clean / <name>-help"
	@echo ""
	@echo "Package roots: $(if $(DXRT_SDK_PACKAGE_DIRS),$(DXRT_SDK_PACKAGE_DIRS),none)"
	@$(if $(DXRT_SDK_ACTIVATED),:,echo "  (shell not activated: source dxrt-setup.sh before building)")
	@echo "Available examples and apps:"
	@$(foreach name,$(DXRT_SDK_EXAMPLES),echo "    $(name)";)

################################################################################
# West workspace
#
# West lives under zephyr-ws and uses the framework checkout through a symlink.
# Invoked from sdk.yml's install: steps through $(MAKE), because the lines of a
# `commands:` block run in separate shells.
################################################################################
DXRT_WEST_BIN ?= $(DXRT_VENV)/bin/west
ZEPHYR_WORKSPACE ?= $(WORKSPACE)/zephyr-ws
# Run from the workspace and ignore any inherited ZEPHYR_BASE or west configuration. The venv
# comes first on PATH because west looks up the venv's cmake there and sdk-envsetup runs before
# the workspace is activated.
DXRT_WEST = cd "$(ZEPHYR_WORKSPACE)" && env -u ZEPHYR_BASE PATH="$(DXRT_VENV)/bin:$$PATH" WEST_CONFIG_LOCAL="$(ZEPHYR_WORKSPACE)/.west/config" "$(DXRT_WEST_BIN)"

# Written by hand instead of `west init -l`, which resolves a symlinked (injected) checkout and
# would create .west next to its target. An existing workspace is never switched to another
# manifest, so the flavor cannot change silently.
datax-rt-framework-west-config:
	@test -f "$(DATAX_RT_FRAMEWORK_DIR)/$(DXRT_WEST_MANIFEST_FILE)" || { \
	  echo "ERROR: west manifest not found: $(DATAX_RT_FRAMEWORK_DIR)/$(DXRT_WEST_MANIFEST_FILE)" >&2; exit 1; }
	@test ! -e "$(WORKSPACE)/.west" || { \
	  echo "ERROR: root-level .west found; create a new CIM workspace for the zephyr-ws layout." >&2; exit 1; }
	@mkdir -p "$(ZEPHYR_WORKSPACE)"
	@if [ -e "$(ZEPHYR_WORKSPACE)/datax-rt-framework" ] || [ -L "$(ZEPHYR_WORKSPACE)/datax-rt-framework" ]; then \
	  test -L "$(ZEPHYR_WORKSPACE)/datax-rt-framework" && \
	  test "$(ZEPHYR_WORKSPACE)/datax-rt-framework" -ef "$(DATAX_RT_FRAMEWORK_DIR)" || { \
	    echo "ERROR: $(ZEPHYR_WORKSPACE)/datax-rt-framework is not a symlink to the active checkout." >&2; exit 1; }; \
	else \
	  ln -s "$(DATAX_RT_FRAMEWORK_DIR)" "$(ZEPHYR_WORKSPACE)/datax-rt-framework"; \
	fi
	@if [ -f "$(ZEPHYR_WORKSPACE)/.west/config" ]; then \
	  grep -qx "path = datax-rt-framework" "$(ZEPHYR_WORKSPACE)/.west/config" && \
	  grep -qx "file = $(DXRT_WEST_MANIFEST_FILE)" "$(ZEPHYR_WORKSPACE)/.west/config" || { \
	    echo "ERROR: $(ZEPHYR_WORKSPACE)/.west selects a different west manifest; refusing to switch." >&2; exit 1; }; \
	else \
	  mkdir -p "$(ZEPHYR_WORKSPACE)/.west" && \
	  printf '[manifest]\npath = datax-rt-framework\nfile = %s\n\n[update]\nnarrow = true\n' \
	    "$(DXRT_WEST_MANIFEST_FILE)" > "$(ZEPHYR_WORKSPACE)/.west/config"; \
	fi

# CIM keeps the mirror location in its workspace marker and exposes no variable for it. With
# --no-mirror the marker still lists a default mirror_path, so no_mirror has to be checked as well.
datax-rt-framework-west-sync: datax-rt-framework-west-config
	@marker() { sed -n "s/^$$1:[[:space:]]*//p" "$(WORKSPACE)/.workspace" 2>/dev/null | head -n 1 | tr -d "\"'"; }; \
	mirror="$$(marker mirror_path)"; \
	if [ "$$(marker no_mirror)" != true ] && [ -n "$$mirror" ]; then \
	  cache="--auto-cache $$mirror/west"; \
	else \
	  cache=""; echo "No CIM mirror configured; west clones from the remotes."; \
	fi; \
	$(DXRT_WEST) update --narrow --fetch-opt=--depth=1 $$cache

# Zephyr's requirements only exist once west-sync has fetched Zephyr.
datax-rt-framework-zephyr-pip-deps:
	@$(DXRT_WEST) packages pip --install && $(DXRT_WEST) zephyr-export
