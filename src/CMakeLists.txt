cmake_minimum_required(VERSION 3.16)
find_package(deal.II REQUIRED)
deal_ii_initialize_cached_variables()
project(dealii_web CXX)

add_executable(solver main.cc step3.cc step6.cc step8.cc step15.cc step23.cc step26.cc step38.cc)
deal_ii_setup_target(solver)
target_link_options(solver PRIVATE
  -O3 -fwasm-exceptions
  -sMODULARIZE=1 -sEXPORT_NAME=createSolver -sENVIRONMENT=worker,node
  -sALLOW_MEMORY_GROWTH=1 -sSTACK_SIZE=1MB
  -sEXPORTED_FUNCTIONS=_start,_next,_error_text,_points,_points_size,_values,_values_size,_vectors,_vectors_size,_quads,_quads_size,_lines,_lines_size,_stats,_stats_size
  -sEXPORTED_RUNTIME_METHODS=HEAPF32,HEAPF64,HEAPU32,UTF8ToString
  --no-entry)
