cmake_minimum_required(VERSION 3.10)
project(where_am_i_server_test CXX)

add_executable(${PROJECT_NAME} test_main.cc)

# The tests use the app's headers (input/, utils/) and the same libraries.
target_include_directories(${PROJECT_NAME} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(${PROJECT_NAME} PRIVATE Drogon::Drogon nlohmann_json::nlohmann_json PkgConfig::SODIUM)

ParseAndAddDrogonTests(${PROJECT_NAME})
