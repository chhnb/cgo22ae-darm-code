set(LLVM_LINK_COMPONENTS
  Analysis
  AsmParser
  CFMelder
  Core
  Support
  )

add_llvm_unittest(DispatchPointTests DispatchPointTest.cpp)
target_include_directories(DispatchPointTests PRIVATE
  ${LLVM_MAIN_SRC_DIR}/lib/Transforms/CFMelder)
