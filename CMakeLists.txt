cmake_minimum_required(VERSION 3.20)
project(kaleidoscope VERSION 0.9.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# Homebrew's LLVMConfigVersion.cmake only accepts an exact major.minor pin.
find_package(LLVM 23.1.7 REQUIRED CONFIG)
message(STATUS "Found LLVM ${LLVM_PACKAGE_VERSION}")

llvm_map_components_to_libnames(LLVM_LIBS
  Core
  Support
  Analysis
  Passes
  InstCombine
  ScalarOpts
  TransformUtils
  native
  OrcJIT
  ExecutionEngine
)

add_library(kal STATIC
  src/lexer/Lexer.cpp
  src/ast/Printer.cpp
  src/parser/Parser.cpp
  src/codegen/CodeGen.cpp
  src/codegen/Optimizer.cpp
  src/grad/Reverse.cpp
  src/jit/JIT.cpp
  src/runtime/Builtins.cpp
  src/driver/Repl.cpp
)
target_include_directories(kal PUBLIC src)
target_include_directories(kal SYSTEM PUBLIC ${LLVM_INCLUDE_DIRS})
target_compile_options(kal PRIVATE -Wall -Wextra -Wpedantic -Werror)
target_link_libraries(kal PUBLIC ${LLVM_LIBS})

add_executable(kaleidoscope
  src/driver/main.cpp
)
# Export builtins (putchard, printd, now) for the JIT's process search.
set_target_properties(kaleidoscope PROPERTIES ENABLE_EXPORTS ON)
target_compile_definitions(kaleidoscope PRIVATE KAL_LLC="${LLVM_TOOLS_BINARY_DIR}/llc" KAL_VERSION="${PROJECT_VERSION}")
target_compile_options(kaleidoscope PRIVATE -Wall -Wextra -Wpedantic -Werror)
target_link_libraries(kaleidoscope PRIVATE kal)

add_executable(kal-bench bench/measure.cpp)
target_compile_options(kal-bench PRIVATE -Wall -Wextra -Wpedantic -Werror)
target_link_libraries(kal-bench PRIVATE kal)

add_executable(kal-order bench/mem2reg_order.cpp)
target_compile_options(kal-order PRIVATE -Wall -Wextra -Wpedantic -Werror)
target_link_libraries(kal-order PRIVATE kal)
