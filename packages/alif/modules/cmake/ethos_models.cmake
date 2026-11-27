# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

include_guard(GLOBAL)

# The models are staged outside the repository, like the NNE drop: by default the workspace's
# ethos_models/ directory, holding <model>.tflite for each model an image builds in. The workspace
# is WORKSPACE (dxrt-setup.sh), else DATAX_RT_FRAMEWORK_WORKSPACE (the workspace's dxrt-env.sh).
set(_alif_ethos_default "")
if(NOT "$ENV{WORKSPACE}" STREQUAL "")
    set(_alif_ethos_default "$ENV{WORKSPACE}/ethos_models")
elseif(NOT "$ENV{DATAX_RT_FRAMEWORK_WORKSPACE}" STREQUAL "")
    set(_alif_ethos_default "$ENV{DATAX_RT_FRAMEWORK_WORKSPACE}/ethos_models")
endif()
set(DXRT_ETHOS_MODEL_DIR "${_alif_ethos_default}" CACHE PATH
    "Directory with the .tflite models alif_ethos_models() compiles for the Ethos-U NPUs")
# A configure without WORKSPACE caches an empty directory: take the default once WORKSPACE is set
if("${DXRT_ETHOS_MODEL_DIR}" STREQUAL "" AND NOT "${_alif_ethos_default}" STREQUAL "")
    set_property(CACHE DXRT_ETHOS_MODEL_DIR PROPERTY VALUE "${_alif_ethos_default}")
endif()
unset(_alif_ethos_default)

set(_ALIF_ETHOS_GEN_SCRIPT "${CMAKE_CURRENT_LIST_DIR}/../scripts/gen_ethos_models.py"
    CACHE INTERNAL "")

# Arm's ML-Zoo (Apache-2.0), pinned to one commit so a model's SHA-256 stays valid
set(ALIF_ML_ZOO_URL
    "https://github.com/ARM-software/ML-zoo/raw/fec0bb5bcd486eb2839cdb7d437d466067402a6a/models"
    CACHE INTERNAL "")

# alif_fetch_model(<model> <URL of the .tflite> <SHA-256> [<source name>])
#
# Downloads the .tflite at <URL> into ${DXRT_ETHOS_MODEL_DIR}/<model>.tflite for
# alif_ethos_models(), unless a copy with the expected SHA-256 is already there. Pin the URL to
# one revision so the SHA-256 stays valid. To build offline, put the file there beforehand.
function(alif_fetch_model name url sha256)
    set(source "${url}")
    if(ARGC GREATER 3)
        set(source "${ARGV3}")
    endif()
    if(NOT DXRT_ETHOS_MODEL_DIR)
        message(FATAL_ERROR "alif_fetch_model: DXRT_ETHOS_MODEL_DIR is not set")
    endif()
    set(file "${DXRT_ETHOS_MODEL_DIR}/${name}.tflite")
    if(EXISTS "${file}")
        file(SHA256 "${file}" have)
        if(have STREQUAL sha256)
            return()
        endif()
    endif()
    message(STATUS "Fetching ${name}.tflite from ${source}")
    file(DOWNLOAD "${url}" "${file}.part" TLS_VERIFY ON STATUS status)
    list(GET status 0 code)
    list(GET status 1 reason)
    if(code EQUAL 0)
        file(SHA256 "${file}.part" have)
        set(reason "SHA-256 is ${have}, expected ${sha256}")
    endif()
    if(NOT code EQUAL 0 OR NOT have STREQUAL sha256)
        file(REMOVE "${file}.part")
        message(FATAL_ERROR "Fetching ${name}.tflite failed: ${reason}")
    endif()
    file(RENAME "${file}.part" "${file}")
endfunction()

# alif_fetch_ml_zoo_model(<model> <ML-Zoo models/ directory of the .tflite> <SHA-256>)
#
# alif_fetch_model() from Arm's ML-Zoo at ALIF_ML_ZOO_URL's commit, of <model>.tflite; e.g.
#   alif_fetch_ml_zoo_model(kws_micronet_s keyword_spotting/micronet_small/tflite_int8 <SHA-256>)
function(alif_fetch_ml_zoo_model name dir sha256)
    alif_fetch_model(${name} "${ALIF_ML_ZOO_URL}/${dir}/${name}.tflite" ${sha256} "Arm ML-Zoo")
endfunction()

# The TFLM reference kernels of the operators Vela leaves to the CPU in the audio models (VAD,
# KWS): what an app gets without CPU_OPS
set(_ALIF_ETHOS_DEFAULT_CPU_OPS Dequantize Quantize Neg L2Normalization CACHE INTERNAL "")

# alif_ethos_models(ACCELERATOR <Vela accelerator config> MODELS <model>[@<MRAM address>]...
#                   [CPU_OPS <operator>...])
#
# Compiles each ${DXRT_ETHOS_MODEL_DIR}/<model>.tflite with Vela for this core's NPU at build
# time and builds the models into the app, for EthosInferenceNode's "model" parameter. A model
# given an MRAM address isn't linked in: the NPU reads it in place, and flash.sh writes it there
# (the "<file>@<address>" lines of ${CMAKE_BINARY_DIR}/ethos/xip_images.txt, one per model).
#
# CPU_OPS names the TFLM reference kernels the interpreters register next to the Ethos-U
# operator, as their MicroMutableOpResolver Add<operator>() names: those of the operators Vela
# leaves to the CPU in these models ("CPU operators" in ethos/<model>/vela.log). Each kernel
# costs code space, linked in whether a model uses it or not. Without CPU_OPS: Dequantize,
# Quantize, Neg and L2Normalization; an empty CPU_OPS registers the Ethos-U operator alone.
function(alif_ethos_models)
    cmake_parse_arguments(PARSE_ARGV 0 arg "" "ACCELERATOR" "MODELS;CPU_OPS")
    if(NOT arg_ACCELERATOR OR NOT arg_MODELS)
        message(FATAL_ERROR "alif_ethos_models: ACCELERATOR and MODELS are required")
    endif()
    # A CPU_OPS keyword with no operators is a choice: none
    if(NOT DEFINED arg_CPU_OPS AND NOT "CPU_OPS" IN_LIST arg_KEYWORDS_MISSING_VALUES)
        set(arg_CPU_OPS ${_ALIF_ETHOS_DEFAULT_CPU_OPS})
    endif()
    list(JOIN arg_CPU_OPS "," cpu_ops)
    find_program(DXRT_VELA vela HINTS "$ENV{DXRT_VENV}/bin" "$ENV{WORKSPACE}/.venv/bin")
    if(NOT DXRT_VELA)
        message(FATAL_ERROR
            "alif_ethos_models: Vela not found (pip install -r packages/alif/requirements.txt), "
            "or set DXRT_VELA")
    endif()

    if("${DXRT_ETHOS_MODEL_DIR}" STREQUAL "")
        message(FATAL_ERROR
            "alif_ethos_models: DXRT_ETHOS_MODEL_DIR is empty: neither WORKSPACE nor "
            "DATAX_RT_FRAMEWORK_WORKSPACE is set (source the workspace's dxrt-setup.sh; the "
            "default is <workspace>/ethos_models), or configure with "
            "-DDXRT_ETHOS_MODEL_DIR=<directory with the .tflite models>.")
    endif()

    # Vela's default vela.ini; its U55 system config suits both E8 U55s
    set(system_config Ethos_U55_High_End_Embedded)
    set(out_dir "${CMAKE_BINARY_DIR}/ethos")
    set(specs "")
    set(vela_outputs "")
    set(xip_lines "")
    foreach(model IN LISTS arg_MODELS)
        string(REPLACE "@" ";" parts "${model}")
        list(GET parts 0 name)
        set(placement rodata)
        list(LENGTH parts n)
        if(n GREATER 1)
            list(GET parts 1 placement)
        endif()
        set(tflite "${DXRT_ETHOS_MODEL_DIR}/${name}.tflite")
        if(NOT EXISTS "${tflite}")
            message(FATAL_ERROR
                "alif_ethos_models: ${tflite} not found. Stage the model's .tflite in "
                "DXRT_ETHOS_MODEL_DIR (default \$WORKSPACE/ethos_models), e.g. from the NNE drop's "
                "model/ directory.")
        endif()
        set(model_dir "${out_dir}/${name}")
        # Vela's log is redirected into it, and Makefile generators don't create output directories
        file(MAKE_DIRECTORY "${model_dir}")
        set(vela_tflite "${model_dir}/${name}_vela.tflite")
        set(summary "${model_dir}/${name}_summary_${system_config}.csv")
        add_custom_command(
            OUTPUT "${vela_tflite}" "${summary}"
            COMMAND "${DXRT_VELA}" "${tflite}" --output-dir "${model_dir}"
                --accelerator-config ${arg_ACCELERATOR} --system-config ${system_config}
                --memory-mode Shared_Sram > "${model_dir}/vela.log"
            DEPENDS "${tflite}"
            COMMENT "Vela: ${name} for ${arg_ACCELERATOR}"
            VERBATIM
        )
        list(APPEND vela_outputs "${vela_tflite}" "${summary}")
        list(APPEND specs "${name}|${vela_tflite}|${summary}|${placement}")
        if(placement STREQUAL "rodata")
            # The table #includes the model's bytes from <vela .tflite>.inc
            generate_inc_file_for_target(app "${vela_tflite}" "${vela_tflite}.inc")
        else()
            string(APPEND xip_lines "${vela_tflite}@${placement}\n")
        endif()
    endforeach()

    file(MAKE_DIRECTORY "${out_dir}")
    file(WRITE "${out_dir}/xip_images.txt" "${xip_lines}")
    set(table "${out_dir}/ethos_models.cpp")
    add_custom_command(
        OUTPUT "${table}"
        COMMAND "${DXRT_PYTHON_EXECUTABLE}" -I "${_ALIF_ETHOS_GEN_SCRIPT}" "${table}"
            "--cpu-ops=${cpu_ops}" ${specs}
        DEPENDS ${vela_outputs} "${_ALIF_ETHOS_GEN_SCRIPT}"
        COMMENT "Ethos-U model table (CPU operators: ${cpu_ops})"
        VERBATIM
    )
    # app is defined in another directory, which doesn't see this one's custom command outputs
    add_custom_target(alif_ethos_models DEPENDS "${table}")
    add_dependencies(app alif_ethos_models)
    set_source_files_properties("${table}" TARGET_DIRECTORY app PROPERTIES GENERATED TRUE)
    target_sources(app PRIVATE "${table}")
endfunction()
