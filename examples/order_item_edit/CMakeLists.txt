cmake_minimum_required(VERSION 4.4)
project(order_item_edit LANGUAGES CXX)

set(BUILD_TESTING OFF)
set(TEAQL_BUILD_EXAMPLES OFF)
set(TEAQL_ENABLE_OBJECT_REFERENCE ON)
add_subdirectory(../.. teaql)
find_package(OpenSSL REQUIRED COMPONENTS Crypto)

add_executable(order_item_edit main.cpp)
target_link_libraries(order_item_edit PRIVATE teaql::object_reference OpenSSL::Crypto)
