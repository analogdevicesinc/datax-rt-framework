# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# ==============================================================================
# POSIX Platform Configuration
# ==============================================================================

message(STATUS "[DXRT] Configuring POSIX platform support")

if(NOT TARGET dxrt_pre_flash)
	add_custom_target(dxrt_pre_flash
		COMMENT "POSIX platform does not require a pre-flash step"
		VERBATIM
	)
endif()

if(NOT TARGET dxrt_flash)
	add_custom_target(dxrt_flash
		COMMENT "POSIX platform does not require a flash step"
		VERBATIM
	)
endif()

message(STATUS "[DXRT] POSIX platform configuration complete")