cmake_minimum_required(VERSION 3.14)  # 3.14 required for FetchContent
project(ncs C CXX)  # CXX needed for ooz

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Compiler flags - different for MSVC vs GCC/Clang
if(MSVC)
    # MSVC flags
    set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} /W3")
    set(CMAKE_C_FLAGS_DEBUG "/Od /Zi /DDEBUG")
    set(CMAKE_C_FLAGS_RELEASE "/O2 /DNDEBUG")
else()
    # GCC/Clang flags
    set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -Wall -Wextra")
    set(CMAKE_C_FLAGS_DEBUG "-g -O0 -DDEBUG")
    set(CMAKE_C_FLAGS_RELEASE "-O3 -DNDEBUG")
endif()

# Option to force-enable audit features in release builds
option(NCS_ENABLE_AUDIT "Enable audit features even in release builds" OFF)
if(NCS_ENABLE_AUDIT)
    add_compile_definitions(NCS_ENABLE_AUDIT)
endif()

# Option to enable libooz compression support (ON by default)
option(NCS_USE_LIBOOZ "Enable Oodle decompression via libooz" ON)
if(NCS_USE_LIBOOZ)
    include(${CMAKE_SOURCE_DIR}/cmake/ooz.cmake)
    if(OOZ_FOUND)
        add_compile_definitions(NCS_USE_LIBOOZ)
        message(STATUS "Oodle decompression enabled via libooz")
    else()
        message(WARNING "libooz not found, Oodle decompression disabled")
        set(NCS_USE_LIBOOZ OFF)
    endif()
endif()

# Include directories
include_directories(${CMAKE_SOURCE_DIR}/include)

# Library source files (all implementation, excluding main programs)
set(LIBNCS_SOURCES
    src/ncs_audit.c
    src/ncs_bit_reader.c
    src/ncs_compress.c
    src/ncs_compress_ooz.cpp
    src/ncs_compress_oodle_native.c
    src/ncs_compress_oodle_exec.c
    src/ncs_decoder.c
    src/ncs_decompress_reader.c
    src/ncs_io.c
    src/ncs_parser.c
    src/ncs_sections.c
    src/ncs_stream_parser.c
    src/ncs_stream_reader.c
    src/ncs_types.c
)

# Build libncs as a static library
add_library(ncs STATIC ${LIBNCS_SOURCES})

# Link against ooz if enabled
if(NCS_USE_LIBOOZ AND OOZ_FOUND)
    target_link_libraries(ncs PUBLIC ooz)
endif()

# Link against libdl for dynamic library loading (native Oodle provider)
if(NOT WIN32)
    target_link_libraries(ncs PUBLIC ${CMAKE_DL_LIBS})
endif()

# Main CLI executable
add_executable(ncs-cli src/main.c)
target_link_libraries(ncs-cli ncs)
set_target_properties(ncs-cli PROPERTIES OUTPUT_NAME ncs)

# Installation
install(TARGETS ncs-cli
        RUNTIME DESTINATION bin)

install(TARGETS ncs
        ARCHIVE DESTINATION lib)

install(FILES include/ncs.h
        DESTINATION include)

# Optional: build shared library
option(BUILD_SHARED_LIBS "Build shared library" OFF)
if(BUILD_SHARED_LIBS)
    add_library(ncs-shared SHARED ${LIBNCS_SOURCES})
    set_target_properties(ncs-shared PROPERTIES OUTPUT_NAME ncs)
    if(NCS_USE_LIBOOZ AND OOZ_FOUND)
        target_link_libraries(ncs-shared PUBLIC ooz)
    endif()
    install(TARGETS ncs-shared
            LIBRARY DESTINATION lib)
endif()

# Install compression header
install(FILES include/ncs_compress.h include/ncs_stream.h
        DESTINATION include)

# Testing
enable_testing()

# Unit tests (no mocking)
add_executable(ncs-tests tests/test_main.c)
target_link_libraries(ncs-tests ncs)
target_include_directories(ncs-tests PRIVATE ${CMAKE_SOURCE_DIR}/tests)
add_test(NAME ncs-tests COMMAND ncs-tests)

# Mock tests (with linker wrapping for dependency injection)
if(NOT WIN32)
    add_executable(ncs-tests-mock tests/test_mocks_main.c)
    target_link_libraries(ncs-tests-mock ncs)
    target_include_directories(ncs-tests-mock PRIVATE ${CMAKE_SOURCE_DIR}/tests)

    # Wrap functions for mocking
    target_link_options(ncs-tests-mock PRIVATE
        -Wl,--wrap=dlopen
        -Wl,--wrap=dlsym
        -Wl,--wrap=dlclose
        -Wl,--wrap=dlerror
        -Wl,--wrap=system
    )

    # Note: Kraken_Decompress is C++ and difficult to wrap via linker.
    # Ooz decompress tests are skipped in mock suite; detection tests still work.

    add_test(NAME ncs-tests-mock COMMAND ncs-tests-mock)
endif()
