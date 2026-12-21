cmake_minimum_required(VERSION 3.20)

project(RTOS_extension VERSION 1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(APP_SOURCES
    src/main.c
    src/scheduler.c
    src/logger.c
    src/stack.c
)

# ---- FreeRTOS-Kernel configuration (must come before add_subdirectory) ----

# Heap implementation: 1-5 (heap_4 is a good general-purpose default)
set(FREERTOS_HEAP "4" CACHE STRING "" FORCE)

# Port: pick the one matching your target, e.g.
#   GCC_ARM_CM4F, GCC_ARM_CM3, GCC_ARM_CM7/r0p1, GCC_RISC_V, GCC_POSIX (host simulation)
set(FREERTOS_PORT "GCC_POSIX" CACHE STRING "" FORCE)

# Provides FreeRTOSConfig.h to the kernel (the kernel links against this target)
add_library(freertos_config INTERFACE)
target_include_directories(freertos_config INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"   # directory containing FreeRTOSConfig.h
)

add_subdirectory(lib/FreeRTOS-Kernel)

# ---- Application ----

add_executable(${PROJECT_NAME} ${APP_SOURCES})

target_compile_options(${PROJECT_NAME} PRIVATE
    -Wall
    -Wextra
    -Wsign-compare
)
target_include_directories(${PROJECT_NAME} PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(${PROJECT_NAME} PRIVATE freertos_kernel)
