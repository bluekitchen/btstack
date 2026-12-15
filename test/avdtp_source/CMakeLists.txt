cmake_minimum_required (VERSION 3.5)
project(avdtp-source-test)

# pkgconfig
find_package(PkgConfig REQUIRED)

# CppuTest
pkg_check_modules(CPPUTEST REQUIRED cpputest)
include_directories(${CPPUTEST_INCLUDE_DIRS})
link_directories(${CPPUTEST_LIBRARY_DIRS})
link_libraries(${CPPUTEST_LIBRARIES})

# set include paths
include_directories(..)
include_directories(../../src)
include_directories(${CMAKE_CURRENT_BINARY_DIR})

add_compile_options(-fsanitize=address,undefined)
add_link_options(   -fsanitize=address,undefined)
add_definitions(    -DHAVE_ASSERT)

set(SOURCES
        ../../src/btstack_util.c
        ../../src/hci_dump.c
        ../../src/classic/avdtp_source.c
)

add_library(btstack STATIC ${SOURCES})

add_executable(avdtp_source_test avdtp_source_test.cpp)
target_link_libraries(avdtp_source_test btstack)
