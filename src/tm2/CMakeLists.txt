# License: Apache 2.0. See LICENSE file in root directory.
# Copyright(c) 2019 Intel Corporation. All Rights Reserved.
target_sources(${LRS_TARGET}
    PRIVATE
        "${CMAKE_CURRENT_LIST_DIR}/tm-boot.h"
        "${CMAKE_CURRENT_LIST_DIR}/tm-device.h"
        "${CMAKE_CURRENT_LIST_DIR}/tm-info.h"
        "${CMAKE_CURRENT_LIST_DIR}/tm-device.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/tm-info.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/t265-messages.h"
)

# T265 receives vendor boot firmware into volatile memory at power-on.
set(T265_FIRMWARE_FILE "" CACHE FILEPATH "Local target-0.2.0.951.mvcmd; downloaded when unset")
set(version "0.2.0.951")
set(version_commas "0,2,0,951")
set(sha1 "c3940ccbb0e3045603e4aceaa2d73427f96e24bc")
set(symbol "target")
set(SYMBOL "TARGET")
set(_fw_dir "${CMAKE_CURRENT_BINARY_DIR}/common/fw")
file(MAKE_DIRECTORY "${_fw_dir}")
if(T265_FIRMWARE_FILE)
    get_filename_component(binary "${T265_FIRMWARE_FILE}" ABSOLUTE)
else()
    set(binary "${_fw_dir}/target-${version}.mvcmd")
    if(NOT EXISTS "${binary}")
        file(DOWNLOAD "https://librealsense.realsenseai.com/Releases/TM2/FW/target/${version}/target-${version}.mvcmd"
            "${binary}" EXPECTED_HASH "SHA1=${sha1}" TLS_VERIFY ON STATUS _status)
        list(GET _status 0 _code)
        if(NOT _code EQUAL 0)
            message(FATAL_ERROR "Cannot download T265 boot firmware: ${_status}; provide T265_FIRMWARE_FILE")
        endif()
    endif()
endif()
file(SHA1 "${binary}" _actual_sha1)
if(NOT _actual_sha1 STREQUAL sha1)
    message(FATAL_ERROR "T265 boot firmware hash mismatch")
endif()
string(REPLACE "\\" "/" binary_escaped "${binary}")
configure_file("${CMAKE_CURRENT_LIST_DIR}/firmware/target.h.in" "${_fw_dir}/target.h" @ONLY)
if(MSVC)
    configure_file("${CMAKE_CURRENT_LIST_DIR}/firmware/target.rc.in" "${_fw_dir}/target.rc" @ONLY)
    if(BUILD_SHARED_LIBS)
        target_sources(${LRS_TARGET} PRIVATE "${_fw_dir}/target.rc")
    else()
        # Resource-only library members are not extracted by the Windows linker.
        set(_fw_install_dir "${CMAKE_INSTALL_DATADIR}/librealsense2/firmware")
        target_sources(${LRS_TARGET} INTERFACE
            "$<BUILD_INTERFACE:${_fw_dir}/target.rc>"
            "$<INSTALL_INTERFACE:$<INSTALL_PREFIX>/${_fw_install_dir}/target.rc>")
        target_include_directories(${LRS_TARGET} INTERFACE
            "$<INSTALL_INTERFACE:${_fw_install_dir}>")
        set(_build_binary_escaped "${binary_escaped}")
        set(binary_escaped "target-${version}.mvcmd")
        configure_file("${CMAKE_CURRENT_LIST_DIR}/firmware/target.rc.in" "${_fw_dir}/target-installed.rc" @ONLY)
        set(binary_escaped "${_build_binary_escaped}")
        install(FILES "${_fw_dir}/target-installed.rc" DESTINATION "${_fw_install_dir}"
            RENAME target.rc COMPONENT LegacyT265Firmware)
        install(FILES "${binary}" DESTINATION "${_fw_install_dir}"
            RENAME "target-${version}.mvcmd" COMPONENT LegacyT265Firmware)
    endif()
else()
    configure_file("${CMAKE_CURRENT_LIST_DIR}/firmware/target.c.in" "${_fw_dir}/target.c" @ONLY)
    target_sources(${LRS_TARGET} PRIVATE "${_fw_dir}/target.c")
endif()
target_include_directories(${LRS_TARGET} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
target_compile_definitions(${LRS_TARGET} PRIVATE WITH_TRACKING)
