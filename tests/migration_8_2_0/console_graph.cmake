find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_executable(teaql_domain_graph tests/domain_graph.cpp)
target_link_libraries(teaql_domain_graph PRIVATE cpp_graph_save)
add_test(NAME teaql_domain_graph
    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/console_graph_check.py"
        --binary "$<TARGET_FILE:teaql_domain_graph>"
        --corpus "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/graph_cases.json"
        --expected "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/graph_expected.json"
        --output "${CMAKE_CURRENT_BINARY_DIR}/graph_actual.json")
