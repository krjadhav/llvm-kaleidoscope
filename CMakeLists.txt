cmake_minimum_required(VERSION 3.20)
project(kaleidoscope VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# Homebrew's LLVMConfigVersion.cmake only accepts an exact major.minor pin.
find_package(LLVM 23.1.7 REQUIRED CONFIG)
message(STATUS "Found LLVM ${LLVM_PACKAGE_VERSION}")

add_library(kal STATIC
  src/lexer/Lexer.cpp
  src/ast/Printer.cpp
  src/parser/Parser.cpp
)
target_include_directories(kal PUBLIC src)
target_compile_options(kal PRIVATE -Wall -Wextra -Wpedantic -Werror)

add_executable(kaleidoscope src/driver/main.cpp)
target_link_libraries(kaleidoscope PRIVATE kal)
target_compile_definitions(kaleidoscope PRIVATE KAL_VERSION="${PROJECT_VERSION}")
target_compile_options(kaleidoscope PRIVATE -Wall -Wextra -Wpedantic -Werror)
