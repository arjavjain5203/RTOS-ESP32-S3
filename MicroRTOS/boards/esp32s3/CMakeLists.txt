enable_language(ASM)

set(ESP_IDF_PATH "$ENV{IDF_PATH}" CACHE PATH "Path to ESP-IDF v5.4.2 sources")
if(NOT EXISTS "${ESP_IDF_PATH}/components/soc/esp32s3/register/soc/systimer_reg.h")
    message(FATAL_ERROR "Set ESP_IDF_PATH to the ESP-IDF v5.4.2 source directory")
endif()

set(idf_components "${ESP_IDF_PATH}/components")
set(linker_script "${CMAKE_CURRENT_SOURCE_DIR}/memory.ld")

add_executable(micrortos_firmware
    board.c
    ../../arch/xtensa/context.S
    ../../arch/xtensa/port.c
    ../../arch/xtensa/runtime.c
    ../../arch/xtensa/start.S
    ../../arch/xtensa/vectors.S
)
set_target_properties(micrortos_firmware PROPERTIES OUTPUT_NAME micrortos SUFFIX .elf)
set(MICRORTOS_DEMO preemptive CACHE STRING "Firmware workload")
set_property(CACHE MICRORTOS_DEMO PROPERTY STRINGS preemptive cooperative priority soak fault)
if(MICRORTOS_DEMO STREQUAL "cooperative")
    target_sources(micrortos_firmware PRIVATE ../../tests/board/cooperative.c)
    target_compile_definitions(micrortos_firmware PRIVATE MICRORTOS_COOPERATIVE)
elseif(MICRORTOS_DEMO STREQUAL "preemptive")
    set(MICRORTOS_DEMO_SECONDS 60 CACHE STRING "Number of one-second preemption checks")
    if(NOT MICRORTOS_DEMO_SECONDS MATCHES "^[1-9][0-9]*$" OR MICRORTOS_DEMO_SECONDS GREATER_EQUAL 4294967295)
        message(FATAL_ERROR "MICRORTOS_DEMO_SECONDS must be between 1 and 4294967294")
    endif()
    target_sources(micrortos_firmware PRIVATE
        ../../arch/xtensa/trace.c
        ../../examples/preemptive.c
    )
    target_compile_definitions(micrortos_firmware PRIVATE MICRORTOS_ENABLE_TRACE
        "MICRORTOS_DEMO_SECONDS=${MICRORTOS_DEMO_SECONDS}")
elseif(MICRORTOS_DEMO STREQUAL "priority")
    target_sources(micrortos_firmware PRIVATE ../../tests/board/priority.c)
elseif(MICRORTOS_DEMO STREQUAL "soak")
    set(MICRORTOS_SOAK_SECONDS 86400 CACHE STRING "Number of one-second soak checks")
    if(NOT MICRORTOS_SOAK_SECONDS MATCHES "^[1-9][0-9]*$" OR MICRORTOS_SOAK_SECONDS GREATER_EQUAL 4294967295)
        message(FATAL_ERROR "MICRORTOS_SOAK_SECONDS must be between 1 and 4294967294")
    endif()
    target_sources(micrortos_firmware PRIVATE ../../examples/soak.c)
    target_compile_definitions(micrortos_firmware PRIVATE
        "MICRORTOS_SOAK_SECONDS=${MICRORTOS_SOAK_SECONDS}")
elseif(MICRORTOS_DEMO STREQUAL "fault")
    target_sources(micrortos_firmware PRIVATE ../../tests/board/fault.c)
    target_compile_definitions(micrortos_kernel PRIVATE MICRORTOS_TEST_STACK_GUARD)
else()
    message(FATAL_ERROR "Unknown ESP32-S3 firmware workload: ${MICRORTOS_DEMO}")
endif()
target_include_directories(micrortos_firmware PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" ../../arch/xtensa ../../kernel)
target_link_libraries(micrortos_firmware PRIVATE micrortos_kernel)
target_include_directories(micrortos_firmware SYSTEM PRIVATE
    "${idf_components}/esp_common/include"
    "${idf_components}/soc/esp32s3/include"
    "${idf_components}/soc/esp32s3/register"
    "${idf_components}/xtensa/esp32s3/include"
)
target_compile_options(micrortos_firmware PRIVATE
    -mabi=call0 -ffreestanding -ffunction-sections -fdata-sections
    -Wall -Wextra -Werror
)
target_link_options(micrortos_firmware PRIVATE
    -mabi=call0 -nostdlib
    "LINKER:--gc-sections,-T,${linker_script},-Map,${CMAKE_CURRENT_BINARY_DIR}/micrortos.map"
)
set_property(TARGET micrortos_firmware APPEND PROPERTY LINK_DEPENDS "${linker_script}")

set(MICRORTOS_ESPTOOL "" CACHE FILEPATH "esptool 4.9 executable")
set(MICRORTOS_FLASH_SIZE 16MB CACHE STRING "SPI flash size for this module")
if(MICRORTOS_ESPTOOL)
    add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/micrortos.bin"
        COMMAND "${MICRORTOS_ESPTOOL}" --chip esp32s3 elf2image
                --flash_mode dio --flash_freq 40m --flash_size "${MICRORTOS_FLASH_SIZE}"
                -o "${CMAKE_CURRENT_BINARY_DIR}/micrortos.bin"
                "$<TARGET_FILE:micrortos_firmware>"
        DEPENDS micrortos_firmware
        VERBATIM
    )
    # The ESP32-S3 ROM loads the all-RAM image at the second-stage offset.
    file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/flash_args"
        CONTENT "0x0 micrortos.bin\n")
    add_custom_target(micrortos_image ALL DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/micrortos.bin")
    add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/flash.img"
        COMMAND "${MICRORTOS_ESPTOOL}" --chip esp32s3 merge_bin
                --fill-flash-size "${MICRORTOS_FLASH_SIZE}" -o flash.img @flash_args
        DEPENDS micrortos_image "${CMAKE_CURRENT_BINARY_DIR}/micrortos.bin"
                "${CMAKE_CURRENT_BINARY_DIR}/flash_args"
        WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
        VERBATIM
    )
    add_custom_target(micrortos_qemu_image DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/flash.img")
endif()
