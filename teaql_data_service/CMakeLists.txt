add_library(teaql_data_service
    src/query_request.cpp
    src/sql_log.cpp
    src/statement_telemetry.cpp
    src/dynamic_fields.cpp
)
add_library(teaql::data_service ALIAS teaql_data_service)
teaql_configure_package(teaql_data_service)
target_link_libraries(teaql_data_service PUBLIC teaql::core teaql::async Threads::Threads)
