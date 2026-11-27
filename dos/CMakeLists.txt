cmake_minimum_required(VERSION 3.16)
project(dos_modern_edition CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
set(CMAKE_CXX_FLAGS_RELEASE "-O2")
add_compile_options(-Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers)

find_package(PkgConfig REQUIRED)
find_package(X11 REQUIRED)
find_package(Freetype REQUIRED)
find_package(PNG REQUIRED)
find_package(ZLIB REQUIRED)
find_package(OpenSSL REQUIRED)
find_package(Threads REQUIRED)

file(GLOB CORE_SRC src/core/*.cpp)
file(GLOB DGE_SRC src/dge/*.cpp)
file(GLOB UI_SRC src/ui/*.cpp)
file(GLOB WM_SRC src/wm/*.cpp)
file(GLOB SHELL_SRC src/shell/*.cpp)
file(GLOB APPS_SRC src/apps/*.cpp)

# libfreecas: the FreeCAS++ core (no graphics)
add_library(freecas STATIC ${CORE_SRC})
target_include_directories(freecas PUBLIC src/core)
target_link_libraries(freecas PUBLIC OpenSSL::SSL OpenSSL::Crypto ZLIB::ZLIB Threads::Threads)

# libdge: DOS Graphics Engine (software renderer + X11/headless presenters)
add_library(dge STATIC ${DGE_SRC})
target_include_directories(dge PUBLIC src/dge ${FREETYPE_INCLUDE_DIRS})
target_link_libraries(dge PUBLIC freecas Freetype::Freetype PNG::PNG ${X11_LIBRARIES} ${X11_Xext_LIB})

# libdesk: widgets, themes, compositor, shell and apps
add_library(desk STATIC ${UI_SRC} ${WM_SRC} ${SHELL_SRC} ${APPS_SRC})
target_include_directories(desk PUBLIC src src/ui src/wm src/shell src/apps)
target_link_libraries(desk PUBLIC dge)

if(EXISTS ${CMAKE_SOURCE_DIR}/src/main.cpp)
  add_executable(dos src/main.cpp)
  target_link_libraries(dos PRIVATE desk)
endif()

file(GLOB TEST_SRC tests/*.cpp)
add_executable(dos_tests ${TEST_SRC})
target_link_libraries(dos_tests PRIVATE desk)

enable_testing()
add_test(NAME dos_tests COMMAND dos_tests)
