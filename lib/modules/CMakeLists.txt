# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

register_module(
    NAME bpf
    SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/bpf_node.cpp
    HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/bpf_node.hpp
)

register_module(
    NAME counter
    ZEPHYR_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/counter_node.cpp
    HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/counter_node.hpp
)

register_module(
    NAME sinewave
    ZEPHYR_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/sinewave_node.cpp
    HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/sinewave_node.hpp
)

register_module(
    NAME biquad
    SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/biquad_node.cpp
    HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/biquad_node.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/biquad.hpp
)

register_module(
    NAME gain
    SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/gain_node.cpp
    HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/gain_node.hpp
)

register_module(
    NAME spi
    SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/zephyr/spi_node.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/zephyr/dxrt_spi_config.c
    HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/zephyr/spi_node.hpp
    REQUIRES_PLATFORM zephyr
)

register_module(
    NAME i2c
    SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/zephyr/i2c_node.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/zephyr/dxrt_i2c_config.c
    HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/zephyr/i2c_node.hpp
    REQUIRES_PLATFORM zephyr
)

register_module(
    NAME ad7124
    ZEPHYR_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/zephyr/ad7124_node.cpp
    ZEPHYR_HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/zephyr/ad7124_node.hpp
    BM_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/bm/ad7124_node.cpp
        ${NOOS_ROOT}/projects/ad7124-8pmdz/src/ad7124_regs.c
    BM_HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/bm/ad7124_node.hpp
    BM_INCLUDE_DIRS
        ${NOOS_ROOT}/projects/ad7124-8pmdz/src
    NOOS_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/bm/ad7124_node.cpp
        ${NOOS_ROOT}/projects/ad7124-8pmdz/src/ad7124_regs.c
    NOOS_HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/bm/ad7124_node.hpp
    NOOS_INCLUDE_DIRS
        ${NOOS_ROOT}/projects/ad7124-8pmdz/src
    BM_DEPENDENCIES
        noos
    REQUIRES_PLATFORM bm zephyr noos
)

register_module(
    NAME uart
    BM_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/bm/uart_node.cpp
    BM_HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/bm/uart_node.hpp
    NOOS_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/bm/uart_node.cpp
    NOOS_HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/bm/uart_node.hpp
    ZEPHYR_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/zephyr/uart_node.cpp
    ZEPHYR_HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/zephyr/uart_node.hpp
    REQUIRES_PLATFORM noos zephyr
)

register_module(
    NAME thread_per_task_executor
    SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/thread_per_task_executor.cpp
    HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/thread_per_task_executor.hpp
    REQUIRES_PLATFORM posix zephyr
)

register_module(
    NAME in_process_link
    SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/in_process_link.cpp
    HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/in_process_link.hpp
    REQUIRES_PLATFORM posix
)

register_module(
    NAME kwork_executor
    SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/zephyr/kwork_executor.cpp
    HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/zephyr/kwork_executor.hpp
    REQUIRES_PLATFORM zephyr
)

# Requires CONFIG_SHELL=y in the application's prj.conf / board conf
register_module(
    NAME pipeline_shell
    SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/zephyr/pipeline_shell.cpp
    HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/zephyr/pipeline_shell.hpp
    REQUIRES_PLATFORM zephyr
)

# Zephyr: requires CONFIG_SPSC_PBUF=y in the application's prj.conf / board conf. POSIX: the
# Linux peer of a Zephyr core, on the same rings.
register_module(
    NAME shm_link
    ZEPHYR_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/zephyr/shm_link.cpp
    ZEPHYR_HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/zephyr/shm_link.hpp
    POSIX_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/posix/shm_link.cpp
    POSIX_HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/posix/shm_link.hpp
    REQUIRES_PLATFORM zephyr posix
)

register_module(
    NAME iio_core
    ZEPHYR_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/iio/iio_server.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/iio/noos/noos_iio_server.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/iio/zephyr/no_os_zephyr_uart_interrupt.c
        ${CMAKE_CURRENT_SOURCE_DIR}/iio/zephyr/no_os_zephyr_delay.c
    ZEPHYR_HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/iio/iio_server.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/iio/noos/noos_iio_server.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/iio/zephyr/no_os_zephyr_uart.h
    ZEPHYR_DEPENDENCIES
        noos
    NOOS_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/iio/iio_server.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/iio/noos/noos_iio_server.cpp
    NOOS_HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/iio/iio_server.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/iio/noos/noos_iio_server.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/bm/platform/maxim/parameters.h
        ${CMAKE_CURRENT_SOURCE_DIR}/bm/platform/maxim/utils.h
    BM_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/iio/iio_server.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/iio/noos/noos_iio_server.cpp
    BM_HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/iio/iio_server.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/iio/noos/noos_iio_server.hpp
    BM_DEPENDENCIES
        noos
    POSIX_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/iio/iio_server.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/iio/noos/noos_iio_server.cpp
    POSIX_HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/iio/iio_server.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/iio/noos/noos_iio_server.hpp
    POSIX_DEPENDENCIES
        noos
    REQUIRES_PLATFORM
        bm zephyr posix noos
)

register_module(
    NAME iio_source
    ZEPHYR_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/iio/iio_source_node.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/iio/noos/iio_source_device.cpp
    ZEPHYR_HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/iio/iio_source_node.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/iio/noos/iio_source_device.hpp
    ZEPHYR_DEPENDENCIES
        noos
    BM_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/iio/iio_source_node.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/iio/noos/iio_source_device.cpp
    BM_HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/iio/iio_source_node.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/iio/noos/iio_source_device.hpp
    NOOS_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/iio/iio_source_node.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/iio/noos/iio_source_device.cpp
    NOOS_HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/iio/iio_source_node.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/iio/noos/iio_source_device.hpp
    POSIX_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/iio/iio_source_node.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/iio/noos/iio_source_device.cpp
    POSIX_HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/iio/iio_source_node.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/iio/noos/iio_source_device.hpp
    MODULE_DEPENDENCIES
        iio_core
    REQUIRES_PLATFORM
        bm zephyr posix noos
    BM_DEPENDENCIES
        noos
    NOOS_DEPENDENCIES
        noos
    POSIX_DEPENDENCIES
        noos
)

register_module(
    NAME iio_sink
    ZEPHYR_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/iio/iio_sink_node.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/iio/noos/iio_sink_device.cpp
    ZEPHYR_HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/iio/iio_sink_node.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/iio/noos/iio_sink_device.hpp
    ZEPHYR_DEPENDENCIES
        noos
    BM_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/iio/iio_sink_node.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/iio/noos/iio_sink_device.cpp
    BM_HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/iio/iio_sink_node.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/iio/noos/iio_sink_device.hpp
    NOOS_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/iio/iio_sink_node.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/iio/noos/iio_sink_device.cpp
    NOOS_HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/iio/iio_sink_node.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/iio/noos/iio_sink_device.hpp
    POSIX_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/iio/iio_sink_node.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/iio/noos/iio_sink_device.cpp
    POSIX_HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/iio/iio_sink_node.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/iio/noos/iio_sink_device.hpp
    MODULE_DEPENDENCIES
        iio_core
    REQUIRES_PLATFORM
        bm zephyr posix noos
    BM_DEPENDENCIES
        noos
    NOOS_DEPENDENCIES
        noos
    POSIX_DEPENDENCIES
        noos
)

register_module(
    NAME iio
    MODULE_DEPENDENCIES
        iio_core
        iio_source
        iio_sink
    REQUIRES_PLATFORM
        bm zephyr posix noos # Supports both platforms
)

register_module(
    NAME external_node
    ZEPHYR_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/external_node.cpp
    HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/external_node.hpp
)

register_module(
    NAME stream_transport
    POSIX_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/stream_frame_codec.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/stream_link.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/posix/uart_stream_port.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/posix/tcp_stream_port.cpp
    POSIX_HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/stream_frame_codec.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/stream_link.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/stream_port.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/posix/uart_stream_port.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/posix/tcp_stream_port.hpp
    ZEPHYR_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/stream_frame_codec.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/stream_link.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/zephyr/uart_stream_port.cpp
    ZEPHYR_HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/stream_frame_codec.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/stream_link.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/stream_port.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/zephyr/uart_stream_port.hpp
    NOOS_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/stream_frame_codec.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/stream_link.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/bm/uart_stream_port.cpp
    NOOS_HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/stream_frame_codec.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/stream_link.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/stream_port.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/bm/uart_stream_port.hpp
    NOOS_DEPENDENCIES
        noos
    REQUIRES_PLATFORM posix zephyr noos
)

register_module(
    NAME profiling
    ZEPHYR_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/profiling/zephyr/profiling_backend.cpp
    ZEPHYR_HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/profiling/profiling.hpp
    BM_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/profiling/bm/profiling_backend.cpp
    BM_HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/profiling/profiling.hpp
    NOOS_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/profiling/bm/profiling_backend.cpp
    NOOS_HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/profiling/profiling.hpp
    NOOS_DEPENDENCIES
        noos
    POSIX_HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/profiling/profiling.hpp
)

# When CTF profiling owns UART0 on bare-metal/noos, redirect printf/vprintf to
# no-ops via the linker --wrap mechanism so they can't corrupt the binary stream.
if(TARGET dxrt_profiling_module
   AND DXRT_PROFILING_CTF
   AND DXRT_PROFILING_BM_UART_ID EQUAL 0
   AND (DXRT_PLATFORM_BM OR DXRT_PLATFORM_NOOS))
    target_sources(dxrt_profiling_module INTERFACE
        ${CMAKE_CURRENT_SOURCE_DIR}/profiling/bm/printf_sink.c)
    target_link_options(dxrt_profiling_module INTERFACE
        -Wl,--wrap=printf
        -Wl,--wrap=vprintf)
    message(STATUS "[profiling] printf/vprintf redirected to no-op via --wrap (CTF on UART${DXRT_PROFILING_BM_UART_ID})")
endif()
