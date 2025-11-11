cmake_minimum_required(VERSION 3.10)
project(gwatch CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED True)
set(CMAKE_BUILD_TYPE Debug) # Use Debug to make gwatch itself debuggable

# --- Find ElfUtils using pkg-config (more robust) ---

# 1. Find the pkg-config tool

find_package(PkgConfig REQUIRED)

# 2. Use pkg-config to find libdw and libelf (from elfutils)

# This populates ELFUTILS_INCLUDE_DIRS and ELFUTILS_LIBRARIES

pkg_check_modules(ELFUTILS REQUIRED libdw libelf)

# --- gwatch Utility ---

add_executable(gwatch
src/gwatch.cpp
src/cli.cpp
src/cli.h
src/tracer.cpp
src/tracer.h
src/symbolFinder.cpp
src/symbolFinder.h
)

# 3. Add the include directories found by pkg-config

target_include_directories(gwatch PRIVATE ${ELFUTILS_INCLUDE_DIRS})

# 4. Link gwatch against the libraries found by pkg-config

target_link_libraries(gwatch PRIVATE ${ELFUTILS_LIBRARIES})

# --- Test Target Program ---

# This is the program we will trace

add_executable(test_target
test/testTarget.cpp
)

# We MUST compile the target with -g for debug symbols

target_compile_options(test_target PRIVATE -g -O0 -no-pie)

# We also disable optimization (-O0) to ensure the global variable

# isn't optimized away.

# --- Test ---

# Add a custom target to run the test script

add_custom_target(run_tests
COMMAND ${CMAKE_SOURCE_DIR}/test/runTests.sh ${CMAKE_CURRENT_BINARY_DIR}
DEPENDS gwatch test_target
WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
COMMENT "Running integration tests..."
)

# Add an alias 'test'

add_custom_target(test ALIAS run_tests)