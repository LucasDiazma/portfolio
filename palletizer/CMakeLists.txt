cmake_minimum_required(VERSION 3.13)
project(palletizer C)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
add_compile_definitions(_GNU_SOURCE)

find_package(PkgConfig REQUIRED)
pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2)
pkg_check_modules(SDL2TTF REQUIRED IMPORTED_TARGET SDL2_ttf)
pkg_check_modules(SDL2IMAGE REQUIRED IMPORTED_TARGET SDL2_image)
pkg_check_modules(CJSON REQUIRED IMPORTED_TARGET libcjson)

add_library(packing STATIC src/instance.c src/generator.c src/solvers.c)
target_include_directories(packing PUBLIC src)
target_compile_options(packing PRIVATE -Wall -Wextra)

add_executable(palletizer src/main.c src/ui.c src/achievements.c)
target_compile_options(palletizer PRIVATE -Wall -Wextra)
target_link_libraries(palletizer PRIVATE packing PkgConfig::SDL2 PkgConfig::SDL2TTF PkgConfig::SDL2IMAGE PkgConfig::CJSON)

add_executable(benchmark src/benchmark.c)
target_compile_options(benchmark PRIVATE -Wall -Wextra)
target_link_libraries(benchmark PRIVATE packing)

enable_testing()
add_executable(test_packing tests/test_packing.c)
target_link_libraries(test_packing PRIVATE packing)
add_test(NAME packing COMMAND test_packing)

add_executable(test_app tests/test_app.c src/ui.c src/achievements.c)
target_link_libraries(test_app PRIVATE packing PkgConfig::SDL2 PkgConfig::SDL2TTF PkgConfig::SDL2IMAGE PkgConfig::CJSON)
add_test(NAME app COMMAND test_app ${CMAKE_SOURCE_DIR}/assets)
