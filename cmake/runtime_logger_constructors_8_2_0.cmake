add_executable(teaql_runtime_logger_constructors_8_2_0_tests
    teaql_runtime/tests/runtime_logger_constructors_8_2_0_tests.cpp)
target_link_libraries(teaql_runtime_logger_constructors_8_2_0_tests PRIVATE teaql::runtime)
foreach(teaql_constructor RANGE 0 11)
    add_test(NAME migration_8_2_0_runtime_logging_constructor_${teaql_constructor}
        COMMAND teaql_runtime_logger_constructors_8_2_0_tests ${teaql_constructor})
    set_tests_properties(migration_8_2_0_runtime_logging_constructor_${teaql_constructor} PROPERTIES
        LABELS "migration_8_2_0;runtime;logging;lifetime" TIMEOUT 60
        ENVIRONMENT "TEAQL_LOG_ENDPOINT=off;TEAQL_LOG_FORMAT=json")
endforeach()
