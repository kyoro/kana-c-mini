cmake_minimum_required(VERSION 3.16)
# Build only what the benchmark needs. The library is used in place.
set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/../..")
set(COMPONENTS main)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(kana_c_bench)
