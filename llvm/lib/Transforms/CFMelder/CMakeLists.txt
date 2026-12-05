# If we don't need RTTI or EH, there's no reason to export anything
# from the hello plugin.
# if( NOT LLVM_REQUIRES_RTTI )
#   if( NOT LLVM_REQUIRES_EH )
#       set(LLVM_EXPORTED_SYMBOL_FILE ${CMAKE_CURRENT_SOURCE_DIR}/CFMerger.exports)
#   endif()
# endif()

# if(WIN32 OR CYGWIN)
#   set(LLVM_LINK_COMPONENTS Core Support)
# endif()

# add_llvm_library( LLVMCFMelderPlugin MODULE BUILDTREE_ONLY
#     CFMelder.cpp
#     CFAnalyzer.cpp
#     CFMelderUtils.cpp 
#     InstructionMatch.cpp

#   DEPENDS
#   intrinsics_gen
#   PLUGIN_TOOL
#   opt
#   )

option(DARM_WITH_HIGHS "Enable built-in HiGHS C++ MILP solver in CFMelder" ON)

set(DARM_HIGHS_ENABLED FALSE)
if(DARM_WITH_HIGHS)
  find_package(HIGHS QUIET HINTS /opt/homebrew/opt/highs /usr/local/opt/highs)
  if(HIGHS_FOUND AND TARGET highs::highs)
    set(DARM_HIGHS_ENABLED TRUE)
    message(STATUS "CFMelder: DARM_WITH_HIGHS=ON (found HiGHS ${HIGHS_VERSION})")
  else()
    message(STATUS "CFMelder: HiGHS not found; auto-disabling DARM_WITH_HIGHS (main path falls back to LagFlow)")
    set(DARM_WITH_HIGHS OFF CACHE BOOL "Enable built-in HiGHS C++ MILP solver in CFMelder" FORCE)
  endif()
endif()

add_llvm_component_library(LLVMCFMelder
  CFMelder.cpp
  CFMelderUtils.cpp
  DARMCostModel.cpp
  DDGB2BMelder.cpp
  DispatchPoint.cpp
  FullILPSolver.cpp
  InstructionMatch.cpp
  MultiWayMelder.cpp
  RegionAnalyzer.cpp
  RegionMelder.cpp
  RegionReplicator.cpp

  ADDITIONAL_HEADER_DIRS
  ${LLVM_MAIN_INCLUDE_DIR}/llvm/Transforms
  ${LLVM_MAIN_INCLUDE_DIR}/llvm/Transforms/CFMelder



  DEPENDS
  intrinsics_gen
  # CFMelder.cpp includes the generated llvm/Frontend/OpenMP/OMP.h.inc.
  omp_gen

  LINK_COMPONENTS
  Analysis
  Core
  InstCombine
  Scalar
  Support
  )

if(DARM_HIGHS_ENABLED)
  target_compile_definitions(LLVMCFMelder PRIVATE DARM_HAVE_HIGHS=1)
  target_link_libraries(LLVMCFMelder PRIVATE highs::highs)
endif()

