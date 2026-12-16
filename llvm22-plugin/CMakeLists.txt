cmake_minimum_required(VERSION 3.20)
project(CFMelderLLVM22 LANGUAGES CXX C)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

find_package(LLVM REQUIRED CONFIG)
message(STATUS "Found LLVM ${LLVM_PACKAGE_VERSION}")
message(STATUS "Using LLVMConfig.cmake in: ${LLVM_DIR}")

separate_arguments(LLVM_DEFINITIONS_LIST NATIVE_COMMAND ${LLVM_DEFINITIONS})
add_definitions(${LLVM_DEFINITIONS_LIST})
include_directories(SYSTEM ${LLVM_INCLUDE_DIRS})

if(NOT LLVM_ENABLE_RTTI)
  add_compile_options(-fno-rtti)
endif()

# HiGHS 1.10.0
set(HIGHS_INCLUDE_DIR "" CACHE PATH "Path to HiGHS include directory (containing Highs.h)")
set(HIGHS_LIBRARY "" CACHE FILEPATH "Path to libhighs.so or libhighs.a")
if(NOT HIGHS_INCLUDE_DIR OR NOT HIGHS_LIBRARY)
  find_path(HIGHS_INCLUDE_DIR NAMES Highs.h
    PATHS /home/chh/darm-toolchains/highs-1.10.0/usr/include/highs
          /usr/include/highs /usr/local/include/highs)
  find_library(HIGHS_LIBRARY NAMES highs
    PATHS /home/chh/darm-toolchains/highs-1.10.0/usr/lib/x86_64-linux-gnu
          /usr/lib/x86_64-linux-gnu /usr/local/lib)
endif()
if(NOT HIGHS_INCLUDE_DIR OR NOT HIGHS_LIBRARY)
  message(FATAL_ERROR "HiGHS not found! Pass -DHIGHS_INCLUDE_DIR=... -DHIGHS_LIBRARY=...")
endif()
message(STATUS "Found HiGHS headers: ${HIGHS_INCLUDE_DIR}")
message(STATUS "Found HiGHS library: ${HIGHS_LIBRARY}")

set(CFMELDER_SOURCES
  src/CFMelder.cpp
  src/CFMelderUtils.cpp
  src/DARMCostModel.cpp
  src/DDGB2BMelder.cpp
  src/DispatchPoint.cpp
  src/FullILPSolver.cpp
  src/InstructionMatch.cpp
  src/RegionAnalyzer.cpp
  src/RegionMelder.cpp
  src/RegionReplicator.cpp
)

add_library(CFMelder MODULE ${CFMELDER_SOURCES})
target_include_directories(CFMelder PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/src
  ${HIGHS_INCLUDE_DIR}
)
target_link_libraries(CFMelder PRIVATE ${HIGHS_LIBRARY} pthread)
set_target_properties(CFMelder PROPERTIES
  OUTPUT_NAME "CFMelder"
  PREFIX "lib"
)
# On Linux, allow undefined symbols resolved by opt/clang host binary
if(UNIX AND NOT APPLE)
  target_link_options(CFMelder PRIVATE -Wl,--allow-shlib-undefined)
endif()
