cmake_minimum_required(VERSION 3.20)

project(RTOS_extension VERSION 1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(APP_SOURCES
    src/main.c
)

add_executable(${PROJECT_NAME} ${APP_SOURCES})

target_include_directories(${PROJECT_NAME} PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

add_subdirectory(lib/FreeRTOS)
target_link_libraries(${PROJECT_NAME} PRIVATE FreeRTOS)