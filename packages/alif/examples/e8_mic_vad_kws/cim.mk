# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

E8_MIC_VAD_KWS_MKFILE_DIR := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))
E8_MIC_VAD_KWS_SELF_MAKE := @$(MAKE) --no-print-directory

# All boards this example supports; used to loop when no single one is selected.
E8_MIC_VAD_KWS_ALL_TARGETS := ensemble_e8_dk/ae822fa0e5597ls0/rtss_he ensemble_e8_dk/ae822fa0e5597ls0/rtss_hp

# Build directory name for DXRT_TARGET. Lazy (=): only evaluated when referenced, so an override
# meant for another example's cim.mk can't trigger $(error) at parse time.
E8_MIC_VAD_KWS_BUILD_NAME = $(strip \
  $(if $(filter ensemble_e8_dk/ae822fa0e5597ls0/rtss_he,$(DXRT_TARGET)), \
    he-e8-mic-vad-kws, \
  $(if $(filter ensemble_e8_dk/ae822fa0e5597ls0/rtss_hp,$(DXRT_TARGET)), \
    hp-e8-mic-vad-kws, \
    $(error [e8_mic_vad_kws] Unknown DXRT_TARGET '$(DXRT_TARGET)'; expected one of '$(E8_MIC_VAD_KWS_ALL_TARGETS)'))))

E8_MIC_VAD_KWS_BUILD_DIR = $(DATAX_RT_FRAMEWORK_ROOT)/build/$(E8_MIC_VAD_KWS_BUILD_NAME)
E8_MIC_VAD_KWS_HE_BIN := $(DATAX_RT_FRAMEWORK_ROOT)/build/he-e8-mic-vad-kws/zephyr/zephyr.bin
E8_MIC_VAD_KWS_HP_BIN := $(DATAX_RT_FRAMEWORK_ROOT)/build/hp-e8-mic-vad-kws/zephyr/zephyr.bin
E8_MIC_VAD_KWS_FLASH := $(DATAX_RT_FRAMEWORK_ROOT)/lib/target/alif/ae822fa0e5597ls0/ensemble_e8_dk/scripts/flash.sh
# The HP's KWS model, read in place from MRAM: <file>@<address> lines from alif_ethos_models()
E8_MIC_VAD_KWS_HP_XIP := $(DATAX_RT_FRAMEWORK_ROOT)/build/hp-e8-mic-vad-kws/ethos/xip_images.txt

# Non-empty only if DXRT_TARGET was explicitly overridden
ifeq ($(origin DXRT_TARGET),command line)
E8_MIC_VAD_KWS_TARGET_OVERRIDDEN := 1
else ifeq ($(origin DXRT_TARGET),environment)
E8_MIC_VAD_KWS_TARGET_OVERRIDDEN := 1
else ifeq ($(origin DXRT_TARGET),environment override)
E8_MIC_VAD_KWS_TARGET_OVERRIDDEN := 1
else
E8_MIC_VAD_KWS_TARGET_OVERRIDDEN :=
endif

.PHONY: e8_mic_vad_kws e8_mic_vad_kws-build e8_mic_vad_kws-pre-flash e8_mic_vad_kws-flash e8_mic_vad_kws-clean \
        e8_mic_vad_kws-run e8_mic_vad_kws-help

# Default target: build and flash all boards
e8_mic_vad_kws: e8_mic_vad_kws-run

# Show available targets for this example
e8_mic_vad_kws-help:
	@echo "e8_mic_vad_kws: DevKit microphone -> VAD on the RTSS-HE's Ethos-U55; on speech the RTSS-HP (manager) taps the microphone into KWS on its Ethos-U55"
	@echo "  Boards:"
	@echo "    ensemble_e8_dk/ae822fa0e5597ls0/rtss_he  -> he-e8-mic-vad-kws    (Cortex-M55, VAD)"
	@echo "    ensemble_e8_dk/ae822fa0e5597ls0/rtss_hp  -> hp-e8-mic-vad-kws    (Cortex-M55, manager, microphone, KWS)"
	@echo "  Override DXRT_TARGET=<board> to build or clean just one board."
	@echo ""
	@echo "Targets:"
	@echo "  e8_mic_vad_kws             - build and flash all boards (default)"
	@echo "  e8_mic_vad_kws-build       - configure and build all boards with plain CMake, or just DXRT_TARGET if overridden"
	@echo "  e8_mic_vad_kws-pre-flash   - nothing to prepare"
	@echo "  e8_mic_vad_kws-flash       - flash both cores and the KWS model (MRAM) in one TOC package, whatever DXRT_TARGET is"
	@echo "  e8_mic_vad_kws-run         - build and flash"
	@echo "  e8_mic_vad_kws-clean       - remove the build directories, or just DXRT_TARGET's if overridden"

# The SE boots every core from one TOC package and app-write-mram replaces the whole package, so
# flashing a single core would leave the others on the toolkit's stubs: always flash them all.
e8_mic_vad_kws-pre-flash:
	@echo "[e8_mic_vad_kws] Nothing to prepare"

e8_mic_vad_kws-flash:
	@for b in "$(E8_MIC_VAD_KWS_HE_BIN)" "$(E8_MIC_VAD_KWS_HP_BIN)" "$(E8_MIC_VAD_KWS_HP_XIP)"; do \
	  $(call HAS_BIN,$$b) || { echo "[e8_mic_vad_kws] Error: binary not found at $$b; run 'make e8_mic_vad_kws-build' first" >&2; exit 1; }; \
	done
	"$(E8_MIC_VAD_KWS_FLASH)" --he "$(E8_MIC_VAD_KWS_HE_BIN)" --hp "$(E8_MIC_VAD_KWS_HP_BIN)" \
	  $$(sed 's/^/--xip /' "$(E8_MIC_VAD_KWS_HP_XIP)")

e8_mic_vad_kws-run:
	$(E8_MIC_VAD_KWS_SELF_MAKE) e8_mic_vad_kws-build
	$(E8_MIC_VAD_KWS_SELF_MAKE) e8_mic_vad_kws-flash

# DXRT_TARGET override acts on one board; otherwise loop over all of them.
ifeq ($(E8_MIC_VAD_KWS_TARGET_OVERRIDDEN),1)

# Configure and build with plain CMake
e8_mic_vad_kws-build:
	cmake -S "$(E8_MIC_VAD_KWS_MKFILE_DIR)" -B "$(E8_MIC_VAD_KWS_BUILD_DIR)" -DDXRT_TARGET="$(DXRT_TARGET)"
	cmake --build "$(E8_MIC_VAD_KWS_BUILD_DIR)"

# Remove build directory for this example
e8_mic_vad_kws-clean:
	@rm -rf "$(E8_MIC_VAD_KWS_BUILD_DIR)"

else

e8_mic_vad_kws-build:
	@for t in $(E8_MIC_VAD_KWS_ALL_TARGETS); do \
	  $(MAKE) --no-print-directory e8_mic_vad_kws-build DXRT_TARGET="$$t" || exit 1; \
	done

e8_mic_vad_kws-clean:
	@for t in $(E8_MIC_VAD_KWS_ALL_TARGETS); do \
	  $(MAKE) --no-print-directory e8_mic_vad_kws-clean DXRT_TARGET="$$t" || exit 1; \
	done

endif
