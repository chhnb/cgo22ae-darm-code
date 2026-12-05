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
  RegionAnalyzer.cpp
  RegionMelder.cpp
  RegionReplicator.cpp

  ADDITIONAL_HEADER_DIRS
  ${LLVM_MAIN_INCLUDE_DIR}/llvm/Transforms
  ${LLVM_MAIN_INCLUDE_DIR}/llvm/Transforms/CFMelder

  DEPENDS
  intrinsics_gen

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

