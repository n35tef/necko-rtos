cmake_minimum_required(VERSION 3.22)

project(necko-rtos LANGUAGES C)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Debug")
endif()

set(BLACKPILL_DIR "${CMAKE_CURRENT_SOURCE_DIR}/blackpill-project")
set(BLACKPILL_CONFIG_DIR "${CMAKE_CURRENT_SOURCE_DIR}/board")

add_subdirectory(${BLACKPILL_DIR} blackpill-project)

add_executable(necko-rtos
    src/main.c
    src/os_kernel.c
)
target_include_directories(necko-rtos PRIVATE
    inc
    ${BLACKPILL_DIR}/Bsp/Inc/cpu
)

blackpill_add_firmware(necko-rtos)
