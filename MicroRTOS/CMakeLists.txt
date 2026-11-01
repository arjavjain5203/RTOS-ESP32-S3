cmake_minimum_required(VERSION 3.20)
project(MicroRTOS LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

add_library(micrortos_ready STATIC kernel/ready.c)
target_include_directories(micrortos_ready PUBLIC kernel)
target_compile_options(micrortos_ready PRIVATE -Wall -Wextra -Werror)

include(CTest)

if(BUILD_TESTING)
    add_executable(test_ready tests/host/test_ready.c)
    target_link_libraries(test_ready PRIVATE micrortos_ready)
    target_compile_options(test_ready PRIVATE -Wall -Wextra -Werror)

    foreach(case IN ITEMS H01 H02 H03 H04)
        add_test(NAME "${case}" COMMAND test_ready "${case}")
    endforeach()
endif()
