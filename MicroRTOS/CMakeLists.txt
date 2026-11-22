cmake_minimum_required(VERSION 3.20)
project(MicroRTOS LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

add_library(micrortos_ready STATIC kernel/ready.c)
target_include_directories(micrortos_ready PUBLIC kernel)
target_compile_options(micrortos_ready PRIVATE -Wall -Wextra -Werror)

add_library(micrortos_kernel STATIC kernel/task.c kernel/ipc.c)
target_include_directories(micrortos_kernel PUBLIC include PRIVATE kernel)
target_link_libraries(micrortos_kernel PUBLIC micrortos_ready)
target_compile_options(micrortos_kernel PRIVATE -Wall -Wextra -Werror)

if(MICRORTOS_ESP32S3)
    foreach(target IN ITEMS micrortos_ready micrortos_kernel)
        target_compile_options("${target}" PRIVATE
            -mabi=call0 -ffreestanding -ffunction-sections -fdata-sections
        )
    endforeach()
    add_subdirectory(boards/esp32s3)
endif()

include(CTest)

if(BUILD_TESTING)
    add_executable(test_ready tests/host/test_ready.c)
    target_link_libraries(test_ready PRIVATE micrortos_ready)
    target_compile_options(test_ready PRIVATE -Wall -Wextra -Werror)

    foreach(case IN ITEMS H01 H02 H03 H04)
        add_test(NAME "${case}" COMMAND test_ready "${case}")
    endforeach()
    target_compile_definitions(micrortos_kernel PRIVATE MICRORTOS_HOST_TEST)
    add_executable(test_task tests/host/test_task.c tests/host/port_test.c)
    target_link_libraries(test_task PRIVATE micrortos_kernel)
    target_compile_options(test_task PRIVATE -Wall -Wextra -Werror)

    foreach(case IN ITEMS H05 H06)
        add_test(NAME "${case}" COMMAND test_task "${case}")
    endforeach()

    add_executable(test_ipc tests/host/test_ipc.c tests/host/port_test.c)
    target_link_libraries(test_ipc PRIVATE micrortos_kernel)
    target_compile_options(test_ipc PRIVATE -Wall -Wextra -Werror)

    foreach(case IN ITEMS H07 H08 H09)
        add_test(NAME "${case}" COMMAND test_ipc "${case}")
    endforeach()
endif()
