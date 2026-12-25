cmake_minimum_required(VERSION 3.16)

project(lightfeather_ui VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)
    add_compile_options(/W4 /permissive-)
else()
    add_compile_options(-Wall -Wextra -pedantic)
endif()

add_library(lightfeather_ui STATIC
    include/lightfeather_ui.h
    src/lightfeather_ui.cpp
    src/lightfeather_font.cpp
)

target_include_directories(lightfeather_ui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(lightfeather_ui PUBLIC lightfeather_input lightfeather_renderer)
if(WIN32)
    target_link_libraries(lightfeather_ui PUBLIC dwrite)
endif()
