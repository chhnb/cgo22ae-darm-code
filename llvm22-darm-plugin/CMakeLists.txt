cmake_minimum_required(VERSION 3.20)
project(DARM_LLVM22 LANGUAGES CXX C)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

find_package(LLVM REQUIRED CONFIG)
message(STATUS "Found LLVM ${LLVM_PACKAGE_VERSION} for DARM LLVM 22 port")

separate_arguments(LLVM_DEFINITIONS_LIST NATIVE_COMMAND ${LLVM_DEFINITIONS})
add_definitions(${LLVM_DEFINITIONS_LIST})
include_directories(SYSTEM ${LLVM_INCLUDE_DIRS})

if(NOT LLVM_ENABLE_RTTI)
  add_compile_options(-fno-rtti)
endif()

set(DARM_SOURCES
  src/CFMelder.cpp
  src/CFMelderUtils.cpp
  src/InstructionMatch.cpp
  src/RegionAnalyzer.cpp
  src/RegionMelder.cpp
  src/RegionReplicator.cpp
)

add_library(DARM_LLVM22 MODULE ${DARM_SOURCES})
target_include_directories(DARM_LLVM22 PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
set_target_properties(DARM_LLVM22 PROPERTIES
  OUTPUT_NAME "DARM_LLVM22"
  PREFIX "lib"
)
if(UNIX AND NOT APPLE)
  target_link_options(DARM_LLVM22 PRIVATE -Wl,--allow-shlib-undefined)
endif()
