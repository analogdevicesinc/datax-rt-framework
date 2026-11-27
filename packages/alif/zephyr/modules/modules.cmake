# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# Included by find_package(Zephyr) before boards, snippets, devicetree and Kconfig are processed.
# Assembles the Alif drivers upstream Zephyr lacks into <build>/_deps/dxrt-alif: the glue in
# ../drivers plus files fetched at pinned commits, or generated from them. See
# ../drivers/README.rst.

if(NOT BOARD MATCHES "^ensemble_e8_dk(/|$)")
    return()
endif()

set(_dxrt_alif_fork_commit 70e2551a24773cb03c7d55b04efbc695c87a3d9c)
set(_dxrt_alif_sdk_commit 89c99e75d323fa0e7cb60b1495d5d94970da2b9a)
set(_dxrt_alif_main_commit 54db3d29c3f51ab8ac698a1c9e235cbf66a202f0)

# Base URLs of raw files, <url>/<commit>/<path>; set them to use a mirror
set(DXRT_ALIF_ZEPHYR_URL "https://raw.githubusercontent.com/alifsemi/zephyr_alif"
    CACHE STRING "Raw files of Alif's Zephyr fork")
set(DXRT_ALIF_SDK_URL "https://raw.githubusercontent.com/alifsemi/sdk-alif"
    CACHE STRING "Raw files of Alif's SDK")
set(DXRT_ALIF_ZEPHYR_MAIN_URL "https://raw.githubusercontent.com/zephyrproject-rtos/zephyr"
    CACHE STRING "Raw files of Zephyr main")
# Offline builds: checkouts at the pinned commits, used instead of downloading
set(DXRT_ALIF_ZEPHYR_DIR "" CACHE PATH "Checkout of Alif's Zephyr fork")
set(DXRT_ALIF_SDK_DIR "" CACHE PATH "Checkout of Alif's SDK")
set(DXRT_ALIF_ZEPHYR_MAIN_DIR "" CACHE PATH "Checkout of Zephyr main")

# Fetches <path> <sha256> pairs from <url>, or copies them from <dir> if set, into <dest>
function(_dxrt_alif_fetch dest url dir)
    set(files ${ARGN})
    while(files)
        list(POP_FRONT files path hash)
        if(dir)
            configure_file("${dir}/${path}" "${dest}/${path}" COPYONLY)
            file(SHA256 "${dest}/${path}" actual)
            if(NOT actual STREQUAL hash)
                message(FATAL_ERROR "[dxrt-alif] ${dir}/${path} is not the pinned version")
            endif()
        else()
            file(DOWNLOAD "${url}/${path}" "${dest}/${path}"
                EXPECTED_HASH SHA256=${hash} TLS_VERIFY ON STATUS status)
            list(GET status 0 code)
            if(code)
                list(GET status 1 message)
                message(FATAL_ERROR "[dxrt-alif] Downloading ${url}/${path} failed: ${message}")
            endif()
        endif()
    endwhile()
endfunction()

# Sets <out> to the text of <file> from <begin> through the first <end> after it
function(_dxrt_alif_extract out file begin end)
    file(READ "${file}" text)
    string(FIND "${text}" "${begin}" first)
    if(first EQUAL -1)
        message(FATAL_ERROR "[dxrt-alif] '${begin}' not found in ${file}")
    endif()
    string(SUBSTRING "${text}" ${first} -1 text)
    string(FIND "${text}" "${end}" last)
    if(last EQUAL -1)
        message(FATAL_ERROR "[dxrt-alif] '${end}' not found after '${begin}' in ${file}")
    endif()
    string(LENGTH "${end}" length)
    math(EXPR last "${last} + ${length}")
    string(SUBSTRING "${text}" 0 ${last} text)
    set(${out} "${text}" PARENT_SCOPE)
endfunction()

block(PROPAGATE ZEPHYR_DXRT_ALIF_CMAKE_DIR ZEPHYR_DXRT_ALIF_KCONFIG DTS_ROOT SNIPPET_ROOT)
    set(_dxrt_alif_glue "${CMAKE_CURRENT_LIST_DIR}/../drivers")
    set(_dxrt_alif_download "${CMAKE_BINARY_DIR}/_deps/dxrt-alif-download")
    set(_dxrt_alif_module "${CMAKE_BINARY_DIR}/_deps/dxrt-alif")

    # Alif's Zephyr fork: the PDM and camera drivers
    set(_dxrt_alif_fork "${_dxrt_alif_download}/zephyr_alif")
    _dxrt_alif_fetch("${_dxrt_alif_fork}" "${DXRT_ALIF_ZEPHYR_URL}/${_dxrt_alif_fork_commit}"
        "${DXRT_ALIF_ZEPHYR_DIR}"
        LICENSE
            c6596eb7be8581c18be736c846fb9173b69eccf6ef94c5135893ec56bd92ba08
        drivers/audio/alif_pdm.c
            42295f73610bf7d0b9a6bc5837a16fe9e145900a8422e5ae73ba8ebb0a4ccd48
        drivers/audio/alif_pdm_reg.h
            37686c35ff393b1240ff26d641fe93fd567f0ecb9d40ab4f4c75a48a3968a1f4
        drivers/audio/Kconfig.dmic_alif
            b3becacc6355e0d8823c1f3198d8bdd2995a47c59560106b450687ea052aeed8
        include/zephyr/drivers/pdm/pdm_alif.h
            608113435684cc4da68d6000b04c0ff35b4d33506cf5a10a7129622710962ede
        dts/bindings/audio/alif,alif-pdm.yaml
            13d13b006aec9a0b7090eea67a98bf7acb36f50fd34c3f4404b498ab8d583272
        drivers/video/ov5675.c
            7b3b92095ac7dd49150a8bbb9000db3e3ad155df11f6c13261701a9d804c6ec2
        drivers/video/Kconfig.ov5675
            5501f1402ae52be9f8c96178b67a399013edbef4fd83aad4736325dc62643795
        drivers/video/video_csi_dw.c
            7158829c10df387de1e763ee33b47db7d1c04ac5b70d39a116fe1b4e05da2d70
        drivers/video/video_csi_dw.h
            9c481189e2cbb9def717f8386042bb915c68dae2d0aeda5f52572432a1f275cb
        drivers/video/video_alif.c
            c6adc78449cf7d35c6aeded9c7a3077e6a7771434273712faae9479d360d3657
        drivers/video/video_alif.h
            0efac0cc7417650c6ce4332c0d3c7f3e05f9920d5f1d246f327898b9069157fc
        drivers/video/Kconfig.alif
            e06cd964e9abc2a3bd5b9695f8a2ee98d9d0d9519389f0e5b03deff894e83196
        drivers/video/Kconfig.dw
            9b5c52e2714eba1bd8842430d05d1692abb5596668b84645ada015351e750097
        drivers/mipi_dphy/dphy_dw.c
            e96eb13b581a81e55b8f1e413766257fa481966ac3075c1305f34bf0b677198d
        drivers/mipi_dphy/dphy_dw.h
            d20b3df7775eefddab609c0aad20a1a03c99cd9e9b859a938891c51ff6a68090
        drivers/mipi_dphy/Kconfig.dw
            553fb9de64e99eb11f16285e780d1e3c4385abaa3bc11cfdaf3dbf07cec653c5
        include/zephyr/drivers/mipi_dphy/dphy_dw.h
            bfb9a71f66b1018cbfd837fac99007a53c93f276363ed0f23a1c01a435fc49ef
        include/zephyr/drivers/video/video_alif.h
            3e4c07093a776beac376c0054efd8bf74e0f4a6fe5a5f08c10425fab1cc67f07
        dts/bindings/video/ovti,ov5675.yaml
            23259d6d56f8d727b228a5f5586d97e4754c44e51fab5089978e57836d2dabdb
        dts/bindings/video/alif,cam.yaml
            6562707d421ead72ab780dcd1d376e39c61c77a863de93d5450b38c0cd01b743
        dts/bindings/video/snps,designware-csi.yaml
            9bbcfd27fe825b773ee28fb255e175b8cf2771557272780ef1fcc8490f7f4e7a
        dts/bindings/mipi-dphy/snps,designware-dphy.yaml
            3421dc3bd3d88c829b656a61b469f3e1f708f33ec280342afd70c1e06a0adfa6
    )
    foreach(_path IN ITEMS LICENSE drivers/audio/alif_pdm_reg.h drivers/audio/Kconfig.dmic_alif
            include/zephyr/drivers/pdm/pdm_alif.h dts/bindings/audio/alif,alif-pdm.yaml
            drivers/video/Kconfig.ov5675 drivers/video/video_csi_dw.h drivers/video/video_alif.h
            drivers/video/Kconfig.alif drivers/video/Kconfig.dw drivers/mipi_dphy/dphy_dw.c
            drivers/mipi_dphy/dphy_dw.h drivers/mipi_dphy/Kconfig.dw
            include/zephyr/drivers/mipi_dphy/dphy_dw.h dts/bindings/video/ovti,ov5675.yaml
            dts/bindings/video/alif,cam.yaml dts/bindings/video/snps,designware-csi.yaml
            dts/bindings/mipi-dphy/snps,designware-dphy.yaml)
        configure_file("${_dxrt_alif_fork}/${_path}" "${_dxrt_alif_module}/${_path}" COPYONLY)
    endforeach()

    # The fork's files that need changes for upstream Zephyr, each with its patch in ../drivers
    set(_dxrt_alif_patches
        drivers/audio/alif_pdm.c alif_pdm.patch
        drivers/video/ov5675.c ov5675.patch
        drivers/video/video_csi_dw.c video_csi_dw.patch
        drivers/video/video_alif.c video_alif.patch
        include/zephyr/drivers/video/video_alif.h video_alif_h.patch
    )
    find_program(DXRT_ALIF_PATCH_EXECUTABLE patch REQUIRED)
    file(MAKE_DIRECTORY "${_dxrt_alif_download}/patched")
    set(_files ${_dxrt_alif_patches})
    while(_files)
        list(POP_FRONT _files _path _patch)
        cmake_path(GET _path FILENAME _name)
        execute_process(
            COMMAND "${DXRT_ALIF_PATCH_EXECUTABLE}" --silent --forward --no-backup-if-mismatch
                --reject-file=- -o "${_dxrt_alif_download}/patched/${_name}"
                "${_dxrt_alif_fork}/${_path}" -i "${_dxrt_alif_glue}/${_patch}"
            RESULT_VARIABLE _dxrt_alif_result
            OUTPUT_VARIABLE _dxrt_alif_output
            ERROR_VARIABLE _dxrt_alif_output
        )
        if(_dxrt_alif_result)
            message(FATAL_ERROR "[dxrt-alif] ${_patch} does not apply:\n${_dxrt_alif_output}")
        endif()
        configure_file("${_dxrt_alif_download}/patched/${_name}" "${_dxrt_alif_module}/${_path}"
            COPYONLY)
        set_property(DIRECTORY APPEND PROPERTY
            CMAKE_CONFIGURE_DEPENDS "${_dxrt_alif_glue}/${_patch}")
    endwhile()

    # Alif's SDK: the DevKit microphones' PDM channel settings, from its dmic_alif sample
    set(_dxrt_alif_sdk "${_dxrt_alif_download}/sdk-alif")
    set(_dxrt_alif_sample samples/drivers/audio/dmic_alif/src/main.c)
    _dxrt_alif_fetch("${_dxrt_alif_sdk}" "${DXRT_ALIF_SDK_URL}/${_dxrt_alif_sdk_commit}"
        "${DXRT_ALIF_SDK_DIR}"
        ${_dxrt_alif_sample}
            f463ffffb2dda93fe3b2241d310e4dfc834e81039cedde9f3797d418c927e45a
    )
    file(READ "${_dxrt_alif_sdk}/${_dxrt_alif_sample}" _source)
    string(REGEX MATCHALL "#define CH[45]_[A-Z_]+[ \t]+0x[0-9A-F]+" _defines "${_source}")
    list(LENGTH _defines _length)
    if(NOT _length EQUAL 8 OR NOT _source MATCHES "ch_iir_coef[ \t]*= (0x[0-9A-F]+);")
        message(FATAL_ERROR "[dxrt-alif] mic settings not found in ${_dxrt_alif_sample}")
    endif()
    set(_iir "${CMAKE_MATCH_1}")
    string(CONCAT _header
        "/* From sdk-alif ${_dxrt_alif_sdk_commit} ${_dxrt_alif_sample} (Apache-2.0) */\n\n"
        "#ifndef ALIF_PDM_DK_MIC_COEFS_H_\n#define ALIF_PDM_DK_MIC_COEFS_H_\n\n"
        "#include <stdint.h>\n\n")
    foreach(_define IN LISTS _defines)
        string(REGEX REPLACE "#define ([A-Z0-9_]+)[ \t]+(0x[0-9A-F]+)"
            "#define ALIF_DK_MIC_\\1 \\2U" _define "${_define}")
        string(APPEND _header "${_define}\n")
    endforeach()
    string(APPEND _header "#define ALIF_DK_MIC_IIR_COEF ${_iir}U\n")
    foreach(_channel IN ITEMS 4 5)
        _dxrt_alif_extract(_body "${_dxrt_alif_sdk}/${_dxrt_alif_sample}"
            "uint32_t ch${_channel}_fir[18] = {" "};")
        string(REPLACE "uint32_t ch${_channel}_fir"
            "static const uint32_t alif_dk_mic_ch${_channel}_fir" _body "${_body}")
        string(APPEND _header "\n${_body}\n")
    endforeach()
    string(APPEND _header "\n#endif\n")
    # Rewritten only when it changes, so a reconfigure doesn't rebuild what includes it
    file(CONFIGURE OUTPUT "${_dxrt_alif_module}/include/alif_pdm_dk_mic_coefs.h"
        CONTENT "${_header}" @ONLY)

    set(_dxrt_alif_glue_files
        CMakeLists.txt
        Kconfig
        snippets/dxrt-alif-pdm/snippet.yml
        snippets/dxrt-alif-pdm/ensemble_e8_dk_rtss_hp.overlay
        include/zephyr/dt-bindings/clock/dxrt-alif-camera-clocks.h
        include/soc_memory_map.h
        drivers/video/alif_camera_init.c
        dts/arm/alif/ensemble_e8_camera.dtsi
    )

    # Zephyr main: the Ethernet driver, in Zephyr from 4.6. Its devicetree and clock IDs go into
    # alif/ensemble_e8_dk_eth.dtsi, which is empty once Zephyr has them.
    set(_dxrt_alif_eth_dtsi "${_dxrt_alif_module}/dts/arm/alif/ensemble_e8_dk_eth.dtsi")
    set(_dxrt_alif_eth_clocks
        "${_dxrt_alif_module}/include/zephyr/dt-bindings/clock/dxrt-alif-eth-clocks.h")
    if(EXISTS "${ZEPHYR_BASE}/drivers/ethernet/dwc_mac/eth_alif_dwc_ether_qos.c")
        file(CONFIGURE OUTPUT "${_dxrt_alif_eth_dtsi}" CONTENT "")
        file(REMOVE_RECURSE "${_dxrt_alif_module}/drivers/ethernet"
            "${_dxrt_alif_module}/dts/bindings/ethernet" "${_dxrt_alif_eth_clocks}")
    else()
        set(_main "${_dxrt_alif_download}/zephyr")
        set(_soc dts/arm/alif/ensemble/common)
        set(_board boards/alif/ensemble_e8_dk)
        set(_clocks include/zephyr/dt-bindings/clock)
        _dxrt_alif_fetch("${_main}" "${DXRT_ALIF_ZEPHYR_MAIN_URL}/${_dxrt_alif_main_commit}"
            "${DXRT_ALIF_ZEPHYR_MAIN_DIR}"
            drivers/ethernet/dwc_mac/eth_alif_dwc_ether_qos.c
                ceec019fe4fd64509ba70b08ef00a8df3752a8472aea4b6bf1e3626044fd1c34
            dts/bindings/ethernet/alif,ensemble-eth.yaml
                35bfc465d90ddd9644a78afac14ba0d1070335153acd012e507b689f3153b237
            ${_soc}/ensemble_e4_e6_e8.dtsi
                ca341ffb2c7b4483ed3b2c4b2af2563ff4e5ec51991df5b1a0a1d7640c39b068
            ${_soc}/ensemble_e4_e6_e8_nvic_irq.dtsi
                55fa4c0ee6b8cca1b6f80c699ab85f1195f623b3f79200573a2b2c82e1db82a8
            ${_board}/ensemble_e8_dk-pinctrl.dtsi
                612b92c211e58157676dda03e63c5d7eb18423adf01d7fe4588ad311d34be735
            ${_board}/ensemble_e8_dk_ae822fa0e5597ls0_rtss_hp.dts
                8a8ea1ec44f53b795681a31bce46ba51953de30df045012fd82aeeccd0291a08
            ${_clocks}/alif-clocks-common.h
                6d1e9615135671600b2bf82f087d4c28d00ebdc18b8672f658ab035dc8af6630
            ${_clocks}/alif-ensemble-clocks.h
                095311b1bf64cf65ff1b42bb3e801998de236d61d639b40f15d1cbe668a81bbb
        )
        configure_file("${_main}/drivers/ethernet/dwc_mac/eth_alif_dwc_ether_qos.c"
            "${_dxrt_alif_module}/drivers/ethernet/eth_alif_dwc_ether_qos.c" COPYONLY)
        configure_file("${_main}/dts/bindings/ethernet/alif,ensemble-eth.yaml"
            "${_dxrt_alif_module}/dts/bindings/ethernet/alif,ensemble-eth.yaml" COPYONLY)
        list(APPEND _dxrt_alif_glue_files drivers/ethernet/Kconfig.alif)

        # The clock IDs the PR adds to the two headers, as <file>|<begin>|<end>
        set(_common "${_main}/${_clocks}/alif-clocks-common.h")
        set(_ensemble "${_main}/${_clocks}/alif-ensemble-clocks.h")
        string(CONCAT _header
            "/* From Zephyr main ${_dxrt_alif_main_commit} ${_clocks} (Apache-2.0) */\n\n"
            "#ifndef DXRT_ALIF_ETH_CLOCKS_H_\n#define DXRT_ALIF_ETH_CLOCKS_H_\n\n"
            "#include <zephyr/dt-bindings/clock/alif-ensemble-clocks.h>\n\n")
        foreach(_spec IN ITEMS
                "${_common}|#define ALIF_PARENT_CLK_50M|\n"
                "${_common}|#define ALIF_PARENT_CLK_100M|\n"
                "${_common}|#define ALIF_NONE_MODULE|\n"
                "${_common}|#define ALIF_CLK_CFG_FIXED|SHIFT))\n"
                "${_ensemble}|#define ALIF_CLK_ENA_REG|\n"
                "${_ensemble}|#define ALIF_PERIPH_CLK_ENA_REG|\n"
                "${_ensemble}|#define ALIF_ETH_CTRL0_REG|\n"
                "${_ensemble}|/** Ethernet RMII clock gate */|ALIF_PARENT_CLK_100M)\n")
            string(REPLACE "|" ";" _spec "${_spec}")
            list(GET _spec 0 _file)
            list(GET _spec 1 _begin)
            list(GET _spec 2 _end)
            _dxrt_alif_extract(_body "${_file}" "${_begin}" "${_end}")
            string(APPEND _header "${_body}")
        endforeach()
        string(APPEND _header "\n#endif\n")
        file(CONFIGURE OUTPUT "${_dxrt_alif_eth_clocks}" CONTENT "${_header}" @ONLY)

        # The SoC's eth node and its NVIC interrupt, then the DevKit's pins, PHY and HP settings
        string(CONCAT _dts
            "/* From Zephyr main ${_dxrt_alif_main_commit} (Apache-2.0): ${_soc}/"
            "ensemble_e4_e6_e8{,_nvic_irq}.dtsi, ${_board}/ensemble_e8_dk-pinctrl.dtsi and "
            "ensemble_e8_dk_ae822fa0e5597ls0_rtss_hp.dts */\n\n"
            "#include <zephyr/dt-bindings/clock/dxrt-alif-eth-clocks.h>\n\n")
        _dxrt_alif_extract(_body "${_main}/${_soc}/ensemble_e4_e6_e8.dtsi"
            "eth: ethernet@48100000 {" "\n\t};")
        string(APPEND _dts "&{/soc} {\n\t${_body}\n};\n\n")
        _dxrt_alif_extract(_body "${_main}/${_soc}/ensemble_e4_e6_e8_nvic_irq.dtsi" "&eth {" "\n};")
        string(APPEND _dts "${_body}\n\n")
        _dxrt_alif_extract(_body "${_main}/${_board}/ensemble_e8_dk-pinctrl.dtsi"
            "eth_default: eth_default {" "\n\t};")
        string(APPEND _dts "&pinctrl {\n\t${_body}\n};\n")
        foreach(_node IN ITEMS eth mdio)
            _dxrt_alif_extract(_body
                "${_main}/${_board}/ensemble_e8_dk_ae822fa0e5597ls0_rtss_hp.dts"
                "&${_node} {" "\n};")
            string(APPEND _dts "\n${_body}\n")
        endforeach()
        file(CONFIGURE OUTPUT "${_dxrt_alif_eth_dtsi}" CONTENT "${_dts}" @ONLY)
    endif()

    foreach(_path IN LISTS _dxrt_alif_glue_files)
        configure_file("${_dxrt_alif_glue}/${_path}" "${_dxrt_alif_module}/${_path}" COPYONLY)
    endforeach()

    set(ZEPHYR_DXRT_ALIF_CMAKE_DIR "${_dxrt_alif_module}")
    set(ZEPHYR_DXRT_ALIF_KCONFIG "${_dxrt_alif_module}/Kconfig")
    list(APPEND DTS_ROOT "${_dxrt_alif_module}")
    list(APPEND SNIPPET_ROOT "${_dxrt_alif_module}")
    message(STATUS "[dxrt-alif] Alif drivers: ${_dxrt_alif_module}")
endblock()
