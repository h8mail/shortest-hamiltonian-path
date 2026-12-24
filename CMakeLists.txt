cmake_minimum_required(VERSION 3.16)
project(short_ham_path LANGUAGES C)

add_library(tsp STATIC
    search_api.h
    search_internal.h
    method_backtracking.c
    method_branch_and_bound.c
    method_combined_annealing.c
    method_utils.c
    path_validation.c
)

add_executable(short_ham_path main.c console.c graph_loader.c)
target_link_libraries(short_ham_path PRIVATE tsp)
set_target_properties(short_ham_path PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)

set_target_properties(tsp short_ham_path PROPERTIES
    C_STANDARD 11
    C_STANDARD_REQUIRED ON
    C_EXTENSIONS OFF
)
target_include_directories(tsp PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")

if(NOT MSVC)
    target_link_libraries(tsp PUBLIC m)
endif()
