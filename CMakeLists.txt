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
    src/ncs_analysis.c
    src/ncs_audit.c
    src/ncs_binary.c
    src/ncs_bit_reader.c
    src/ncs_containers.c
    src/ncs_correlate.c
    src/ncs_cross_file_analysis.c
    src/ncs_deep_parse.c
    src/ncs_field_decoder.c
    src/ncs_field_hashes.c
    src/ncs_field_hashes_generated.c
    src/ncs_final_output.c
    src/ncs_game_object_decoder.c
    src/ncs_io.c
    src/ncs_lookup_table.c
    src/ncs_object_decode.c
    src/ncs_parser.c
    src/ncs_parts.c
    src/ncs_sections.c
    src/ncs_structure.c
    src/ncs_tag_sizes.c
    src/ncs_tag_x.c
    src/ncs_tree.c
    src/ncs_tsv_output.c
)

# Build libncs as a static library
add_library(ncs STATIC ${LIBNCS_SOURCES})

# Main CLI executable
add_executable(ncs-cli src/main.c)
target_link_libraries(ncs-cli ncs)
set_target_properties(ncs-cli PROPERTIES OUTPUT_NAME ncs)

# TAG_X test program
add_executable(test_tag_x src/test_tag_x.c)
target_link_libraries(test_tag_x ncs)

# Directory analysis program
add_executable(ncs_analyze_dir src/ncs_analyze_dir.c)
target_link_libraries(ncs_analyze_dir ncs)

# Lookup mapping debug tool
add_executable(debug_lookup_mapping src/debug_lookup_mapping.c)
target_link_libraries(debug_lookup_mapping ncs)

# Lookup table dump tool
add_executable(dump_lookup_table src/dump_lookup_table.c)
target_link_libraries(dump_lookup_table ncs)

# Formula verification tool
add_executable(verify_formula src/verify_formula.c)
target_link_libraries(verify_formula ncs)

# Formula variant analyzer
add_executable(analyze_formula_variants src/analyze_formula_variants.c)
target_link_libraries(analyze_formula_variants ncs)

# String index checker
add_executable(check_string_index src/check_string_index.c)
target_link_libraries(check_string_index ncs)

# Installation
install(TARGETS ncs-cli test_tag_x ncs_analyze_dir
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
