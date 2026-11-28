add_library(teaql_provider_sqlite
    src/schema.cpp
    src/schema_model.cpp
    src/schema_unicode.cpp
    src/dialect.cpp
    src/error.cpp
    src/bindings.cpp
    src/decoding.cpp
    src/provider.cpp
    src/statistical_functions.cpp
    src/decimal_functions.cpp
    src/dynamic_fields.cpp
    src/driver_error.cpp
    src/native_diagnostics.cpp
    src/simple_error.cpp
    src/from_sql_error.cpp
    src/runtime_config.cpp
    src/runtime_connection.cpp
)
add_library(teaql::provider_sqlite ALIAS teaql_provider_sqlite)
teaql_configure_package(teaql_provider_sqlite)
target_link_libraries(teaql_provider_sqlite PUBLIC teaql::sql teaql::runtime SQLite3::SQLite3)
# Preserve the locked statistical kernel's explicit floating-point operations.
set_source_files_properties(src/statistical_functions.cpp PROPERTIES
    COMPILE_OPTIONS "$<$<COMPILE_LANG_AND_ID:CXX,GNU,Clang>:-ffp-contract=off>")
