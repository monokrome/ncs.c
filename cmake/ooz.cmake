# CMake module to fetch and build ooz/oozlin (Oodle decompression library)
#
# This module fetches the appropriate ooz implementation based on platform:
#   - Windows: powzix/ooz (original implementation)
#   - Linux/macOS: synnfynn/oozlin (POSIX port)
#
# Usage:
#   include(cmake/ooz.cmake)
#   # This provides the 'ooz' target
#
# Variables:
#   OOZ_FOUND       - True if ooz was successfully configured
#   OOZ_INCLUDE_DIR - Include directory
#   OOZ_LIBRARY     - The ooz library target

include(FetchContent)

if(WIN32)
    # Windows: Use original ooz
    FetchContent_Declare(
        ooz
        GIT_REPOSITORY https://github.com/powzix/ooz.git
        GIT_TAG        master
        GIT_SHALLOW    TRUE
    )
    set(OOZ_REPO_NAME "ooz")
else()
    # Linux/macOS: Use oozlin (POSIX port)
    FetchContent_Declare(
        ooz
        GIT_REPOSITORY https://github.com/synnfynn/oozlin.git
        GIT_TAG        main
        GIT_SHALLOW    TRUE
    )
    set(OOZ_REPO_NAME "oozlin")
endif()

FetchContent_GetProperties(ooz)
if(NOT ooz_POPULATED)
    message(STATUS "Fetching ${OOZ_REPO_NAME}...")
    FetchContent_Populate(ooz)

    set(OOZ_SOURCE_DIR ${ooz_SOURCE_DIR})
    set(OOZ_BINARY_DIR ${ooz_BINARY_DIR})

    # Source files for ooz/oozlin
    set(OOZ_SOURCES
        ${OOZ_SOURCE_DIR}/kraken.cpp
        ${OOZ_SOURCE_DIR}/lzna.cpp
        ${OOZ_SOURCE_DIR}/bitknit.cpp
        ${OOZ_SOURCE_DIR}/huff.cpp
        ${OOZ_SOURCE_DIR}/kraken_bits.cpp
        ${OOZ_SOURCE_DIR}/leviathan.cpp
        ${OOZ_SOURCE_DIR}/mermaid.cpp
        ${OOZ_SOURCE_DIR}/utilities.cpp
    )

    # Check if source files exist
    foreach(src ${OOZ_SOURCES})
        if(NOT EXISTS ${src})
            message(WARNING "ooz source file not found: ${src}")
            set(OOZ_FOUND FALSE)
            return()
        endif()
    endforeach()

    # Create ooz library
    add_library(ooz STATIC ${OOZ_SOURCES})

    # ooz is C++ code
    set_target_properties(ooz PROPERTIES
        CXX_STANDARD 11
        CXX_STANDARD_REQUIRED ON
        POSITION_INDEPENDENT_CODE ON
    )

    # Include directories
    target_include_directories(ooz PUBLIC ${OOZ_SOURCE_DIR})

    # Platform-specific settings
    if(WIN32)
        if(MSVC)
            target_compile_options(ooz PRIVATE /W0)
        endif()
    else()
        # Linux/macOS: oozlin may need -ldl for dynamic loading
        target_link_libraries(ooz PRIVATE ${CMAKE_DL_LIBS})
        # Suppress warnings from third-party code
        target_compile_options(ooz PRIVATE -w)
    endif()

    set(OOZ_FOUND TRUE)
    set(OOZ_INCLUDE_DIR ${OOZ_SOURCE_DIR})
    set(OOZ_LIBRARY ooz)

    message(STATUS "${OOZ_REPO_NAME} library configured from ${OOZ_SOURCE_DIR}")
endif()
