cmake_minimum_required(VERSION 3.10)
project(ncs C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# Compiler flags - different for MSVC vs GCC/Clang
if(MSVC)
    # MSVC flags
    set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} /W3")
    set(CMAKE_C_FLAGS_DEBUG "/Od /Zi")
    set(CMAKE_C_FLAGS_RELEASE "/O2")
else()
    # GCC/Clang flags
    set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -Wall -Wextra")
    set(CMAKE_C_FLAGS_DEBUG "-g -O0")
    set(CMAKE_C_FLAGS_RELEASE "-O2")
endif()

# Include directories
include_directories(${CMAKE_SOURCE_DIR}/include)

# Library source files (all implementation, excluding main programs)
set(LIBNCS_SOURCES
    src/ncs_audit.c
    src/ncs_bit_reader.c
    src/ncs_io.c
    src/ncs_parser.c
    src/ncs_sections.c
)

# Build libncs as a static library
add_library(ncs STATIC ${LIBNCS_SOURCES})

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
    install(TARGETS ncs-shared
            LIBRARY DESTINATION lib)
endif()
