# All the logic, linked by both the program and the tests.
configure_file(src/version.hpp.in ${CMAKE_CURRENT_BINARY_DIR}/generated/version.hpp)

add_library(friday_core
  src/base64.cpp
  src/bridge.cpp
  src/editor_link.cpp
  src/event_loop.cpp
  src/line_splitter.cpp
  src/lock_file.cpp
  src/log.cpp
  src/mcp_session.cpp
  src/random_token.cpp
  src/sha1.cpp
  src/socket_io.cpp
  src/version.cpp
  src/websocket_frame.cpp
  src/websocket_handshake.cpp
  src/websocket_server.cpp
  src/websocket_session.cpp
)
target_include_directories(friday_core PUBLIC
  src
  ${CMAKE_CURRENT_BINARY_DIR}/generated
)
target_link_libraries(friday_core PUBLIC friday_build_flags nlohmann_json::nlohmann_json)

add_executable(friday-bridge src/main.cpp)
target_link_libraries(friday-bridge PRIVATE friday_core)

# Only when the tests are present.
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/tests/CMakeLists.txt)
  add_subdirectory(tests)
endif()
