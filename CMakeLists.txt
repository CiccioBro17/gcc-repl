cmake_minimum_required(VERSION 3.16)
project(gcc-repl VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(GCC_REPL_SANITIZE
       "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

if(GCC_REPL_SANITIZE)
  add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer -g)
  add_link_options(-fsanitize=address,undefined)
endif()

add_library(gcc_repl_core STATIC
  src/util/process.cpp
  src/util/temp_dir.cpp
  src/util/terminal.cpp
  src/languages/language.cpp
  src/compiler/compiler.cpp
  src/session/session.cpp
  src/repl/command.cpp
  src/repl/highlighter.cpp
  src/repl/input.cpp
  src/repl/line_buffer.cpp
  src/repl/line_editor.cpp
  src/repl/repl.cpp
)
target_include_directories(gcc_repl_core PUBLIC src)
target_compile_options(gcc_repl_core PRIVATE -Wall -Wextra -Wpedantic)

add_executable(gcc-repl src/main.cpp)
target_link_libraries(gcc-repl PRIVATE gcc_repl_core)
target_compile_options(gcc-repl PRIVATE -Wall -Wextra -Wpedantic)

include(CTest)
if(BUILD_TESTING)
  add_subdirectory(tests)
endif()
