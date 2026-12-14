cmake_minimum_required(VERSION 3.28)

# version.hpp is generated from this.
project(friday VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)          # -std=c++20, not -std=gnu++20
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)  # compile_commands.json, read by clangd

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

# Settings every target gets by linking it (an INTERFACE library holds no code).
add_library(friday_build_flags INTERFACE)
target_compile_options(friday_build_flags INTERFACE -Wall -Wextra -Wpedantic -Wshadow)

# Sanitizers stop on memory bugs and undefined behaviour, with a report.
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
  set(FRIDAY_SANITIZERS -fsanitize=address,undefined -fno-sanitize-recover=all)
  target_compile_options(friday_build_flags INTERFACE ${FRIDAY_SANITIZERS} -fno-omit-frame-pointer)
  target_link_options(friday_build_flags INTERFACE ${FRIDAY_SANITIZERS})
endif()

# Third-party code, downloaded at configure time and pinned by checksum.
include(FetchContent)
FetchContent_Declare(nlohmann_json
  URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
  URL_HASH SHA256=42f6e95cad6ec532fd372391373363b62a14af6d771056dbfc86160e6dfff7aa
)
FetchContent_MakeAvailable(nlohmann_json)

enable_testing()
add_subdirectory(bridge)
