# New-reference acceptance stays separate from frozen 5.0.6 comparisons.
add_executable(teaql_shared_descriptors_8_2_0_probe tests/parity/shared_descriptors_8_2_0_probe.cpp)
target_include_directories(teaql_shared_descriptors_8_2_0_probe PRIVATE ${PROJECT_SOURCE_DIR}/tests/support)
target_link_libraries(teaql_shared_descriptors_8_2_0_probe PRIVATE teaql::runtime)
set_target_properties(teaql_shared_descriptors_8_2_0_probe PROPERTIES CXX_EXTENSIONS OFF)
add_executable(teaql_shared_descriptors_8_2_0_tests teaql_core/tests/shared_descriptors_8_2_0_tests.cpp)
target_include_directories(teaql_shared_descriptors_8_2_0_tests PRIVATE ${PROJECT_SOURCE_DIR}/tests/support)
target_link_libraries(teaql_shared_descriptors_8_2_0_tests PRIVATE teaql::runtime)
set_target_properties(teaql_shared_descriptors_8_2_0_tests PROPERTIES CXX_EXTENSIONS OFF)
foreach(contract sharing aliases inheritance lifetime failures threads factories)
    add_test(NAME migration_8_2_0_shared_descriptors_${contract}
        COMMAND teaql_shared_descriptors_8_2_0_tests ${contract})
    set_tests_properties(migration_8_2_0_shared_descriptors_${contract} PROPERTIES LABELS migration_8_2_0)
endforeach()
if(Python3_Interpreter_FOUND AND NOT CMAKE_CROSSCOMPILING)
    foreach(mode ordinary optimized)
        set(teaql_shared_descriptors_python_flags)
        if(mode STREQUAL "optimized")
            list(APPEND teaql_shared_descriptors_python_flags -O)
        endif()
        add_test(NAME migration_8_2_0_shared_descriptors_${mode}_compare
            COMMAND ${Python3_EXECUTABLE} -B ${teaql_shared_descriptors_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/shared_descriptors_contract.py
                --cpp $<TARGET_FILE:teaql_shared_descriptors_8_2_0_probe>)
        add_test(NAME migration_8_2_0_shared_descriptors_${mode}_controls
            COMMAND ${Python3_EXECUTABLE} -B ${teaql_shared_descriptors_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/shared_descriptors_controls.py)
        add_test(NAME migration_8_2_0_shared_descriptors_${mode}_compiler
            COMMAND ${Python3_EXECUTABLE} -B ${teaql_shared_descriptors_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/shared_descriptors_compiler.py)
        set_tests_properties(migration_8_2_0_shared_descriptors_${mode}_compare
            migration_8_2_0_shared_descriptors_${mode}_controls
            migration_8_2_0_shared_descriptors_${mode}_compiler PROPERTIES LABELS migration_8_2_0)
    endforeach()
endif()
add_executable(teaql_indexed_ledger_admission_8_2_0_tests
    teaql_runtime/tests/indexed_ledger_admission_8_2_0_tests.cpp)
target_include_directories(teaql_indexed_ledger_admission_8_2_0_tests PRIVATE ${PROJECT_SOURCE_DIR}/tests/support)
target_link_libraries(teaql_indexed_ledger_admission_8_2_0_tests PRIVATE teaql::runtime)
foreach(contract assignment named_first new delete recover)
    add_test(NAME migration_8_2_0_indexed_ledger_admission_${contract}
        COMMAND teaql_indexed_ledger_admission_8_2_0_tests ${contract})
    set_tests_properties(migration_8_2_0_indexed_ledger_admission_${contract} PROPERTIES LABELS migration_8_2_0)
endforeach()
add_executable(teaql_indexed_ledger_8_2_0_probe tests/parity/indexed_ledger_8_2_0_probe.cpp)
target_include_directories(teaql_indexed_ledger_8_2_0_probe PRIVATE ${PROJECT_SOURCE_DIR}/tests/support)
target_link_libraries(teaql_indexed_ledger_8_2_0_probe PRIVATE teaql::runtime)
add_executable(teaql_indexed_ledger_8_2_0_tests teaql_runtime/tests/indexed_ledger_8_2_0_tests.cpp)
target_include_directories(teaql_indexed_ledger_8_2_0_tests PRIVATE ${PROJECT_SOURCE_DIR}/tests/support)
target_link_libraries(teaql_indexed_ledger_8_2_0_tests PRIVATE teaql::runtime)
foreach(contract ledger metadata values storage allocations)
    add_test(NAME migration_8_2_0_indexed_ledger_${contract}
        COMMAND teaql_indexed_ledger_8_2_0_tests ${contract})
    set_tests_properties(migration_8_2_0_indexed_ledger_${contract} PROPERTIES LABELS migration_8_2_0)
endforeach()
if(Python3_Interpreter_FOUND AND NOT CMAKE_CROSSCOMPILING)
    foreach(mode ordinary optimized)
        set(teaql_indexed_ledger_python_flags)
        if(mode STREQUAL "optimized")
            list(APPEND teaql_indexed_ledger_python_flags -O)
        endif()
        add_test(NAME migration_8_2_0_indexed_ledger_${mode}_compare
            COMMAND ${Python3_EXECUTABLE} -B ${teaql_indexed_ledger_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/indexed_ledger_contract.py
                --cpp $<TARGET_FILE:teaql_indexed_ledger_8_2_0_probe>)
        add_test(NAME migration_8_2_0_indexed_ledger_${mode}_controls
            COMMAND ${Python3_EXECUTABLE} -B ${teaql_indexed_ledger_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/indexed_ledger_controls.py)
        set_tests_properties(migration_8_2_0_indexed_ledger_${mode}_compare
            migration_8_2_0_indexed_ledger_${mode}_controls PROPERTIES LABELS migration_8_2_0)
    endforeach()
endif()

if(Python3_Interpreter_FOUND)
    set(teaql_indexed_symbols_fixture ${PROJECT_BINARY_DIR}/generated_indexed_symbols/indexed_symbols_cases.hpp)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
        ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/indexed_symbols_inputs.py
        ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/indexed_symbols_contract.py
        ${PROJECT_SOURCE_DIR}/tests/parity/indexed_symbols_corpus_8_2_0.json)
    execute_process(COMMAND ${Python3_EXECUTABLE} -B
        ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/indexed_symbols_contract.py
        --mode prepare --output ${teaql_indexed_symbols_fixture}
        COMMAND_ERROR_IS_FATAL ANY)
    add_executable(teaql_indexed_symbols_8_2_0_probe
        tests/parity/indexed_symbols_8_2_0_probe.cpp)
    target_include_directories(teaql_indexed_symbols_8_2_0_probe PRIVATE
        ${PROJECT_BINARY_DIR}/generated_indexed_symbols)
    target_link_libraries(teaql_indexed_symbols_8_2_0_probe PRIVATE teaql::core)
    add_executable(teaql_indexed_symbols_8_2_0_tests
        teaql_core/tests/indexed_symbols_8_2_0_tests.cpp)
    target_include_directories(teaql_indexed_symbols_8_2_0_tests PRIVATE
        ${PROJECT_BINARY_DIR}/generated_indexed_symbols)
    target_link_libraries(teaql_indexed_symbols_8_2_0_tests PRIVATE teaql::core)
    set_target_properties(teaql_indexed_symbols_8_2_0_tests teaql_indexed_symbols_8_2_0_probe
        PROPERTIES CXX_EXTENSIONS OFF)
    add_test(NAME migration_8_2_0_indexed_symbols_zero_allocations
        COMMAND teaql_indexed_symbols_8_2_0_tests)
    set_tests_properties(migration_8_2_0_indexed_symbols_zero_allocations PROPERTIES
        LABELS "migration_8_2_0;core;metadata;lifetime" TIMEOUT 30)
    if(NOT CMAKE_CROSSCOMPILING)
        foreach(mode ordinary optimized)
            set(teaql_symbol_python_flags)
            if(mode STREQUAL "optimized")
                list(APPEND teaql_symbol_python_flags -O)
            endif()
            add_test(NAME migration_8_2_0_indexed_symbols_${mode}_compare
                COMMAND ${Python3_EXECUTABLE} ${teaql_symbol_python_flags}
                    ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/indexed_symbols_contract.py
                    --mode compare --cpp $<TARGET_FILE:teaql_indexed_symbols_8_2_0_probe>
                    --expected ${PROJECT_SOURCE_DIR}/measurements/migration/2026_11_23_rust_8_2_0/indexed_symbols_original_pinned/observations.json.gz)
            set_tests_properties(migration_8_2_0_indexed_symbols_${mode}_compare PROPERTIES
                LABELS "migration_8_2_0;core;metadata;parity" TIMEOUT 60)
            add_test(NAME migration_8_2_0_indexed_symbols_${mode}_controls
                COMMAND ${Python3_EXECUTABLE} ${teaql_symbol_python_flags}
                    ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/indexed_symbols_controls.py
                    --expected ${PROJECT_SOURCE_DIR}/measurements/migration/2026_11_23_rust_8_2_0/indexed_symbols_original_pinned/observations.json.gz)
            add_test(NAME migration_8_2_0_indexed_symbols_${mode}_compiler
                COMMAND ${Python3_EXECUTABLE} ${teaql_symbol_python_flags}
                    ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/indexed_symbols_compiler.py
                    --compiler ${CMAKE_CXX_COMPILER})
            set_tests_properties(migration_8_2_0_indexed_symbols_${mode}_controls PROPERTIES
                LABELS "migration_8_2_0;core;metadata;controls" TIMEOUT 60)
            set_tests_properties(migration_8_2_0_indexed_symbols_${mode}_compiler PROPERTIES
                LABELS "migration_8_2_0;core;metadata;compiler" TIMEOUT 90)
        endforeach()
    endif()
endif()

add_executable(teaql_runtime_state_debug_8_2_0_probe
    tests/parity/runtime_state_debug_8_2_0_probe.cpp)
target_link_libraries(teaql_runtime_state_debug_8_2_0_probe PRIVATE teaql::runtime)

add_executable(teaql_loaded_snapshot_cache_8_2_0_tests
    teaql_runtime/tests/loaded_snapshot_cache_8_2_0_tests.cpp)
target_link_libraries(teaql_loaded_snapshot_cache_8_2_0_tests PRIVATE teaql::runtime)
foreach(contract lazy sharing destination expiry)
    add_test(NAME migration_8_2_0_loaded_snapshot_cache_${contract}
        COMMAND teaql_loaded_snapshot_cache_8_2_0_tests ${contract})
    set_tests_properties(migration_8_2_0_loaded_snapshot_cache_${contract} PROPERTIES
        LABELS "migration_8_2_0;runtime;metadata;lifetime" TIMEOUT 30)
endforeach()

if(Python3_Interpreter_FOUND AND NOT CMAKE_CROSSCOMPILING)
    foreach(mode ordinary optimized)
        set(teaql_state_debug_python_flags)
        if(mode STREQUAL "optimized")
            list(APPEND teaql_state_debug_python_flags -O)
        endif()
        foreach(gate compare controls)
            add_test(NAME migration_8_2_0_runtime_state_debug_${mode}_${gate}
                COMMAND ${Python3_EXECUTABLE} ${teaql_state_debug_python_flags}
                    ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/runtime_state_debug_contract.py
                    --mode ${gate} --cpp $<TARGET_FILE:teaql_runtime_state_debug_8_2_0_probe>
                    --expected ${PROJECT_SOURCE_DIR}/measurements/migration/2026_11_23_rust_8_2_0/runtime_state_debug_original/observations.json.gz)
            set_tests_properties(migration_8_2_0_runtime_state_debug_${mode}_${gate} PROPERTIES
                LABELS "migration_8_2_0;runtime;diagnostics;parity;controls" TIMEOUT 180)
        endforeach()
    endforeach()
endif()

add_executable(teaql_audit_field_mapping_8_2_0_tests
    teaql_runtime/tests/audit_field_mapping_8_2_0_tests.cpp)
target_link_libraries(teaql_audit_field_mapping_8_2_0_tests PRIVATE teaql::runtime)
add_test(NAME migration_8_2_0_audit_field_mapping COMMAND teaql_audit_field_mapping_8_2_0_tests)
set_tests_properties(migration_8_2_0_audit_field_mapping PROPERTIES LABELS "migration_8_2_0;audit;lifetime")

add_executable(teaql_inherited_graph_differential_8_2_0_probe
    tests/parity/inherited_graph_differential_8_2_0_probe.cpp)
target_link_libraries(teaql_inherited_graph_differential_8_2_0_probe PRIVATE teaql::provider_sqlite SQLite3::SQLite3)

if(Python3_Interpreter_FOUND AND NOT CMAKE_CROSSCOMPILING)
    foreach(mode ordinary optimized)
        set(teaql_inherited_graph_python_flags)
        if(mode STREQUAL "optimized")
            list(APPEND teaql_inherited_graph_python_flags -O)
        endif()
        foreach(gate differential controls)
            set(teaql_inherited_graph_arguments)
            if(gate STREQUAL "differential")
                set(teaql_inherited_graph_python teaql_isolated_probe_python)
                set(teaql_inherited_graph_script inherited_graph_contract.py)
                list(APPEND teaql_inherited_graph_arguments
                    --cpp $<TARGET_FILE:teaql_inherited_graph_differential_8_2_0_probe>)
            else()
                set(teaql_inherited_graph_python ${Python3_EXECUTABLE})
                set(teaql_inherited_graph_script inherited_graph_controls.py)
            endif()
            add_test(NAME migration_8_2_0_inherited_graph_${mode}_${gate}
                COMMAND ${teaql_inherited_graph_python} ${teaql_inherited_graph_python_flags}
                    ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/${teaql_inherited_graph_script}
                    ${teaql_inherited_graph_arguments}
                    --expected ${PROJECT_SOURCE_DIR}/measurements/migration/2026_11_23_rust_8_2_0/inherited_graph_differential_original_intent/observations.json)
            set_tests_properties(migration_8_2_0_inherited_graph_${mode}_${gate} PROPERTIES
                LABELS "migration_8_2_0;inheritance;graph_save;parity;controls" TIMEOUT 180)
        endforeach()
    endforeach()
endif()

add_executable(teaql_inherited_graph_save_8_2_0_tests
    teaql_runtime/tests/inherited_graph_save_8_2_0_tests.cpp)
target_link_libraries(teaql_inherited_graph_save_8_2_0_tests PRIVATE teaql::provider_sqlite SQLite3::SQLite3)
foreach(contract lifecycle governance recovery rollback_retry deep_hierarchy checker_rejection fix_denial_retry stale_parent unloaded_recovery)
    add_test(NAME migration_8_2_0_inherited_graph_save_${contract}
        COMMAND teaql_inherited_graph_save_8_2_0_tests ${contract})
    set_tests_properties(migration_8_2_0_inherited_graph_save_${contract} PROPERTIES
        LABELS "migration_8_2_0;inheritance;graph_save;sqlite" TIMEOUT 60
        ENVIRONMENT "TEAQL_LOG_ENDPOINT=off;TEAQL_TELEMETRY_ENABLED=false")
endforeach()

add_executable(teaql_runtime_subtype_8_2_0_tests
    teaql_runtime/tests/runtime_subtype_8_2_0_tests.cpp)
target_link_libraries(teaql_runtime_subtype_8_2_0_tests PRIVATE teaql::runtime)
foreach(contract literals composition no_op lifetime)
    add_test(NAME migration_8_2_0_runtime_subtype_${contract}
        COMMAND teaql_runtime_subtype_8_2_0_tests ${contract})
    set_tests_properties(migration_8_2_0_runtime_subtype_${contract} PROPERTIES
        LABELS "migration_8_2_0;inheritance;lifetime" TIMEOUT 30)
endforeach()

add_executable(teaql_runtime_subtype_8_2_0_probe
    tests/parity/runtime_subtype_8_2_0_probe.cpp)
target_link_libraries(teaql_runtime_subtype_8_2_0_probe PRIVATE teaql::runtime)

if(Python3_Interpreter_FOUND AND NOT CMAKE_CROSSCOMPILING)
    foreach(mode ordinary optimized)
        set(teaql_subtype_python_flags)
        if(mode STREQUAL "optimized")
            list(APPEND teaql_subtype_python_flags -O)
        endif()
        foreach(gate differential controls)
            add_test(NAME migration_8_2_0_runtime_subtype_${mode}_${gate}
                COMMAND ${Python3_EXECUTABLE} ${teaql_subtype_python_flags}
                    ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/runtime_subtype_contract.py
                    --mode ${gate}
                    --cpp $<TARGET_FILE:teaql_runtime_subtype_8_2_0_probe>
                    --expected ${PROJECT_SOURCE_DIR}/measurements/migration/2026_11_23_rust_8_2_0/runtime_subtype_original/observations.json)
            set_tests_properties(migration_8_2_0_runtime_subtype_${mode}_${gate} PROPERTIES
                LABELS "migration_8_2_0;inheritance;parity;controls" TIMEOUT 60)
        endforeach()
    endforeach()
endif()

add_executable(teaql_joined_mutation_async_8_2_0_tests
    teaql_runtime/tests/joined_mutation_async_8_2_0_tests.cpp)
target_link_libraries(teaql_joined_mutation_async_8_2_0_tests PRIVATE teaql::provider_sqlite SQLite3::SQLite3)
foreach(contract unpolled resume cancel transaction_cancel context_close failure exception throwing_sink native_waiter)
    add_test(NAME migration_8_2_0_joined_mutation_async_${contract}
        COMMAND teaql_joined_mutation_async_8_2_0_tests ${contract})
    set_tests_properties(migration_8_2_0_joined_mutation_async_${contract} PROPERTIES
        LABELS "migration_8_2_0;inheritance;mutation;sqlite;lifetime;async" TIMEOUT 60)
endforeach()

add_executable(teaql_joined_mutation_8_2_0_probe
    tests/parity/joined_mutation_8_2_0_probe.cpp)
target_link_libraries(teaql_joined_mutation_8_2_0_probe PRIVATE teaql::provider_sqlite SQLite3::SQLite3)

if(Python3_Interpreter_FOUND AND NOT CMAKE_CROSSCOMPILING)
    foreach(mode ordinary optimized)
        set(teaql_joined_mutation_python_flags)
        if(mode STREQUAL "optimized")
            list(APPEND teaql_joined_mutation_python_flags -O)
        endif()
        foreach(gate differential controls)
            if(gate STREQUAL "differential")
                set(teaql_joined_mutation_script compare_joined_mutation.py)
            else()
                set(teaql_joined_mutation_script joined_mutation_controls.py)
            endif()
            add_test(NAME migration_8_2_0_joined_mutation_${mode}_${gate}
                COMMAND ${Python3_EXECUTABLE} ${teaql_joined_mutation_python_flags}
                    ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/${teaql_joined_mutation_script}
                    --cpp $<TARGET_FILE:teaql_joined_mutation_8_2_0_probe>
                    --expected ${PROJECT_SOURCE_DIR}/measurements/migration/2026_11_23_rust_8_2_0/joined_mutation_original_canonical/observations.json)
            set_tests_properties(migration_8_2_0_joined_mutation_${mode}_${gate} PROPERTIES
                TIMEOUT 180 LABELS "migration_8_2_0;inheritance;mutation;parity;controls")
        endforeach()
    endforeach()
endif()

add_executable(teaql_joined_inheritance_mutation_8_2_0_tests
    teaql_runtime/tests/joined_inheritance_mutation_8_2_0_tests.cpp)
target_link_libraries(teaql_joined_inheritance_mutation_8_2_0_tests PRIVATE teaql::provider_sqlite SQLite3::SQLite3)
foreach(contract transaction guards recovery)
    add_test(NAME migration_8_2_0_joined_mutation_${contract}
        COMMAND teaql_joined_inheritance_mutation_8_2_0_tests ${contract})
    set_tests_properties(migration_8_2_0_joined_mutation_${contract} PROPERTIES
        LABELS "migration_8_2_0;inheritance;mutation;sqlite;lifetime" TIMEOUT 60)
endforeach()

add_executable(teaql_joined_inheritance_8_2_0_probe
    tests/parity/joined_inheritance_8_2_0_probe.cpp)
target_link_libraries(teaql_joined_inheritance_8_2_0_probe PRIVATE teaql::provider_sqlite SQLite3::SQLite3)
add_executable(teaql_joined_inheritance_8_2_0_tests
    teaql_runtime/tests/joined_inheritance_8_2_0_tests.cpp)
target_link_libraries(teaql_joined_inheritance_8_2_0_tests PRIVATE teaql::provider_sqlite SQLite3::SQLite3)
foreach(contract copies schema ids_privacy write_admission legacy alias_spi depth_budget hints)
    add_test(NAME migration_8_2_0_joined_inheritance_${contract}
        COMMAND teaql_joined_inheritance_8_2_0_tests ${contract})
    set_tests_properties(migration_8_2_0_joined_inheritance_${contract} PROPERTIES
        LABELS "migration_8_2_0;inheritance;sqlite;lifetime" TIMEOUT 60
        ENVIRONMENT "TEAQL_LOG_ENDPOINT=off;TEAQL_TELEMETRY_ENABLED=false")
endforeach()

if(Python3_Interpreter_FOUND AND NOT CMAKE_CROSSCOMPILING)
    foreach(mode ordinary optimized)
        set(teaql_inheritance_python_flags)
        if(mode STREQUAL "optimized")
            list(APPEND teaql_inheritance_python_flags -O)
        endif()
        foreach(gate differential controls)
            if(gate STREQUAL "differential")
                set(teaql_inheritance_script compare_joined_inheritance.py)
            else()
                set(teaql_inheritance_script joined_inheritance_controls.py)
            endif()
            add_test(NAME migration_8_2_0_joined_inheritance_${mode}_${gate}
                COMMAND ${Python3_EXECUTABLE} ${teaql_inheritance_python_flags}
                    ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/${teaql_inheritance_script}
                    --cpp $<TARGET_FILE:teaql_joined_inheritance_8_2_0_probe>
                    --expected ${PROJECT_SOURCE_DIR}/measurements/migration/2026_11_23_rust_8_2_0/joined_inheritance_original/observations.json)
            set_tests_properties(migration_8_2_0_joined_inheritance_${mode}_${gate} PROPERTIES
                TIMEOUT 180 LABELS "migration_8_2_0;inheritance;parity;controls")
        endforeach()
    endforeach()
endif()

add_executable(teaql_sqlite_decimal_integration_8_2_0_probe
    tests/parity/sqlite_decimal_integration_8_2_0_probe.cpp)
target_link_libraries(teaql_sqlite_decimal_integration_8_2_0_probe PRIVATE teaql::provider_sqlite SQLite3::SQLite3)
add_executable(teaql_sqlite_decimal_integration_8_2_0_tests
    teaql_provider_sqlite/tests/decimal_integration_8_2_0_tests.cpp)
target_link_libraries(teaql_sqlite_decimal_integration_8_2_0_tests PRIVATE teaql::provider_sqlite SQLite3::SQLite3)
foreach(contract comparison_spi schema_rollback lifetime decoding)
    add_test(NAME migration_8_2_0_sqlite_decimal_integration_${contract}
        COMMAND teaql_sqlite_decimal_integration_8_2_0_tests ${contract})
    set_tests_properties(migration_8_2_0_sqlite_decimal_integration_${contract} PROPERTIES
        LABELS "migration_8_2_0;sqlite;decimal;sql;schema;lifetime" TIMEOUT 60
        ENVIRONMENT "TEAQL_LOG_ENDPOINT=off;TEAQL_TELEMETRY_ENABLED=false")
endforeach()

if(Python3_Interpreter_FOUND AND NOT CMAKE_CROSSCOMPILING)
    foreach(mode ordinary optimized)
        set(teaql_decimal_integration_python_flags)
        if(mode STREQUAL "optimized")
            list(APPEND teaql_decimal_integration_python_flags -O)
        endif()
        foreach(gate differential controls)
            if(gate STREQUAL "differential")
                set(teaql_decimal_integration_script compare_sqlite_decimal_integration.py)
            else()
                set(teaql_decimal_integration_script sqlite_decimal_integration_controls.py)
            endif()
            add_test(NAME migration_8_2_0_sqlite_decimal_integration_${mode}_${gate}
                COMMAND ${Python3_EXECUTABLE} ${teaql_decimal_integration_python_flags}
                    ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/${teaql_decimal_integration_script}
                    --cpp $<TARGET_FILE:teaql_sqlite_decimal_integration_8_2_0_probe>
                    --expected ${PROJECT_SOURCE_DIR}/measurements/migration/2026_11_23_rust_8_2_0/sqlite_decimal_integration_original/observations.json)
            set_tests_properties(migration_8_2_0_sqlite_decimal_integration_${mode}_${gate} PROPERTIES
                LABELS "migration_8_2_0;sqlite;decimal;gate_controls" TIMEOUT 120)
        endforeach()
    endforeach()
endif()

add_executable(teaql_sqlite_decimal_kernels_8_2_0_probe
    tests/parity/sqlite_decimal_kernels_8_2_0_probe.cpp)
target_link_libraries(teaql_sqlite_decimal_kernels_8_2_0_probe PRIVATE teaql::provider_sqlite SQLite3::SQLite3)
add_executable(teaql_sqlite_decimal_kernels_8_2_0_tests
    teaql_provider_sqlite/tests/decimal_kernels_8_2_0_tests.cpp)
target_link_libraries(teaql_sqlite_decimal_kernels_8_2_0_tests PRIVATE teaql::provider_sqlite SQLite3::SQLite3)
foreach(contract registration precision errors lifetime allocation_failure)
    add_test(NAME migration_8_2_0_sqlite_decimal_kernels_${contract}
        COMMAND teaql_sqlite_decimal_kernels_8_2_0_tests ${contract})
    set_tests_properties(migration_8_2_0_sqlite_decimal_kernels_${contract} PROPERTIES
        LABELS "migration_8_2_0;sqlite;decimal;lifetime" TIMEOUT 60
        ENVIRONMENT "TEAQL_LOG_ENDPOINT=off;TEAQL_TELEMETRY_ENABLED=false")
endforeach()
if(Python3_Interpreter_FOUND AND NOT CMAKE_CROSSCOMPILING)
    foreach(mode ordinary optimized)
        set(teaql_decimal_python_flags)
        if(mode STREQUAL "optimized")
            list(APPEND teaql_decimal_python_flags -O)
        endif()
        foreach(gate differential controls)
            if(gate STREQUAL "differential")
                set(teaql_decimal_script compare_sqlite_decimal_kernels.py)
            else()
                set(teaql_decimal_script sqlite_decimal_kernels_controls.py)
            endif()
            add_test(NAME migration_8_2_0_sqlite_decimal_kernels_${mode}_${gate}
                COMMAND ${Python3_EXECUTABLE} ${teaql_decimal_python_flags}
                    ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/${teaql_decimal_script}
                    --cpp $<TARGET_FILE:teaql_sqlite_decimal_kernels_8_2_0_probe>
                    --expected ${PROJECT_SOURCE_DIR}/measurements/migration/2026_11_23_rust_8_2_0/sqlite_decimal_kernels_original/observations.json)
            set_tests_properties(migration_8_2_0_sqlite_decimal_kernels_${mode}_${gate} PROPERTIES
                LABELS "migration_8_2_0;sqlite;decimal;gate_controls" TIMEOUT 120)
        endforeach()
    endforeach()
endif()

add_executable(teaql_sqlite_statistical_kernels_8_2_0_probe
    tests/parity/sqlite_statistical_kernels_8_2_0_probe.cpp)
target_link_libraries(teaql_sqlite_statistical_kernels_8_2_0_probe PRIVATE teaql::provider_sqlite SQLite3::SQLite3)
add_executable(teaql_sqlite_statistical_kernels_8_2_0_tests
    teaql_provider_sqlite/tests/statistical_kernels_8_2_0_tests.cpp)
target_link_libraries(teaql_sqlite_statistical_kernels_8_2_0_tests PRIVATE teaql::provider_sqlite SQLite3::SQLite3)
foreach(contract registration failure_order precision lifetime)
    add_test(NAME migration_8_2_0_sqlite_statistical_kernels_${contract}
        COMMAND teaql_sqlite_statistical_kernels_8_2_0_tests ${contract})
    set_tests_properties(migration_8_2_0_sqlite_statistical_kernels_${contract} PROPERTIES
        LABELS "migration_8_2_0;sqlite;statistics;lifetime" TIMEOUT 60
        ENVIRONMENT "TEAQL_LOG_ENDPOINT=off;TEAQL_TELEMETRY_ENABLED=false")
endforeach()
if(Python3_Interpreter_FOUND AND NOT CMAKE_CROSSCOMPILING)
    foreach(mode ordinary optimized)
        set(teaql_sqlite_kernel_python_flags)
        if(mode STREQUAL "optimized")
            list(APPEND teaql_sqlite_kernel_python_flags -O)
        endif()
        foreach(gate differential controls)
            if(gate STREQUAL "differential")
                set(teaql_sqlite_kernel_script compare_sqlite_statistical_kernels.py)
            else()
                set(teaql_sqlite_kernel_script sqlite_statistical_kernels_controls.py)
            endif()
            add_test(NAME migration_8_2_0_sqlite_statistical_kernels_${mode}_${gate}
                COMMAND ${Python3_EXECUTABLE} ${teaql_sqlite_kernel_python_flags}
                    ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/${teaql_sqlite_kernel_script}
                    --cpp $<TARGET_FILE:teaql_sqlite_statistical_kernels_8_2_0_probe>
                    --expected ${PROJECT_SOURCE_DIR}/measurements/migration/2026_11_23_rust_8_2_0/sqlite_statistical_kernels_original/observations.json)
            set_tests_properties(migration_8_2_0_sqlite_statistical_kernels_${mode}_${gate} PROPERTIES
                LABELS "migration_8_2_0;sqlite;statistics;gate_controls" TIMEOUT 120)
        endforeach()
    endforeach()
endif()

add_executable(teaql_object_storage_8_2_0_probe tests/migration_8_2_0/object_storage_probe.cpp)
target_link_libraries(teaql_object_storage_8_2_0_probe PRIVATE teaql::runtime)
foreach(contract values context streams lifetime telemetry publication)
    add_test(NAME migration_8_2_0_object_storage_${contract}
        COMMAND teaql_object_storage_8_2_0_probe ${contract})
    set_tests_properties(migration_8_2_0_object_storage_${contract} PROPERTIES
        LABELS "migration_8_2_0;runtime;object_storage;lifetime" TIMEOUT 60
        ENVIRONMENT "TEAQL_LOG_ENDPOINT=off;TEAQL_TELEMETRY_ENABLED=false")
endforeach()
if(Python3_Interpreter_FOUND AND NOT CMAKE_CROSSCOMPILING)
    foreach(mode ordinary optimized)
        set(teaql_storage_python_flags)
        if(mode STREQUAL "optimized")
            list(APPEND teaql_storage_python_flags -O)
        endif()
        add_test(NAME migration_8_2_0_object_storage_${mode}_differential
            COMMAND ${Python3_EXECUTABLE} ${teaql_storage_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/compare_object_storage.py
                --cpp $<TARGET_FILE:teaql_object_storage_8_2_0_probe>
                --expected ${PROJECT_SOURCE_DIR}/measurements/migration/2026_11_23_rust_8_2_0/object_storage_original/original_observations.json)
        add_test(NAME migration_8_2_0_object_storage_${mode}_controls
            COMMAND ${Python3_EXECUTABLE} ${teaql_storage_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/object_storage_controls.py)
        set_tests_properties(migration_8_2_0_object_storage_${mode}_differential
            migration_8_2_0_object_storage_${mode}_controls PROPERTIES
            LABELS "migration_8_2_0;runtime;object_storage;gate_controls" TIMEOUT 180)
    endforeach()
endif()

# Current public human formatter comparisons are independent of historical gates.
if(Python3_Interpreter_FOUND AND NOT CMAKE_CROSSCOMPILING)
    add_executable(teaql_human_sql_formatter_8_2_0_probe
        tests/parity/human_sql_formatter_8_2_0_probe.cpp)
    target_link_libraries(teaql_human_sql_formatter_8_2_0_probe PRIVATE teaql::runtime)
    set(teaql_human_sql_formatter_expected
        ${PROJECT_SOURCE_DIR}/measurements/migration/2026_11_23_rust_8_2_0/human_sql_formatter_original/observations.json)
    foreach(mode ordinary optimized)
        set(teaql_human_sql_formatter_flags)
        if(mode STREQUAL "optimized")
            list(APPEND teaql_human_sql_formatter_flags -O)
        endif()
        add_test(NAME migration_8_2_0_human_sql_formatter_${mode}_differential
            COMMAND ${Python3_EXECUTABLE} ${teaql_human_sql_formatter_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/compare_human_sql_formatter.py
                --cpp $<TARGET_FILE:teaql_human_sql_formatter_8_2_0_probe>
                --expected ${teaql_human_sql_formatter_expected})
        add_test(NAME migration_8_2_0_human_sql_formatter_${mode}_controls
            COMMAND ${Python3_EXECUTABLE} ${teaql_human_sql_formatter_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/human_sql_formatter_controls.py
                --expected ${teaql_human_sql_formatter_expected})
        set_tests_properties(migration_8_2_0_human_sql_formatter_${mode}_differential
            migration_8_2_0_human_sql_formatter_${mode}_controls PROPERTIES
            LABELS "migration_8_2_0;runtime;logging;formatter" TIMEOUT 90)
    endforeach()
endif()
add_executable(teaql_http_capability_8_2_0_probe tests/migration_8_2_0/http_capability_probe.cpp)
target_link_libraries(teaql_http_capability_8_2_0_probe PRIVATE teaql::runtime)
foreach(contract values cancellation context lifetime)
    add_test(NAME migration_8_2_0_http_capability_${contract}
        COMMAND teaql_http_capability_8_2_0_probe ${contract})
    set_tests_properties(migration_8_2_0_http_capability_${contract} PROPERTIES
        LABELS "migration_8_2_0;runtime;http;lifetime" TIMEOUT 60
        ENVIRONMENT "TEAQL_LOG_ENDPOINT=off;TEAQL_TELEMETRY_ENABLED=false")
endforeach()
if(Python3_Interpreter_FOUND AND NOT CMAKE_CROSSCOMPILING)
    foreach(mode ordinary optimized)
        set(teaql_http_python_flags)
        if(mode STREQUAL "optimized")
            list(APPEND teaql_http_python_flags -O)
        endif()
        add_test(NAME migration_8_2_0_http_capability_${mode}_differential
            COMMAND ${Python3_EXECUTABLE} ${teaql_http_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/compare_http_capability.py
                --cpp $<TARGET_FILE:teaql_http_capability_8_2_0_probe>
                --expected ${PROJECT_SOURCE_DIR}/measurements/migration/2026_11_23_rust_8_2_0/http_capability_original/original_observations.json)
        add_test(NAME migration_8_2_0_http_capability_${mode}_controls
            COMMAND ${Python3_EXECUTABLE} ${teaql_http_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/http_capability_controls.py)
        set_tests_properties(migration_8_2_0_http_capability_${mode}_differential
            migration_8_2_0_http_capability_${mode}_controls PROPERTIES
            LABELS "migration_8_2_0;runtime;http;gate_controls" TIMEOUT 180)
    endforeach()
endif()
add_executable(teaql_sql_diagnostic_privacy_8_2_0_probe tests/migration_8_2_0/sql_diagnostic_privacy_probe.cpp)
target_link_libraries(teaql_sql_diagnostic_privacy_8_2_0_probe PRIVATE teaql::runtime)
if(Python3_Interpreter_FOUND AND NOT CMAKE_CROSSCOMPILING)
    foreach(mode ordinary optimized)
        set(teaql_sql_privacy_python_flags)
        if(mode STREQUAL "optimized")
            list(APPEND teaql_sql_privacy_python_flags -O)
        endif()
        add_test(NAME migration_8_2_0_sql_diagnostic_privacy_${mode}_differential
            COMMAND ${Python3_EXECUTABLE} ${teaql_sql_privacy_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/compare_sql_diagnostic_privacy.py
                --cpp $<TARGET_FILE:teaql_sql_diagnostic_privacy_8_2_0_probe>
                --expected ${PROJECT_SOURCE_DIR}/measurements/migration/2026_11_23_rust_8_2_0/sql_diagnostic_privacy_original/original_observations.json)
        add_test(NAME migration_8_2_0_sql_diagnostic_privacy_${mode}_controls
            COMMAND ${Python3_EXECUTABLE} ${teaql_sql_privacy_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/sql_diagnostic_privacy_controls.py)
        set_tests_properties(migration_8_2_0_sql_diagnostic_privacy_${mode}_differential
            migration_8_2_0_sql_diagnostic_privacy_${mode}_controls PROPERTIES
            LABELS "migration_8_2_0;sql;telemetry;privacy" TIMEOUT 180)
    endforeach()
endif()

add_executable(teaql_transaction_stream_observation_8_2_0_probe tests/migration_8_2_0/transaction_stream_observation_probe.cpp)
target_link_libraries(teaql_transaction_stream_observation_8_2_0_probe PRIVATE teaql::runtime)
add_test(NAME migration_8_2_0_transaction_stream_extensions
    COMMAND teaql_transaction_stream_observation_8_2_0_probe --extensions)
set_tests_properties(migration_8_2_0_transaction_stream_extensions PROPERTIES
    LABELS "migration_8_2_0;sql;stream;telemetry;transaction;lifetime" TIMEOUT 60)
if(Python3_Interpreter_FOUND AND NOT CMAKE_CROSSCOMPILING)
    foreach(mode ordinary optimized)
        set(teaql_transaction_stream_python_flags)
        if(mode STREQUAL "optimized")
            list(APPEND teaql_transaction_stream_python_flags -O)
        endif()
        add_test(NAME migration_8_2_0_transaction_stream_${mode}_differential
            COMMAND ${Python3_EXECUTABLE} ${teaql_transaction_stream_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/compare_transaction_stream_observation.py
                --cpp $<TARGET_FILE:teaql_transaction_stream_observation_8_2_0_probe>
                --expected ${PROJECT_SOURCE_DIR}/measurements/migration/2026_11_23_rust_8_2_0/transaction_stream_observation_original/original_observations.json)
        add_test(NAME migration_8_2_0_transaction_stream_${mode}_controls
            COMMAND ${Python3_EXECUTABLE} ${teaql_transaction_stream_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/transaction_stream_observation_controls.py)
        set_tests_properties(migration_8_2_0_transaction_stream_${mode}_differential
            migration_8_2_0_transaction_stream_${mode}_controls PROPERTIES
            LABELS "migration_8_2_0;sql;stream;telemetry;transaction" TIMEOUT 180)
    endforeach()
endif()

add_executable(teaql_stream_capture_decision_8_2_0_probe tests/migration_8_2_0/stream_capture_decision_probe.cpp)
target_link_libraries(teaql_stream_capture_decision_8_2_0_probe PRIVATE teaql::runtime)
add_executable(teaql_diagnostic_capture_timing_8_2_0_tests teaql_runtime/tests/diagnostic_capture_timing_8_2_0_tests.cpp)
target_link_libraries(teaql_diagnostic_capture_timing_8_2_0_tests PRIVATE teaql::runtime)
add_test(NAME migration_8_2_0_diagnostic_capture_timing COMMAND teaql_diagnostic_capture_timing_8_2_0_tests)
set_tests_properties(migration_8_2_0_diagnostic_capture_timing PROPERTIES
    LABELS "migration_8_2_0;runtime;metadata;telemetry" TIMEOUT 60)
if(Python3_Interpreter_FOUND AND NOT CMAKE_CROSSCOMPILING)
    foreach(mode ordinary optimized)
        set(teaql_stream_capture_python_flags)
        if(mode STREQUAL "optimized")
            list(APPEND teaql_stream_capture_python_flags -O)
        endif()
        add_test(NAME migration_8_2_0_stream_capture_${mode}_differential
            COMMAND ${Python3_EXECUTABLE} ${teaql_stream_capture_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/compare_stream_capture_decision.py
                --cpp $<TARGET_FILE:teaql_stream_capture_decision_8_2_0_probe>
                --expected ${PROJECT_SOURCE_DIR}/measurements/migration/2026_11_23_rust_8_2_0/stream_capture_decision_original/original_observations.json)
        add_test(NAME migration_8_2_0_stream_capture_${mode}_controls
            COMMAND ${Python3_EXECUTABLE} ${teaql_stream_capture_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/stream_capture_decision_controls.py)
        set_tests_properties(migration_8_2_0_stream_capture_${mode}_differential
            migration_8_2_0_stream_capture_${mode}_controls PROPERTIES
            LABELS "migration_8_2_0;runtime;metadata;telemetry;stream" TIMEOUT 180)
    endforeach()
endif()

add_executable(teaql_metadata_statement_factory_8_2_0_tests teaql_runtime/tests/metadata_statement_factory_8_2_0_tests.cpp)
target_link_libraries(teaql_metadata_statement_factory_8_2_0_tests PRIVATE teaql::runtime teaql::provider_sqlite)
if(Python3_Interpreter_FOUND AND NOT CMAKE_CROSSCOMPILING)
    foreach(contract metadata mutation batch lifecycle sqlite)
        add_test(NAME migration_8_2_0_metadata_statement_factory_${contract}
            COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/run_metadata_statement_factory_native.py
                --cpp $<TARGET_FILE:teaql_metadata_statement_factory_8_2_0_tests> --contract ${contract})
        set_tests_properties(migration_8_2_0_metadata_statement_factory_${contract} PROPERTIES
            LABELS "migration_8_2_0;runtime;metadata;telemetry;lifetime" TIMEOUT 60)
    endforeach()
    foreach(mode ordinary optimized)
        set(teaql_metadata_factory_python_flags)
        if(mode STREQUAL "optimized")
            list(APPEND teaql_metadata_factory_python_flags -O)
        endif()
        add_test(NAME migration_8_2_0_metadata_statement_factory_${mode}_controls
            COMMAND ${Python3_EXECUTABLE} ${teaql_metadata_factory_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/run_metadata_statement_factory_native.py --controls)
        set_tests_properties(migration_8_2_0_metadata_statement_factory_${mode}_controls PROPERTIES
            LABELS "migration_8_2_0;runtime;metadata;telemetry;gate_controls" TIMEOUT 30)
    endforeach()
endif()

add_executable(teaql_generated_stream_observation_8_2_0_tests teaql_runtime/tests/generated_stream_observation_8_2_0_tests.cpp)
target_link_libraries(teaql_generated_stream_observation_8_2_0_tests PRIVATE teaql::runtime teaql::provider_sqlite)
if(Python3_Interpreter_FOUND AND NOT CMAKE_CROSSCOMPILING)
    foreach(contract lifecycle cancellation publication configuration close faults facade)
        add_test(NAME migration_8_2_0_generated_stream_${contract}
            COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/run_generated_stream_observation_native.py
                --cpp $<TARGET_FILE:teaql_generated_stream_observation_8_2_0_tests> --contract ${contract})
        set_tests_properties(migration_8_2_0_generated_stream_${contract} PROPERTIES
            LABELS "migration_8_2_0;runtime;generated;stream;telemetry;lifetime" TIMEOUT 60)
    endforeach()
    foreach(mode ordinary optimized)
        set(teaql_generated_stream_python_flags)
        if(mode STREQUAL "optimized")
            list(APPEND teaql_generated_stream_python_flags -O)
        endif()
        add_test(NAME migration_8_2_0_generated_stream_${mode}_controls
            COMMAND ${Python3_EXECUTABLE} ${teaql_generated_stream_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/run_generated_stream_observation_native.py --controls)
        set_tests_properties(migration_8_2_0_generated_stream_${mode}_controls PROPERTIES
            LABELS "migration_8_2_0;runtime;generated;stream;telemetry;gate_controls" TIMEOUT 30)
    endforeach()
endif()

add_executable(teaql_generated_list_observation_8_2_0_tests teaql_runtime/tests/generated_list_observation_8_2_0_tests.cpp)
target_link_libraries(teaql_generated_list_observation_8_2_0_tests PRIVATE teaql::runtime teaql::provider_sqlite)
if(Python3_Interpreter_FOUND AND NOT CMAKE_CROSSCOMPILING)
    foreach(contract ownership lifecycle configuration facade)
        add_test(NAME migration_8_2_0_generated_list_${contract}
            COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/run_generated_list_observation_native.py
                --cpp $<TARGET_FILE:teaql_generated_list_observation_8_2_0_tests> --contract ${contract})
        set_tests_properties(migration_8_2_0_generated_list_${contract} PROPERTIES
            LABELS "migration_8_2_0;runtime;generated;telemetry;lifetime" TIMEOUT 60)
    endforeach()
    foreach(mode ordinary optimized)
        set(teaql_generated_python_flags)
        if(mode STREQUAL "optimized")
            list(APPEND teaql_generated_python_flags -O)
        endif()
        add_test(NAME migration_8_2_0_generated_list_${mode}_controls
            COMMAND ${Python3_EXECUTABLE} ${teaql_generated_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/run_generated_list_observation_native.py --controls)
        set_tests_properties(migration_8_2_0_generated_list_${mode}_controls PROPERTIES
            LABELS "migration_8_2_0;runtime;generated;telemetry;gate_controls" TIMEOUT 30)
    endforeach()
endif()

add_executable(teaql_sql_statement_telemetry_8_2_0_tests teaql_runtime/tests/sql_statement_telemetry_8_2_0_tests.cpp)
target_link_libraries(teaql_sql_statement_telemetry_8_2_0_tests PRIVATE teaql::runtime teaql::provider_sqlite)
if(Python3_Interpreter_FOUND AND NOT CMAKE_CROSSCOMPILING)
    add_test(NAME migration_8_2_0_sql_statement_telemetry
        COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/run_sql_statement_telemetry_native.py
            --cpp $<TARGET_FILE:teaql_sql_statement_telemetry_8_2_0_tests>)
    set_tests_properties(migration_8_2_0_sql_statement_telemetry PROPERTIES
        LABELS "migration_8_2_0;runtime;sql;telemetry;lifetime" TIMEOUT 60)
    foreach(mode ordinary optimized)
        set(teaql_statement_python_flags)
        if(mode STREQUAL "optimized")
            list(APPEND teaql_statement_python_flags -O)
        endif()
        add_test(NAME migration_8_2_0_sql_statement_telemetry_${mode}_controls
            COMMAND ${Python3_EXECUTABLE} ${teaql_statement_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/run_sql_statement_telemetry_native.py --controls)
        set_tests_properties(migration_8_2_0_sql_statement_telemetry_${mode}_controls PROPERTIES
            LABELS "migration_8_2_0;runtime;sql;telemetry;gate_controls" TIMEOUT 30)
    endforeach()
endif()

add_executable(teaql_runtime_operation_observation_8_2_0_tests teaql_runtime/tests/runtime_operation_observation_8_2_0_tests.cpp)
target_link_libraries(teaql_runtime_operation_observation_8_2_0_tests PRIVATE teaql::runtime)
if(Python3_Interpreter_FOUND AND NOT CMAKE_CROSSCOMPILING)
    foreach(contract classification lifecycle panic close isolation bindings save_entry query_entry branch move_only entry_branch)
        add_test(NAME migration_8_2_0_runtime_operation_${contract}
            COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/run_runtime_operation_observation_native.py
                --cpp $<TARGET_FILE:teaql_runtime_operation_observation_8_2_0_tests> --contract ${contract})
        set_tests_properties(migration_8_2_0_runtime_operation_${contract} PROPERTIES
            LABELS "migration_8_2_0;runtime;telemetry;request;lifetime" TIMEOUT 60)
    endforeach()
    foreach(mode ordinary optimized)
        set(teaql_request_python_flags)
        if(mode STREQUAL "optimized")
            list(APPEND teaql_request_python_flags -O)
        endif()
        add_test(NAME migration_8_2_0_runtime_operation_${mode}_controls
            COMMAND ${Python3_EXECUTABLE} ${teaql_request_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/run_runtime_operation_observation_original.py
                --control-log ${PROJECT_SOURCE_DIR}/measurements/migration/2026_11_23_rust_8_2_0/runtime_operation_observation_original/original_0.log)
        set_tests_properties(migration_8_2_0_runtime_operation_${mode}_controls PROPERTIES
            LABELS "migration_8_2_0;runtime;telemetry;request;gate_controls" TIMEOUT 30)
    endforeach()
endif()
add_executable(teaql_telemetry_activation_8_2_0_probe tests/migration_8_2_0/telemetry_activation_probe.cpp)
target_link_libraries(teaql_telemetry_activation_8_2_0_probe PRIVATE teaql::runtime)
if(Python3_Interpreter_FOUND AND NOT CMAKE_CROSSCOMPILING)
    foreach(mode ordinary optimized)
        set(teaql_activation_python_flags)
        if(mode STREQUAL "optimized")
            list(APPEND teaql_activation_python_flags -O)
        endif()
        add_test(NAME migration_8_2_0_telemetry_activation_${mode}_differential
            COMMAND ${Python3_EXECUTABLE} ${teaql_activation_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/verify_telemetry_activation.py
                --expected ${PROJECT_SOURCE_DIR}/measurements/migration/2026_11_23_rust_8_2_0/telemetry_activation_original/original_observations.json
                --cpp $<TARGET_FILE:teaql_telemetry_activation_8_2_0_probe>)
        add_test(NAME migration_8_2_0_telemetry_activation_${mode}_controls
            COMMAND ${Python3_EXECUTABLE} ${teaql_activation_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/verify_telemetry_activation.py
                --expected ${PROJECT_SOURCE_DIR}/measurements/migration/2026_11_23_rust_8_2_0/telemetry_activation_original/original_observations.json
                --controls)
        set_tests_properties(migration_8_2_0_telemetry_activation_${mode}_differential
            migration_8_2_0_telemetry_activation_${mode}_controls PROPERTIES
            LABELS "migration_8_2_0;runtime;telemetry;activation;lifetime" TIMEOUT 90)
    endforeach()
endif()
add_executable(teaql_runtime_logging_routing_8_2_0_probe tests/migration_8_2_0/runtime_logging_routing_probe.cpp)
target_link_libraries(teaql_runtime_logging_routing_8_2_0_probe PRIVATE teaql::runtime)
add_executable(teaql_runtime_logging_routing_8_2_0_tests teaql_runtime/tests/runtime_logging_routing_8_2_0_tests.cpp)
target_link_libraries(teaql_runtime_logging_routing_8_2_0_tests PRIVATE teaql::runtime)
if(Python3_Interpreter_FOUND)
    foreach(mode ordinary optimized)
        set(teaql_routing_python_flags)
        if(mode STREQUAL "optimized")
            list(APPEND teaql_routing_python_flags -O)
        endif()
        add_test(NAME migration_8_2_0_runtime_logging_routing_${mode}_differential
            COMMAND ${Python3_EXECUTABLE} ${teaql_routing_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/compare_runtime_logging_routing.py
                --cpp $<TARGET_FILE:teaql_runtime_logging_routing_8_2_0_probe>
                --expected ${PROJECT_SOURCE_DIR}/measurements/migration/2026_11_23_rust_8_2_0/runtime_logging_routing_original/original_observations.json)
        add_test(NAME migration_8_2_0_runtime_logging_routing_${mode}_controls
            COMMAND ${Python3_EXECUTABLE} ${teaql_routing_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/runtime_logging_routing_controls.py
                --expected ${PROJECT_SOURCE_DIR}/measurements/migration/2026_11_23_rust_8_2_0/runtime_logging_routing_original/original_observations.json)
        set_tests_properties(migration_8_2_0_runtime_logging_routing_${mode}_differential
            migration_8_2_0_runtime_logging_routing_${mode}_controls PROPERTIES
            LABELS "migration_8_2_0;runtime;logging;routing;differential" TIMEOUT 180)
    endforeach()
    foreach(contract sql diagnostics diagnostic_close audit failure copies local_scope)
        add_test(NAME migration_8_2_0_runtime_logging_routing_${contract}
            COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/run_runtime_logging_routing_native.py
                --cpp $<TARGET_FILE:teaql_runtime_logging_routing_8_2_0_tests> --contract ${contract})
        set_tests_properties(migration_8_2_0_runtime_logging_routing_${contract} PROPERTIES
            LABELS "migration_8_2_0;runtime;logging;routing;privacy;lifetime" TIMEOUT 60)
    endforeach()
endif()
add_executable(teaql_runtime_logging_context_8_2_0_probe tests/migration_8_2_0/runtime_logging_context_probe.cpp)
target_link_libraries(teaql_runtime_logging_context_8_2_0_probe PRIVATE teaql::runtime)
add_executable(teaql_runtime_logging_context_8_2_0_tests teaql_runtime/tests/runtime_logging_context_8_2_0_tests.cpp)
target_link_libraries(teaql_runtime_logging_context_8_2_0_tests PRIVATE teaql::runtime)
if(Python3_Interpreter_FOUND)
    foreach(mode ordinary optimized)
        set(teaql_context_python_flags)
        if(mode STREQUAL "optimized")
            list(APPEND teaql_context_python_flags -O)
        endif()
        add_test(NAME migration_8_2_0_runtime_logging_legacy_bootstrap_${mode}
            COMMAND ${Python3_EXECUTABLE} ${teaql_context_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/runtime_logging_legacy_bootstrap_controls.py --controls)
        set_tests_properties(migration_8_2_0_runtime_logging_legacy_bootstrap_${mode} PROPERTIES
            LABELS "migration_8_2_0;runtime;logging;historical_source" TIMEOUT 60
            FIXTURES_SETUP logging_context_bootstrap)
        if(NOT TEAQL_HISTORICAL_LOGGING_ROUTING)
            add_test(NAME migration_8_2_0_runtime_logging_legacy_manager_${mode}
                COMMAND ${Python3_EXECUTABLE} ${teaql_context_python_flags}
                    ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/runtime_logging_legacy_manager_compare.py
                    --cpp-build-dir ${CMAKE_BINARY_DIR} --controls)
            set_tests_properties(migration_8_2_0_runtime_logging_legacy_manager_${mode} PROPERTIES
                LABELS "migration_8_2_0;runtime;logging;legacy_compatibility" TIMEOUT 180
                FIXTURES_REQUIRED logging_context_bootstrap)
        endif()
        add_test(NAME migration_8_2_0_runtime_logging_context_${mode}_differential
            COMMAND ${Python3_EXECUTABLE} ${teaql_context_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/compare_runtime_logging_context.py
                --cpp $<TARGET_FILE:teaql_runtime_logging_context_8_2_0_probe>
                --expected ${PROJECT_SOURCE_DIR}/measurements/migration/2026_11_23_rust_8_2_0/runtime_logging_context_original/original_observations.json)
        add_test(NAME migration_8_2_0_runtime_logging_context_${mode}_controls
            COMMAND ${Python3_EXECUTABLE} ${teaql_context_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/runtime_logging_context_controls.py
                --expected ${PROJECT_SOURCE_DIR}/measurements/migration/2026_11_23_rust_8_2_0/runtime_logging_context_original/original_observations.json)
        set_tests_properties(migration_8_2_0_runtime_logging_context_${mode}_differential
            migration_8_2_0_runtime_logging_context_${mode}_controls PROPERTIES
            LABELS "migration_8_2_0;runtime;logging;context;differential" TIMEOUT 180)
    endforeach()
    if(TEST log_manager_rust_parity AND NOT TEAQL_HISTORICAL_LOGGING_ROUTING)
        set_property(TEST log_manager_rust_parity APPEND PROPERTY FIXTURES_REQUIRED logging_context_bootstrap)
    endif()
    foreach(contract defaults keys injected scoped failure cache_growth cache_poison)
        add_test(NAME migration_8_2_0_runtime_logging_context_${contract}
            COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/run_runtime_logging_context_native.py
                --cpp $<TARGET_FILE:teaql_runtime_logging_context_8_2_0_tests> --contract ${contract})
        set_tests_properties(migration_8_2_0_runtime_logging_context_${contract} PROPERTIES
            LABELS "migration_8_2_0;runtime;logging;context;lifetime" TIMEOUT 60)
    endforeach()
endif()
add_executable(teaql_runtime_logging_reconfiguration_8_2_0_probe tests/migration_8_2_0/runtime_logging_reconfiguration_probe.cpp)
target_link_libraries(teaql_runtime_logging_reconfiguration_8_2_0_probe PRIVATE teaql::runtime)
add_executable(teaql_runtime_logging_reconfiguration_8_2_0_tests teaql_runtime/tests/runtime_logging_reconfiguration_8_2_0_tests.cpp)
target_link_libraries(teaql_runtime_logging_reconfiguration_8_2_0_tests PRIVATE teaql::runtime Threads::Threads)
if(Python3_Interpreter_FOUND)
    foreach(mode ordinary optimized)
        set(teaql_reconfiguration_python_flags)
        if(mode STREQUAL "optimized")
            list(APPEND teaql_reconfiguration_python_flags -O)
        endif()
        add_test(NAME migration_8_2_0_runtime_logging_reconfiguration_${mode}_differential
            COMMAND ${Python3_EXECUTABLE} ${teaql_reconfiguration_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/compare_runtime_logging_reconfiguration.py
                --cpp $<TARGET_FILE:teaql_runtime_logging_reconfiguration_8_2_0_probe>
                --expected ${PROJECT_SOURCE_DIR}/measurements/migration/2026_11_23_rust_8_2_0/runtime_logging_reconfiguration_original/original_observations.json)
        add_test(NAME migration_8_2_0_runtime_logging_reconfiguration_${mode}_controls
            COMMAND ${Python3_EXECUTABLE} ${teaql_reconfiguration_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/runtime_logging_reconfiguration_controls.py
                --expected ${PROJECT_SOURCE_DIR}/measurements/migration/2026_11_23_rust_8_2_0/runtime_logging_reconfiguration_original/original_observations.json)
        set_tests_properties(migration_8_2_0_runtime_logging_reconfiguration_${mode}_differential
            migration_8_2_0_runtime_logging_reconfiguration_${mode}_controls PROPERTIES
            LABELS "migration_8_2_0;runtime;logging;reconfiguration;differential" TIMEOUT 180)
    endforeach()
    foreach(contract ownership growth_overlap thread text_nul mutation_overlap)
        add_test(NAME migration_8_2_0_runtime_logging_reconfiguration_${contract}
            COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/run_runtime_logging_reconfiguration_native.py
                --cpp $<TARGET_FILE:teaql_runtime_logging_reconfiguration_8_2_0_tests> --contract ${contract})
        set_tests_properties(migration_8_2_0_runtime_logging_reconfiguration_${contract} PROPERTIES
            LABELS "migration_8_2_0;runtime;logging;lifetime;reconfiguration" TIMEOUT 60)
    endforeach()
endif()
add_executable(teaql_runtime_logging_8_2_0_probe tests/migration_8_2_0/runtime_logging_probe.cpp)
target_link_libraries(teaql_runtime_logging_8_2_0_probe PRIVATE teaql::runtime Threads::Threads)
add_executable(teaql_runtime_logging_8_2_0_tests teaql_runtime/tests/runtime_logging_8_2_0_tests.cpp)
target_link_libraries(teaql_runtime_logging_8_2_0_tests PRIVATE teaql::runtime)
if(Python3_Interpreter_FOUND)
    foreach(mode ordinary optimized)
        set(teaql_logging_python_flags)
        if(mode STREQUAL "optimized")
            list(APPEND teaql_logging_python_flags -O)
        endif()
        add_test(NAME migration_8_2_0_runtime_logging_${mode}_differential
            COMMAND ${Python3_EXECUTABLE} ${teaql_logging_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/compare_runtime_logging.py
                --cpp $<TARGET_FILE:teaql_runtime_logging_8_2_0_probe>
                --expected ${PROJECT_SOURCE_DIR}/measurements/migration/2026_11_23_rust_8_2_0/runtime_logging_original/original_observations.json)
        add_test(NAME migration_8_2_0_runtime_logging_${mode}_controls
            COMMAND ${Python3_EXECUTABLE} ${teaql_logging_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/runtime_logging_controls.py
                --expected ${PROJECT_SOURCE_DIR}/measurements/migration/2026_11_23_rust_8_2_0/runtime_logging_original/original_observations.json)
        set_tests_properties(migration_8_2_0_runtime_logging_${mode}_differential
            migration_8_2_0_runtime_logging_${mode}_controls PROPERTIES
            LABELS "migration_8_2_0;runtime;logging;differential" TIMEOUT 180)
        add_test(NAME migration_8_2_0_runtime_logging_boundary_${mode}_differential
            COMMAND ${Python3_EXECUTABLE} ${teaql_logging_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/compare_runtime_logging_boundary.py
                --cpp $<TARGET_FILE:teaql_runtime_logging_8_2_0_probe>
                --expected ${PROJECT_SOURCE_DIR}/measurements/migration/2026_11_23_rust_8_2_0/runtime_logging_boundary_original/original_observations.json)
        add_test(NAME migration_8_2_0_runtime_logging_boundary_${mode}_controls
            COMMAND ${Python3_EXECUTABLE} ${teaql_logging_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/runtime_logging_boundary_controls.py
                --expected ${PROJECT_SOURCE_DIR}/measurements/migration/2026_11_23_rust_8_2_0/runtime_logging_boundary_original/original_observations.json)
        set_tests_properties(migration_8_2_0_runtime_logging_boundary_${mode}_differential
            migration_8_2_0_runtime_logging_boundary_${mode}_controls PROPERTIES
            LABELS "migration_8_2_0;runtime;logging;boundary;differential" TIMEOUT 180)
    endforeach()
    foreach(contract lifetimes closed_configuration failures byte_boundaries rollover canonical threads processes stale_lock environment_bytes)
        add_test(NAME migration_8_2_0_runtime_logging_${contract}
            COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/run_runtime_logging_native.py
                --cpp $<TARGET_FILE:teaql_runtime_logging_8_2_0_tests>
                --probe $<TARGET_FILE:teaql_runtime_logging_8_2_0_probe> --contract ${contract})
        set_tests_properties(migration_8_2_0_runtime_logging_${contract} PROPERTIES
            LABELS "migration_8_2_0;runtime;logging;lifetime" TIMEOUT 60)
    endforeach()
endif()
add_executable(teaql_runtime_helper_8_2_0_probe tests/migration_8_2_0/runtime_helper_probe.cpp)
target_link_libraries(teaql_runtime_helper_8_2_0_probe PRIVATE teaql::runtime)
add_executable(teaql_statistical_membership_8_2_0_audit tests/migration_8_2_0/statistical_membership_audit.cpp)
target_link_libraries(teaql_statistical_membership_8_2_0_audit PRIVATE teaql::provider_sqlite)

if(Python3_Interpreter_FOUND)
    foreach(mode ordinary optimized)
        set(teaql_helper_differential_python_flags)
        if(mode STREQUAL "optimized")
            list(APPEND teaql_helper_differential_python_flags -O)
        endif()
        add_test(NAME migration_8_2_0_runtime_helper_${mode}_differential
            COMMAND teaql_isolated_probe_python ${teaql_helper_differential_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/compare_runtime_helper_differential.py
                --cpp $<TARGET_FILE:teaql_runtime_helper_8_2_0_probe>
                --expected ${PROJECT_SOURCE_DIR}/measurements/migration/2026_11_23_rust_8_2_0/runtime_helper_differential_original/original_observations.json)
        add_test(NAME migration_8_2_0_runtime_helper_${mode}_differential_controls
            COMMAND ${Python3_EXECUTABLE} ${teaql_helper_differential_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/runtime_helper_differential_controls.py
                --expected ${PROJECT_SOURCE_DIR}/measurements/migration/2026_11_23_rust_8_2_0/runtime_helper_differential_original/original_observations.json)
        add_test(NAME migration_8_2_0_statistical_membership_${mode}_governance
            COMMAND teaql_isolated_probe_python ${teaql_helper_differential_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/compare_statistical_membership_governance.py
                --cpp $<TARGET_FILE:teaql_statistical_membership_8_2_0_audit>
                --expected ${PROJECT_SOURCE_DIR}/measurements/migration/2026_11_23_rust_8_2_0/statistical_membership_audit_original/original_observations.json)
        add_test(NAME migration_8_2_0_statistical_membership_${mode}_controls
            COMMAND ${Python3_EXECUTABLE} ${teaql_helper_differential_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/statistical_membership_controls.py
                --expected ${PROJECT_SOURCE_DIR}/measurements/migration/2026_11_23_rust_8_2_0/statistical_membership_audit_original/original_observations.json)
        set_tests_properties(migration_8_2_0_statistical_membership_${mode}_governance
            migration_8_2_0_statistical_membership_${mode}_controls PROPERTIES
            LABELS "migration_8_2_0;runtime;statistics;governance;compatibility_exception" TIMEOUT 180
            ENVIRONMENT "TEAQL_LOG_ENDPOINT=off")
        set_tests_properties(migration_8_2_0_runtime_helper_${mode}_differential
            migration_8_2_0_runtime_helper_${mode}_differential_controls PROPERTIES
            LABELS "migration_8_2_0;runtime;request_tree;differential" TIMEOUT 180 ENVIRONMENT "TEAQL_LOG_ENDPOINT=off")
    endforeach()
endif()

add_executable(teaql_runtime_helper_scope_8_2_0_tests teaql_runtime/tests/runtime_helper_scope_8_2_0_tests.cpp)
target_link_libraries(teaql_runtime_helper_scope_8_2_0_tests PRIVATE teaql::provider_sqlite SQLite3::SQLite3)
target_compile_definitions(teaql_runtime_helper_scope_8_2_0_tests PRIVATE TEAQL_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
foreach(contract split metadata named_count scalar_aliases scalar_execution grouped relations facets denial pagination cancellation)
    add_test(NAME migration_8_2_0_runtime_helper_${contract}
        COMMAND teaql_runtime_helper_scope_8_2_0_tests ${contract})
    set_tests_properties(migration_8_2_0_runtime_helper_${contract} PROPERTIES
        LABELS "migration_8_2_0;runtime;request_tree;lifetime" TIMEOUT 60 ENVIRONMENT "TEAQL_LOG_ENDPOINT=off")
endforeach()

add_executable(teaql_query_request_8_2_0_tests teaql_data_service/tests/query_request_8_2_0_tests.cpp)
target_link_libraries(teaql_query_request_8_2_0_tests PRIVATE teaql::provider_sqlite)
add_executable(teaql_query_request_8_2_0_probe tests/migration_8_2_0/query_request_probe.cpp)
target_link_libraries(teaql_query_request_8_2_0_probe PRIVATE teaql::sql teaql::runtime)
foreach(contract binding replacements derivation admission copies bindings cache populations cursor safe tampering credentials render_failure delivery)
    add_test(NAME migration_8_2_0_query_request_${contract}
        COMMAND teaql_query_request_8_2_0_tests ${contract})
    set_tests_properties(migration_8_2_0_query_request_${contract} PROPERTIES
        LABELS "migration_8_2_0;data_service;request_tree;privacy" TIMEOUT 60 ENVIRONMENT "TEAQL_LOG_ENDPOINT=off")
endforeach()

if(Python3_Interpreter_FOUND)
    foreach(mode ordinary optimized)
        set(teaql_query_request_python_flags)
        if(mode STREQUAL "optimized")
            list(APPEND teaql_query_request_python_flags -O)
        endif()
        add_test(NAME migration_8_2_0_query_request_${mode}_differential
            COMMAND teaql_isolated_probe_python ${teaql_query_request_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/compare_query_request.py
                --cpp $<TARGET_FILE:teaql_query_request_8_2_0_probe>
                --expected ${PROJECT_SOURCE_DIR}/measurements/migration/2026_11_23_rust_8_2_0/query_request_original/original_observations.json)
        add_test(NAME migration_8_2_0_query_request_${mode}_controls
            COMMAND ${Python3_EXECUTABLE} ${teaql_query_request_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/query_request_controls.py
                --expected ${PROJECT_SOURCE_DIR}/measurements/migration/2026_11_23_rust_8_2_0/query_request_original/original_observations.json)
        add_test(NAME migration_8_2_0_query_request_${mode}_profile_controls
            COMMAND ${Python3_EXECUTABLE} ${teaql_query_request_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/query_request_profile_controls.py)
        set_tests_properties(migration_8_2_0_query_request_${mode}_differential
            migration_8_2_0_query_request_${mode}_controls migration_8_2_0_query_request_${mode}_profile_controls
            PROPERTIES LABELS "migration_8_2_0;data_service;request_tree;differential" TIMEOUT 180
            ENVIRONMENT "TEAQL_LOG_ENDPOINT=off")
    endforeach()
endif()

add_executable(teaql_statistical_governance_8_2_0_tests teaql_runtime/tests/statistical_governance_8_2_0_tests.cpp)
target_link_libraries(teaql_statistical_governance_8_2_0_tests PRIVATE teaql::provider_sqlite SQLite3::SQLite3)
foreach(contract rows_scopes native_operation denial rewrite introduced_path membership stream incompatible metadata_limits)
    add_test(NAME migration_8_2_0_statistical_governance_${contract}
        COMMAND teaql_statistical_governance_8_2_0_tests ${contract})
    set_tests_properties(migration_8_2_0_statistical_governance_${contract} PROPERTIES
        LABELS "migration_8_2_0;runtime;statistics;governance" TIMEOUT 60 ENVIRONMENT "TEAQL_LOG_ENDPOINT=off")
endforeach()

if(Python3_Interpreter_FOUND)
    foreach(mode ordinary optimized)
        set(teaql_request_tree_python_flags)
        if(mode STREQUAL "optimized")
            list(APPEND teaql_request_tree_python_flags -O)
        endif()
        add_test(NAME migration_8_2_0_request_tree_${mode}_differential
            COMMAND teaql_isolated_probe_python ${teaql_request_tree_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/compare_request_tree.py
                --cpp $<TARGET_FILE:teaql_request_tree_8_2_0_probe>
                --expected ${PROJECT_SOURCE_DIR}/measurements/migration/2026_11_23_rust_8_2_0/request_tree_original/original_observations.json)
        add_test(NAME migration_8_2_0_request_tree_${mode}_controls
            COMMAND ${Python3_EXECUTABLE} ${teaql_request_tree_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/request_tree_controls.py
                --expected ${PROJECT_SOURCE_DIR}/measurements/migration/2026_11_23_rust_8_2_0/request_tree_original/original_observations.json)
        add_test(NAME migration_8_2_0_request_tree_${mode}_profile_controls
            COMMAND ${Python3_EXECUTABLE} ${teaql_request_tree_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/request_tree_profile_controls.py)
        set_tests_properties(migration_8_2_0_request_tree_${mode}_differential migration_8_2_0_request_tree_${mode}_controls
            migration_8_2_0_request_tree_${mode}_profile_controls
            PROPERTIES LABELS "migration_8_2_0;core;request_tree;differential" TIMEOUT 180
            ENVIRONMENT "TEAQL_LOG_ENDPOINT=off")
    endforeach()
endif()

add_executable(teaql_request_tree_8_2_0_tests teaql_core/tests/request_tree_8_2_0_tests.cpp)
target_link_libraries(teaql_request_tree_8_2_0_tests PRIVATE teaql::runtime)
add_executable(teaql_request_tree_8_2_0_probe tests/migration_8_2_0/request_tree_probe.cpp)
target_link_libraries(teaql_request_tree_8_2_0_probe PRIVATE teaql::runtime)
foreach(contract operations scopes identities tree diagnostics ownership provenance cache_keys)
    add_test(NAME migration_8_2_0_request_tree_${contract}
        COMMAND teaql_request_tree_8_2_0_tests ${contract})
    set_tests_properties(migration_8_2_0_request_tree_${contract} PROPERTIES
        LABELS "migration_8_2_0;core;request_tree" TIMEOUT 60 ENVIRONMENT "TEAQL_LOG_ENDPOINT=off")
endforeach()

add_executable(teaql_statistical_execution_8_2_0_tests teaql_sql/tests/statistical_execution_8_2_0_tests.cpp)
target_link_libraries(teaql_statistical_execution_8_2_0_tests PRIVATE teaql::provider_sqlite)
add_executable(teaql_statistical_execution_8_2_0_probe tests/migration_8_2_0/statistical_execution_probe.cpp)
target_link_libraries(teaql_statistical_execution_8_2_0_probe PRIVATE teaql::provider_sqlite)
foreach(contract list stream observed transaction membership cache_privacy routes failures ownership)
    add_test(NAME migration_8_2_0_statistical_execution_${contract}
        COMMAND teaql_statistical_execution_8_2_0_tests ${contract})
    set_tests_properties(migration_8_2_0_statistical_execution_${contract} PROPERTIES
        LABELS "migration_8_2_0;sql;statistics;execution" TIMEOUT 60 ENVIRONMENT "TEAQL_LOG_ENDPOINT=off")
endforeach()

if(Python3_Interpreter_FOUND)
    foreach(mode ordinary optimized)
        set(teaql_statistical_execution_python_flags)
        if(mode STREQUAL "optimized")
            list(APPEND teaql_statistical_execution_python_flags -O)
        endif()
        foreach(gate differential controls)
            if(gate STREQUAL "differential")
                set(teaql_statistical_execution_python teaql_isolated_probe_python)
                set(teaql_statistical_execution_gate compare_statistical_execution.py)
                set(teaql_statistical_execution_candidate --cpp $<TARGET_FILE:teaql_statistical_execution_8_2_0_probe>)
            else()
                set(teaql_statistical_execution_python ${Python3_EXECUTABLE})
                set(teaql_statistical_execution_gate statistical_execution_controls.py)
                set(teaql_statistical_execution_candidate)
            endif()
            add_test(NAME migration_8_2_0_statistical_execution_${mode}_${gate}
                COMMAND ${teaql_statistical_execution_python} ${teaql_statistical_execution_python_flags}
                    ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/${teaql_statistical_execution_gate}
                    ${teaql_statistical_execution_candidate}
                    --expected ${PROJECT_SOURCE_DIR}/measurements/migration/2026_11_23_rust_8_2_0/statistical_execution_original/original_observations.json)
            set_tests_properties(migration_8_2_0_statistical_execution_${mode}_${gate} PROPERTIES
                LABELS "migration_8_2_0;sql;statistics;execution;differential" TIMEOUT 180
                ENVIRONMENT "TEAQL_LOG_ENDPOINT=off")
        endforeach()
    endforeach()
endif()

add_executable(teaql_statistical_sql_8_2_0_tests teaql_sql/tests/statistical_8_2_0_tests.cpp)
target_link_libraries(teaql_statistical_sql_8_2_0_tests PRIVATE teaql::provider_sqlite)
add_executable(teaql_statistical_sql_8_2_0_probe tests/migration_8_2_0/statistical_sql_probe.cpp)
target_link_libraries(teaql_statistical_sql_8_2_0_probe PRIVATE teaql::provider_sqlite)
foreach(contract owner populations parent_bounds root_bounds empty_null parameters multihop grouping cache_privacy decoder invalid membership metadata ownership)
    add_test(NAME migration_8_2_0_statistical_sql_${contract}
        COMMAND teaql_statistical_sql_8_2_0_tests ${contract})
    set_tests_properties(migration_8_2_0_statistical_sql_${contract} PROPERTIES
        LABELS "migration_8_2_0;sql;statistics" TIMEOUT 60 ENVIRONMENT "TEAQL_LOG_ENDPOINT=off")
endforeach()

add_executable(teaql_aggregation_plan_8_2_0_tests teaql_core/tests/aggregation_plan_8_2_0_tests.cpp)
target_link_libraries(teaql_aggregation_plan_8_2_0_tests PRIVATE teaql::runtime)
add_executable(teaql_statistical_plan_8_2_0_probe tests/migration_8_2_0/statistical_plan_probe.cpp)
target_link_libraries(teaql_statistical_plan_8_2_0_probe PRIVATE teaql::runtime)
foreach(contract classification graph budgets dimensions transforms multihop parent_grain metadata_errors aliases measures parameters measure_errors ownership)
    add_test(NAME migration_8_2_0_statistical_plan_${contract}
        COMMAND teaql_aggregation_plan_8_2_0_tests ${contract})
    set_tests_properties(migration_8_2_0_statistical_plan_${contract} PROPERTIES
        LABELS "migration_8_2_0;core;statistics" TIMEOUT 60 ENVIRONMENT "TEAQL_LOG_ENDPOINT=off")
endforeach()

add_executable(teaql_inmemory_8_2_0_tests teaql_runtime/tests/inmemory_8_2_0_tests.cpp)
target_link_libraries(teaql_inmemory_8_2_0_tests PRIVATE teaql::provider_sqlite SQLite3::SQLite3)
add_executable(teaql_inmemory_8_2_0_probe tests/migration_8_2_0/inmemory_probe.cpp)
target_link_libraries(teaql_inmemory_8_2_0_probe PRIVATE teaql::runtime)
foreach(contract integers decimals errors pipeline comparisons distinct failure_order boundaries ownership sql)
    add_test(NAME migration_8_2_0_inmemory_${contract}
        COMMAND teaql_inmemory_8_2_0_tests ${contract})
    set_tests_properties(migration_8_2_0_inmemory_${contract} PROPERTIES
        LABELS "migration_8_2_0;runtime;inmemory" TIMEOUT 30 ENVIRONMENT "TEAQL_LOG_ENDPOINT=off")
endforeach()

add_executable(teaql_graph_recovery_8_2_0_tests teaql_runtime/tests/graph_recovery_8_2_0_tests.cpp)
target_link_libraries(teaql_graph_recovery_8_2_0_tests PRIVATE teaql::provider_sqlite SQLite3::SQLite3)
foreach(contract markers ownership plan graph ledger policy rollback outer admission committed_audit)
    add_test(NAME migration_8_2_0_graph_recovery_${contract}
        COMMAND teaql_graph_recovery_8_2_0_tests ${contract})
    set_tests_properties(migration_8_2_0_graph_recovery_${contract} PROPERTIES
        LABELS "migration_8_2_0;runtime;graph;recovery" TIMEOUT 30 ENVIRONMENT "TEAQL_LOG_ENDPOINT=off")
endforeach()

foreach(contract snapshot_owned snapshot_outer snapshot_privacy snapshot_lifetime snapshot_dynamic)
    add_test(NAME migration_8_2_0_ledger_${contract}
        COMMAND teaql_graph_recovery_8_2_0_tests ${contract})
    set_tests_properties(migration_8_2_0_ledger_${contract} PROPERTIES
        LABELS "migration_8_2_0;runtime;ledger;snapshot" TIMEOUT 30 ENVIRONMENT "TEAQL_LOG_ENDPOINT=off")
endforeach()

foreach(contract mixed cancelled_child cancelled_root rollback stale_child outer commit_failure)
    add_test(NAME migration_8_2_0_ledger_lifecycle_${contract}
        COMMAND teaql_graph_recovery_8_2_0_tests lifecycle_${contract})
    set_tests_properties(migration_8_2_0_ledger_lifecycle_${contract} PROPERTIES
        LABELS "migration_8_2_0;runtime;ledger;lifecycle" TIMEOUT 30 ENVIRONMENT "TEAQL_LOG_ENDPOINT=off")
endforeach()

add_executable(teaql_recovery_command_8_2_0_tests
    teaql_runtime/tests/recovery_command_8_2_0_tests.cpp)
target_link_libraries(teaql_recovery_command_8_2_0_tests PRIVATE teaql::provider_sqlite SQLite3::SQLite3)
foreach(contract command sql compiler_rejections audit runtime runtime_rejections callbacks_privacy pending_cleanup)
    add_test(NAME migration_8_2_0_recovery_command_${contract}
        COMMAND teaql_recovery_command_8_2_0_tests ${contract})
    set_tests_properties(migration_8_2_0_recovery_command_${contract} PROPERTIES
        LABELS "migration_8_2_0;runtime;recovery" TIMEOUT 30 ENVIRONMENT "TEAQL_LOG_ENDPOINT=off")
endforeach()

add_executable(teaql_mutation_version_runtime_8_2_0_tests
    teaql_runtime/tests/mutation_version_runtime_8_2_0_tests.cpp)
target_link_libraries(teaql_mutation_version_runtime_8_2_0_tests PRIVATE teaql::runtime)
foreach(contract update delete recover batch hard_delete graph ledger audit translation)
    add_test(NAME migration_8_2_0_runtime_version_${contract}
        COMMAND teaql_mutation_version_runtime_8_2_0_tests ${contract})
    set_tests_properties(migration_8_2_0_runtime_version_${contract} PROPERTIES
        LABELS "migration_8_2_0;runtime;version" TIMEOUT 30 ENVIRONMENT "TEAQL_LOG_ENDPOINT=off")
endforeach()

add_executable(teaql_mutation_version_8_2_0_tests teaql_sql/tests/mutation_version_8_2_0_tests.cpp)
target_link_libraries(teaql_mutation_version_8_2_0_tests PRIVATE teaql::provider_sqlite SQLite3::SQLite3)
foreach(contract arithmetic diagnostics update batch delete recover sqlite)
    add_test(NAME migration_8_2_0_mutation_version_${contract}
        COMMAND teaql_mutation_version_8_2_0_tests ${contract})
    set_tests_properties(migration_8_2_0_mutation_version_${contract} PROPERTIES
        LABELS "migration_8_2_0;version;sql" TIMEOUT 30 ENVIRONMENT "TEAQL_LOG_ENDPOINT=off")
endforeach()

# Compile the canonical production arithmetic with NDEBUG, independently of the
# Debug core library. This probe needs only the memory package and standard C++.
add_executable(teaql_mutation_version_release_8_2_0_tests
    teaql_core/src/mutation_version.cpp teaql_core/tests/mutation_version_release_8_2_0_tests.cpp)
target_link_libraries(teaql_mutation_version_release_8_2_0_tests PRIVATE teaql::memory)
target_include_directories(teaql_mutation_version_release_8_2_0_tests PRIVATE
    ${PROJECT_SOURCE_DIR}/teaql_core/include)
target_compile_definitions(teaql_mutation_version_release_8_2_0_tests PRIVATE NDEBUG)
target_compile_options(teaql_mutation_version_release_8_2_0_tests PRIVATE -O2)
add_test(NAME migration_8_2_0_mutation_version_release
    COMMAND teaql_mutation_version_release_8_2_0_tests)

add_executable(teaql_save_restoration_8_2_0_tests
    teaql_runtime/tests/save_restoration_8_2_0_tests.cpp)
target_link_libraries(teaql_save_restoration_8_2_0_tests PRIVATE teaql::runtime)
foreach(contract restored proof unknown_null protected_fields aliases atomic_admission graph_walk undo accept exact_values unrelated_intent)
    add_test(NAME migration_8_2_0_save_restoration_${contract}
        COMMAND teaql_save_restoration_8_2_0_tests ${contract})
    set_tests_properties(migration_8_2_0_save_restoration_${contract} PROPERTIES
        LABELS "migration_8_2_0;runtime;mutation;restoration" TIMEOUT 30 ENVIRONMENT "TEAQL_LOG_ENDPOINT=off")
endforeach()

add_executable(teaql_checker_mutation_8_2_0_tests
    teaql_runtime/tests/checker_mutation_8_2_0_tests.cpp)
target_link_libraries(teaql_checker_mutation_8_2_0_tests PRIVATE teaql::provider_sqlite)
foreach(contract effective_intent split_legacy final_repairs automatic_failure automatic_relation
        callback_expiry raw_intent
        isolated_ledger aliases canonical_callbacks mapping_boundaries materialization_failure
        sparse_ownership sqlite_save sqlite_outer_save)
    add_test(NAME migration_8_2_0_checker_mutation_${contract}
        COMMAND teaql_checker_mutation_8_2_0_tests ${contract})
    set_tests_properties(migration_8_2_0_checker_mutation_${contract} PROPERTIES
        LABELS "migration_8_2_0;runtime;checker;mutation" TIMEOUT 30 ENVIRONMENT "TEAQL_LOG_ENDPOINT=off")
endforeach()

add_executable(teaql_context_fix_service_8_2_0_tests
    teaql_runtime/tests/context_fix_service_8_2_0_tests.cpp)
target_link_libraries(teaql_context_fix_service_8_2_0_tests PRIVATE teaql::runtime)
set(context_fix_service_cases defaults prepared failures conversions containers ownership)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT CMAKE_CROSSCOMPILING)
    target_compile_definitions(teaql_context_fix_service_8_2_0_tests PRIVATE
        TEAQL_TEST_ENTROPY_CONTROL=1)
    target_link_options(teaql_context_fix_service_8_2_0_tests PRIVATE "LINKER:--wrap=getrandom")
    list(APPEND context_fix_service_cases entropy entropy_failure)
endif()
if(UNIX AND NOT CMAKE_CROSSCOMPILING)
    list(APPEND context_fix_service_cases reentrant_close)
endif()
foreach(contract IN LISTS context_fix_service_cases)
    add_test(NAME migration_8_2_0_context_fix_service_${contract}
        COMMAND teaql_context_fix_service_8_2_0_tests ${contract})
    set_tests_properties(migration_8_2_0_context_fix_service_${contract} PROPERTIES
        LABELS "migration_8_2_0;runtime;context_fix" TIMEOUT 30 ENVIRONMENT "TEAQL_LOG_ENDPOINT=off")
endforeach()

add_executable(teaql_context_fix_scope_8_2_0_tests
    teaql_runtime/tests/context_fix_scope_8_2_0_tests.cpp)
target_link_libraries(teaql_context_fix_scope_8_2_0_tests PRIVATE teaql::runtime)
foreach(contract business_clock standalone context_isolation graph_context_isolation
        first_poll nested_graph failure_restoration close_and_retention)
    add_test(NAME migration_8_2_0_context_fix_scope_${contract}
        COMMAND teaql_context_fix_scope_8_2_0_tests ${contract})
    set_tests_properties(migration_8_2_0_context_fix_scope_${contract} PROPERTIES
        LABELS "migration_8_2_0;runtime;context_fix" TIMEOUT 30 ENVIRONMENT "TEAQL_LOG_ENDPOINT=off")
endforeach()

add_executable(teaql_model_json_8_2_0_tests teaql_runtime/tests/model_json_8_2_0_tests.cpp)
target_link_libraries(teaql_model_json_8_2_0_tests PRIVATE teaql::runtime)
foreach(contract scalar_round_trip sparse_batch duplicate_keys wrong_names invalid_scalars temporal
        aliases alias_collisions nonfinite_dynamic relations null_relations bounds schema_validation
        model_sharing retention carrier_cycles model_missing reference_mismatch)
    add_test(NAME migration_8_2_0_model_json_${contract}
        COMMAND teaql_model_json_8_2_0_tests ${contract})
    set_tests_properties(migration_8_2_0_model_json_${contract} PROPERTIES
        LABELS "migration_8_2_0;json;model" TIMEOUT 30 ENVIRONMENT "TEAQL_LOG_ENDPOINT=off")
endforeach()
if(UNIX AND NOT CMAKE_CROSSCOMPILING)
    add_test(NAME migration_8_2_0_model_json_reentrant_close
        COMMAND teaql_model_json_8_2_0_tests reentrant_close)
    set_tests_properties(migration_8_2_0_model_json_reentrant_close PROPERTIES
        LABELS "migration_8_2_0;json;model" TIMEOUT 30 ENVIRONMENT "TEAQL_LOG_ENDPOINT=off")
endif()

add_executable(teaql_entity_json_traversal_8_2_0_tests
    teaql_core/tests/entity_json_traversal_8_2_0_tests.cpp)
target_link_libraries(teaql_entity_json_traversal_8_2_0_tests PRIVATE teaql::runtime)
foreach(contract legacy identity depth nodes collision ownership)
    add_test(NAME migration_8_2_0_json_traversal_${contract}
        COMMAND teaql_entity_json_traversal_8_2_0_tests ${contract})
    set_tests_properties(migration_8_2_0_json_traversal_${contract} PROPERTIES
        LABELS "migration_8_2_0;json;traversal" TIMEOUT 30 ENVIRONMENT "TEAQL_LOG_ENDPOINT=off")
endforeach()

if(TEAQL_ENABLE_MODULES)
    add_executable(teaql_inmemory_8_2_0_module_lookup tests/migration_8_2_0/inmemory_module_lookup.cpp)
    set_target_properties(teaql_inmemory_8_2_0_module_lookup PROPERTIES
        CXX_EXTENSIONS OFF CXX_SCAN_FOR_MODULES ON)
    target_link_libraries(teaql_inmemory_8_2_0_module_lookup PRIVATE teaql_runtime_module)
    add_test(NAME migration_8_2_0_inmemory_module_lookup COMMAND teaql_inmemory_8_2_0_module_lookup)
    add_executable(teaql_ledger_snapshot_8_2_0_module_lookup
        tests/migration_8_2_0/ledger_snapshot_module_lookup.cpp)
    set_target_properties(teaql_ledger_snapshot_8_2_0_module_lookup PROPERTIES
        CXX_EXTENSIONS OFF CXX_SCAN_FOR_MODULES ON)
    target_link_libraries(teaql_ledger_snapshot_8_2_0_module_lookup PRIVATE teaql_runtime_module)
    add_test(NAME migration_8_2_0_ledger_snapshot_module_lookup
        COMMAND teaql_ledger_snapshot_8_2_0_module_lookup)
    add_executable(teaql_graph_recovery_8_2_0_module_lookup tests/migration_8_2_0/graph_recovery_module_lookup.cpp)
    set_target_properties(teaql_graph_recovery_8_2_0_module_lookup PROPERTIES
        CXX_EXTENSIONS OFF CXX_SCAN_FOR_MODULES ON)
    target_link_libraries(teaql_graph_recovery_8_2_0_module_lookup PRIVATE teaql_runtime_module)
    add_test(NAME migration_8_2_0_graph_recovery_module_lookup
        COMMAND teaql_graph_recovery_8_2_0_module_lookup)
    add_executable(teaql_recovery_command_8_2_0_module_lookup
        tests/migration_8_2_0/recovery_command_module_lookup.cpp)
    set_target_properties(teaql_recovery_command_8_2_0_module_lookup PROPERTIES
        CXX_EXTENSIONS OFF CXX_SCAN_FOR_MODULES ON)
    target_link_libraries(teaql_recovery_command_8_2_0_module_lookup PRIVATE teaql_runtime_module)
    add_test(NAME migration_8_2_0_recovery_command_module_lookup
        COMMAND teaql_recovery_command_8_2_0_module_lookup)
    add_executable(teaql_runtime_version_8_2_0_module_lookup
        tests/migration_8_2_0/runtime_version_module_lookup.cpp)
    set_target_properties(teaql_runtime_version_8_2_0_module_lookup PROPERTIES
        CXX_EXTENSIONS OFF CXX_SCAN_FOR_MODULES ON)
    target_link_libraries(teaql_runtime_version_8_2_0_module_lookup PRIVATE teaql_runtime_module)
    add_test(NAME migration_8_2_0_runtime_version_module_lookup
        COMMAND teaql_runtime_version_8_2_0_module_lookup)
    add_executable(teaql_mutation_version_8_2_0_module_lookup
        tests/migration_8_2_0/mutation_version_module_lookup.cpp)
    set_target_properties(teaql_mutation_version_8_2_0_module_lookup PROPERTIES
        CXX_EXTENSIONS OFF CXX_SCAN_FOR_MODULES ON)
    target_link_libraries(teaql_mutation_version_8_2_0_module_lookup PRIVATE teaql_core_module)
    add_test(NAME migration_8_2_0_mutation_version_module_lookup
        COMMAND teaql_mutation_version_8_2_0_module_lookup)
    add_executable(teaql_checker_mutation_8_2_0_module_lookup
        tests/migration_8_2_0/checker_mutation_module_lookup.cpp)
    set_target_properties(teaql_checker_mutation_8_2_0_module_lookup PROPERTIES
        CXX_EXTENSIONS OFF CXX_SCAN_FOR_MODULES ON)
    target_link_libraries(teaql_checker_mutation_8_2_0_module_lookup PRIVATE teaql_runtime_module)
    add_test(NAME migration_8_2_0_checker_mutation_module_lookup
        COMMAND teaql_checker_mutation_8_2_0_module_lookup)
    set_tests_properties(migration_8_2_0_checker_mutation_module_lookup PROPERTIES
        LABELS "migration_8_2_0;checker;modules" TIMEOUT 30 ENVIRONMENT "TEAQL_LOG_ENDPOINT=off")
    add_executable(teaql_context_fix_8_2_0_module_lookup
        tests/migration_8_2_0/context_fix_module_lookup.cpp)
    set_target_properties(teaql_context_fix_8_2_0_module_lookup PROPERTIES
        CXX_EXTENSIONS OFF CXX_SCAN_FOR_MODULES ON)
    target_link_libraries(teaql_context_fix_8_2_0_module_lookup PRIVATE teaql_runtime_module)
    add_test(NAME migration_8_2_0_context_fix_module_lookup
        COMMAND teaql_context_fix_8_2_0_module_lookup)
    add_executable(teaql_model_json_8_2_0_module_lookup
        tests/migration_8_2_0/model_json_module_lookup.cpp)
    set_target_properties(teaql_model_json_8_2_0_module_lookup PROPERTIES
        CXX_EXTENSIONS OFF CXX_SCAN_FOR_MODULES ON)
    target_link_libraries(teaql_model_json_8_2_0_module_lookup PRIVATE teaql_runtime_module)
    add_test(NAME migration_8_2_0_model_json_module_lookup
        COMMAND teaql_model_json_8_2_0_module_lookup)
    add_executable(teaql_entity_json_8_2_0_module_lookup
        tests/migration_8_2_0/entity_json_module_lookup.cpp)
    set_target_properties(teaql_entity_json_8_2_0_module_lookup PROPERTIES
        CXX_EXTENSIONS OFF CXX_SCAN_FOR_MODULES ON)
    target_link_libraries(teaql_entity_json_8_2_0_module_lookup PRIVATE teaql_core_module)
    add_test(NAME migration_8_2_0_json_module_lookup
        COMMAND teaql_entity_json_8_2_0_module_lookup)
endif()

add_executable(teaql_binary_8_2_0_tests
    teaql_provider_sqlite/tests/binary_8_2_0_tests.cpp)
target_link_libraries(teaql_binary_8_2_0_tests PRIVATE teaql::provider_sqlite SQLite3::SQLite3)
foreach(contract value base64 ownership sqlite metadata json identities privacy dynamic_storage)
    add_test(NAME migration_8_2_0_binary_${contract}
        COMMAND teaql_binary_8_2_0_tests ${contract})
    set_tests_properties(migration_8_2_0_binary_${contract} PROPERTIES
        LABELS "migration_8_2_0;binary;sqlite" TIMEOUT 30 ENVIRONMENT "TEAQL_LOG_ENDPOINT=off")
endforeach()

add_executable(teaql_id_admission_8_2_0_tests
    teaql_runtime/tests/id_admission_8_2_0_tests.cpp)
target_link_libraries(teaql_id_admission_8_2_0_tests PRIVATE teaql::runtime)
foreach(contract counter_boundaries context_zero context_error concurrent_last_ids)
    add_test(NAME migration_8_2_0_id_${contract}
        COMMAND teaql_id_admission_8_2_0_tests ${contract})
    set_tests_properties(migration_8_2_0_id_${contract} PROPERTIES
        LABELS "migration_8_2_0;runtime;ids" TIMEOUT 30)
endforeach()

add_executable(teaql_scalar_admission_8_2_0_tests
    teaql_runtime/tests/scalar_admission_8_2_0_tests.cpp)
target_link_libraries(teaql_scalar_admission_8_2_0_tests PRIVATE teaql::runtime)
foreach(contract exact_integers integer_metadata checker final_plan fix_order create_payload integer_json)
    add_test(NAME migration_8_2_0_scalar_${contract}
        COMMAND teaql_scalar_admission_8_2_0_tests ${contract})
    set_tests_properties(migration_8_2_0_scalar_${contract} PROPERTIES
        LABELS "migration_8_2_0;runtime;scalars" TIMEOUT 30)
endforeach()

add_executable(teaql_entity_creation_8_2_0_tests
    teaql_runtime/tests/entity_creation_8_2_0_tests.cpp)
target_link_libraries(teaql_entity_creation_8_2_0_tests PRIVATE teaql::provider_sqlite)
foreach(contract zero configured_error exhausted binding_intent error_lifetime canonical_identity inherited_identity)
    add_test(NAME migration_8_2_0_creation_${contract}
        COMMAND teaql_entity_creation_8_2_0_tests ${contract})
    set_tests_properties(migration_8_2_0_creation_${contract} PROPERTIES
        LABELS "migration_8_2_0;runtime;creation" TIMEOUT 30)
endforeach()

add_executable(teaql_context_roots_8_2_0_tests
    teaql_runtime/tests/context_roots_8_2_0_tests.cpp)
target_link_libraries(teaql_context_roots_8_2_0_tests PRIVATE teaql::provider_sqlite)
foreach(contract metadata owners missing before_fix pending dynamic selected_paths views_retention shortest_paths vocabulary sqlite_save)
    add_test(NAME migration_8_2_0_context_roots_${contract}
        COMMAND teaql_context_roots_8_2_0_tests ${contract})
    set_tests_properties(migration_8_2_0_context_roots_${contract} PROPERTIES
        LABELS "migration_8_2_0;runtime;context_roots" TIMEOUT 30)
endforeach()

if(UNIX AND NOT CMAKE_CROSSCOMPILING)
    add_test(NAME migration_8_2_0_context_roots_reentrant_identity
        COMMAND teaql_context_roots_8_2_0_tests reentrant_identity)
    set_tests_properties(migration_8_2_0_context_roots_reentrant_identity PROPERTIES
        LABELS "migration_8_2_0;runtime;context_roots" TIMEOUT 30)
endif()

if(Python3_Interpreter_FOUND AND NOT CMAKE_CROSSCOMPILING)
    set(teaql_statistical_sql_observations
        ${PROJECT_SOURCE_DIR}/measurements/migration/2026_11_23_rust_8_2_0/statistical_sql_original/original_observations.json)
    foreach(mode ordinary optimized)
        set(teaql_statistical_sql_python_flags)
        if(mode STREQUAL "optimized")
            list(APPEND teaql_statistical_sql_python_flags -O)
        endif()
        add_test(NAME migration_8_2_0_statistical_sql_${mode}_differential
            COMMAND ${Python3_EXECUTABLE} ${teaql_statistical_sql_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/compare_statistical_sql.py
                --cpp $<TARGET_FILE:teaql_statistical_sql_8_2_0_probe> --expected ${teaql_statistical_sql_observations})
        add_test(NAME migration_8_2_0_statistical_sql_${mode}_controls
            COMMAND ${Python3_EXECUTABLE} ${teaql_statistical_sql_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/statistical_sql_controls.py
                --expected ${teaql_statistical_sql_observations})
        set_tests_properties(migration_8_2_0_statistical_sql_${mode}_differential
            migration_8_2_0_statistical_sql_${mode}_controls PROPERTIES
            LABELS "migration_8_2_0;sql;statistics" TIMEOUT 90)
    endforeach()

    set(teaql_statistical_plan_observations
        ${PROJECT_SOURCE_DIR}/measurements/migration/2026_11_23_rust_8_2_0/statistical_plan_original/original_observations.json)
    foreach(mode ordinary optimized)
        set(teaql_statistical_python_flags)
        if(mode STREQUAL "optimized")
            list(APPEND teaql_statistical_python_flags -O)
        endif()
        add_test(NAME migration_8_2_0_statistical_plan_${mode}_differential
            COMMAND ${Python3_EXECUTABLE} ${teaql_statistical_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/compare_statistical_plan.py
                --cpp $<TARGET_FILE:teaql_statistical_plan_8_2_0_probe> --expected ${teaql_statistical_plan_observations})
        add_test(NAME migration_8_2_0_statistical_plan_${mode}_controls
            COMMAND ${Python3_EXECUTABLE} ${teaql_statistical_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/statistical_plan_controls.py
                --expected ${teaql_statistical_plan_observations})
        set_tests_properties(migration_8_2_0_statistical_plan_${mode}_differential
            migration_8_2_0_statistical_plan_${mode}_controls PROPERTIES
            LABELS "migration_8_2_0;core;statistics" TIMEOUT 90)
    endforeach()

    set(teaql_inmemory_8_2_0_observations
        ${PROJECT_SOURCE_DIR}/measurements/migration/2026_11_23_rust_8_2_0/inmemory_original_observations.json)
    add_test(NAME migration_8_2_0_inmemory_differential COMMAND ${Python3_EXECUTABLE}
        ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/compare_inmemory.py
        --cpp $<TARGET_FILE:teaql_inmemory_8_2_0_probe> --expected ${teaql_inmemory_8_2_0_observations})
    add_test(NAME migration_8_2_0_inmemory_controls COMMAND ${Python3_EXECUTABLE}
        ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/inmemory_controls.py
        --expected ${teaql_inmemory_8_2_0_observations})
    add_test(NAME migration_8_2_0_inmemory_optimized_controls COMMAND ${Python3_EXECUTABLE} -O
        ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/inmemory_controls.py
        --expected ${teaql_inmemory_8_2_0_observations})
    set_tests_properties(migration_8_2_0_inmemory_differential migration_8_2_0_inmemory_controls
        migration_8_2_0_inmemory_optimized_controls PROPERTIES LABELS "migration_8_2_0;runtime;inmemory" TIMEOUT 90)
    add_test(NAME migration_8_2_0_model_json_controls
        COMMAND ${Python3_EXECUTABLE}
            ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/model_json_controls.py)
    add_test(NAME migration_8_2_0_model_json_optimized_controls
        COMMAND ${Python3_EXECUTABLE} -O
            ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/model_json_controls.py)
    set_tests_properties(migration_8_2_0_model_json_controls
        migration_8_2_0_model_json_optimized_controls PROPERTIES
        LABELS "migration_8_2_0;json;model" TIMEOUT 60)
    add_test(NAME migration_8_2_0_source_inventory
        COMMAND ${Python3_EXECUTABLE}
            ${PROJECT_SOURCE_DIR}/scripts/migration_source_inventory_8_2_0.py --check)
    add_test(NAME migration_8_2_0_source_inventory_controls
        COMMAND ${Python3_EXECUTABLE}
            ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/source_inventory_controls.py)
    set_tests_properties(migration_8_2_0_source_inventory
        migration_8_2_0_source_inventory_controls PROPERTIES
        LABELS "migration_8_2_0;source_inventory" TIMEOUT 60)
endif()

# Versioned standalone logging observers retain the complete original corpus.
add_executable(teaql_standalone_logging_8_2_0_probe tests/migration_8_2_0/standalone_logging_probe.cpp)
target_link_libraries(teaql_standalone_logging_8_2_0_probe PRIVATE teaql::runtime)
add_executable(teaql_log_manager_lifecycle_8_2_0_tests teaql_runtime/tests/log_manager_lifecycle_8_2_0_tests.cpp)
target_link_libraries(teaql_log_manager_lifecycle_8_2_0_tests PRIVATE teaql::runtime Threads::Threads)
if(Python3_Interpreter_FOUND)
    set(teaql_log_manager_lifecycle_contracts warning domains quiescence global_cold
        scope_rejection threads dead_resource file_failure warning_failure)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT CMAKE_CROSSCOMPILING)
        include(CheckCXXSourceCompiles)
        check_cxx_source_compiles([=[
#include <cstdio>
#ifndef __GLIBC__
#error Native glibc stdio is required for this test transport
#endif
int main() {
    FILE* saved = stdout;
    stdout = saved;
    return 0;
}
]=] TEAQL_NATIVE_GLIBC_STDIO_FIXTURE)
        if(TEAQL_NATIVE_GLIBC_STDIO_FIXTURE)
            list(APPEND teaql_log_manager_lifecycle_contracts reentrant_audit reentrant_sql
                reentrant_sensitive_audit reentrant_sensitive_sql reentrant_warning
                reentrant_global reentrant_field)
        endif()
    endif()
    foreach(contract IN LISTS teaql_log_manager_lifecycle_contracts)
        add_test(NAME migration_8_2_0_log_manager_lifecycle_${contract}
            COMMAND ${Python3_EXECUTABLE}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/run_log_manager_lifecycle_native.py
                --cpp $<TARGET_FILE:teaql_log_manager_lifecycle_8_2_0_tests> --contract ${contract})
        set_tests_properties(migration_8_2_0_log_manager_lifecycle_${contract} PROPERTIES
            LABELS "migration_8_2_0;runtime;logging;lifetime" TIMEOUT 60)
    endforeach()
    foreach(mode ordinary optimized)
        set(teaql_lifecycle_python_flags)
        if(mode STREQUAL "optimized")
            list(APPEND teaql_lifecycle_python_flags -O)
        endif()
        add_test(NAME migration_8_2_0_log_manager_lifecycle_${mode}_controls
            COMMAND ${Python3_EXECUTABLE} ${teaql_lifecycle_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/log_manager_lifecycle_controls.py)
        set_tests_properties(migration_8_2_0_log_manager_lifecycle_${mode}_controls PROPERTIES
            LABELS "migration_8_2_0;runtime;logging;lifetime;controls" TIMEOUT 60)
    endforeach()
endif()
if(Python3_Interpreter_FOUND)
    foreach(mode ordinary optimized)
        set(teaql_standalone_python_flags)
        if(mode STREQUAL "optimized")
            list(APPEND teaql_standalone_python_flags -O)
        endif()
        add_test(NAME migration_8_2_0_standalone_logging_${mode}_differential
            COMMAND ${Python3_EXECUTABLE} ${teaql_standalone_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/compare_standalone_logging.py
                --cpp $<TARGET_FILE:teaql_standalone_logging_8_2_0_probe>
                --expected ${PROJECT_SOURCE_DIR}/measurements/migration/2026_11_23_rust_8_2_0/standalone_logging_original/original_observations.json)
        add_test(NAME migration_8_2_0_standalone_logging_${mode}_controls
            COMMAND ${Python3_EXECUTABLE} ${teaql_standalone_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/standalone_logging_controls.py
                --expected ${PROJECT_SOURCE_DIR}/measurements/migration/2026_11_23_rust_8_2_0/standalone_logging_original/original_observations.json
                --original-test-log ${PROJECT_SOURCE_DIR}/measurements/migration/2026_11_23_rust_8_2_0/standalone_logging_original/original_1.log)
        set_tests_properties(migration_8_2_0_standalone_logging_${mode}_differential
            migration_8_2_0_standalone_logging_${mode}_controls PROPERTIES
            LABELS "migration_8_2_0;runtime;logging;standalone;differential;privacy" TIMEOUT 180)
    endforeach()
endif()

add_executable(teaql_indexed_mutation_values_8_2_0_tests
    ${PROJECT_SOURCE_DIR}/teaql_core/tests/indexed_mutation_values_8_2_0_tests.cpp)
target_link_libraries(teaql_indexed_mutation_values_8_2_0_tests PRIVATE teaql::runtime)
set_target_properties(teaql_indexed_mutation_values_8_2_0_tests PROPERTIES CXX_EXTENSIONS OFF)
add_test(NAME migration_8_2_0_indexed_mutation_values_ownership
    COMMAND teaql_indexed_mutation_values_8_2_0_tests)
set_tests_properties(migration_8_2_0_indexed_mutation_values_ownership PROPERTIES LABELS migration_8_2_0)

add_executable(teaql_indexed_mutation_values_8_2_0_probe
    ${PROJECT_SOURCE_DIR}/tests/parity/indexed_mutation_values_8_2_0_probe.cpp)
target_include_directories(teaql_indexed_mutation_values_8_2_0_probe PRIVATE ${PROJECT_SOURCE_DIR}/tests/support)
target_link_libraries(teaql_indexed_mutation_values_8_2_0_probe PRIVATE teaql::core)
set_target_properties(teaql_indexed_mutation_values_8_2_0_probe PROPERTIES CXX_EXTENSIONS OFF)

foreach(mode ordinary optimized)
    set(teaql_indexed_mutation_python_flags)
    if(mode STREQUAL "optimized")
        list(APPEND teaql_indexed_mutation_python_flags -O)
    endif()
    add_test(NAME migration_8_2_0_indexed_mutation_values_${mode}_compare
        COMMAND ${Python3_EXECUTABLE} ${teaql_indexed_mutation_python_flags}
            ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/indexed_mutation_values_contract.py
            --cpp $<TARGET_FILE:teaql_indexed_mutation_values_8_2_0_probe>)
    add_test(NAME migration_8_2_0_indexed_mutation_values_${mode}_controls
        COMMAND ${Python3_EXECUTABLE} ${teaql_indexed_mutation_python_flags}
            ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/indexed_mutation_values_controls.py)
    set_tests_properties(migration_8_2_0_indexed_mutation_values_${mode}_compare
        migration_8_2_0_indexed_mutation_values_${mode}_controls PROPERTIES LABELS migration_8_2_0)
endforeach()

foreach(mode ordinary optimized)
    set(teaql_indexed_mutation_compiler_flags)
    if(mode STREQUAL "optimized")
        list(APPEND teaql_indexed_mutation_compiler_flags -O)
    endif()
    add_test(NAME migration_8_2_0_indexed_mutation_values_${mode}_compiler
        COMMAND ${Python3_EXECUTABLE} ${teaql_indexed_mutation_compiler_flags}
            ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/indexed_mutation_values_compiler.py)
    set_tests_properties(migration_8_2_0_indexed_mutation_values_${mode}_compiler PROPERTIES LABELS migration_8_2_0)
endforeach()

add_executable(teaql_pending_dynamic_sqlite_8_2_0_tests
    ${PROJECT_SOURCE_DIR}/teaql_runtime/tests/pending_dynamic_sqlite_8_2_0_tests.cpp)
target_include_directories(teaql_pending_dynamic_sqlite_8_2_0_tests PRIVATE ${PROJECT_SOURCE_DIR}/tests/support)
target_link_libraries(teaql_pending_dynamic_sqlite_8_2_0_tests PRIVATE teaql::provider_sqlite)
foreach(layout named indexed)
    foreach(action changed null reject retry policy_denied)
        add_test(NAME migration_8_2_0_pending_dynamic_sqlite_${layout}_${action}
            COMMAND teaql_pending_dynamic_sqlite_8_2_0_tests ${layout} ${action})
        set_tests_properties(migration_8_2_0_pending_dynamic_sqlite_${layout}_${action}
            PROPERTIES LABELS "migration_8_2_0;runtime;sqlite;mutation" TIMEOUT 60)
    endforeach()
endforeach()

add_executable(teaql_finalized_consumers_8_2_0_tests
    ${PROJECT_SOURCE_DIR}/teaql_runtime/tests/finalized_consumers_8_2_0_tests.cpp)
target_include_directories(teaql_finalized_consumers_8_2_0_tests PRIVATE ${PROJECT_SOURCE_DIR}/tests/support)
target_link_libraries(teaql_finalized_consumers_8_2_0_tests PRIVATE teaql::runtime)
foreach(contract checker aliases plans borrowing lifetime privacy preflight)
    add_test(NAME migration_8_2_0_finalized_consumers_${contract}
        COMMAND teaql_finalized_consumers_8_2_0_tests ${contract})
    set_tests_properties(migration_8_2_0_finalized_consumers_${contract} PROPERTIES LABELS migration_8_2_0)
endforeach()

add_executable(teaql_finalized_consumers_8_2_0_probe
    ${PROJECT_SOURCE_DIR}/tests/parity/finalized_consumers_8_2_0_probe.cpp)
target_include_directories(teaql_finalized_consumers_8_2_0_probe PRIVATE ${PROJECT_SOURCE_DIR}/tests/support)
target_link_libraries(teaql_finalized_consumers_8_2_0_probe PRIVATE teaql::runtime)
foreach(mode ordinary optimized)
    set(teaql_finalized_python_flags)
    if(mode STREQUAL "optimized")
        list(APPEND teaql_finalized_python_flags -O)
    endif()
    add_test(NAME migration_8_2_0_finalized_consumers_${mode}_compare
        COMMAND ${Python3_EXECUTABLE} -B ${teaql_finalized_python_flags}
            ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/finalized_consumers_contract.py
            --cpp $<TARGET_FILE:teaql_finalized_consumers_8_2_0_probe>)
    set_tests_properties(migration_8_2_0_finalized_consumers_${mode}_compare PROPERTIES LABELS migration_8_2_0)
endforeach()

foreach(mode ordinary optimized)
    set(teaql_finalized_consumers_control_flags)
    if(mode STREQUAL "optimized")
        list(APPEND teaql_finalized_consumers_control_flags -O)
    endif()
    add_test(NAME migration_8_2_0_finalized_consumers_${mode}_controls
        COMMAND ${Python3_EXECUTABLE} -B ${teaql_finalized_consumers_control_flags}
            ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/finalized_consumers_controls.py)
    set_tests_properties(migration_8_2_0_finalized_consumers_${mode}_controls PROPERTIES LABELS migration_8_2_0)
endforeach()

add_executable(teaql_finalized_dynamic_admission_8_2_0_tests
    ${PROJECT_SOURCE_DIR}/teaql_runtime/tests/finalized_dynamic_admission_8_2_0_tests.cpp)
target_include_directories(teaql_finalized_dynamic_admission_8_2_0_tests PRIVATE ${PROJECT_SOURCE_DIR}/tests/support)
target_link_libraries(teaql_finalized_dynamic_admission_8_2_0_tests PRIVATE teaql::provider_sqlite)
foreach(contract trusted_dynamic foreign_dynamic named_first_foreign_dynamic)
    add_test(NAME migration_8_2_0_finalized_consumers_${contract}
        COMMAND teaql_finalized_dynamic_admission_8_2_0_tests ${contract})
    set_tests_properties(migration_8_2_0_finalized_consumers_${contract} PROPERTIES LABELS migration_8_2_0)
endforeach()

add_executable(teaql_query_provenance_8_2_0_probe tests/parity/query_provenance_8_2_0_probe.cpp)
target_link_libraries(teaql_query_provenance_8_2_0_probe PRIVATE teaql::runtime)
if(Python3_Interpreter_FOUND AND NOT CMAKE_CROSSCOMPILING)
    foreach(mode ordinary optimized)
        set(teaql_query_provenance_flags)
        if(mode STREQUAL "optimized")
            list(APPEND teaql_query_provenance_flags -O)
        endif()
        add_test(NAME migration_8_2_0_query_provenance_${mode}_compare
            COMMAND ${Python3_EXECUTABLE} -B ${teaql_query_provenance_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/query_provenance_receipt.py
                --cpp $<TARGET_FILE:teaql_query_provenance_8_2_0_probe>)
        set_tests_properties(migration_8_2_0_query_provenance_${mode}_compare PROPERTIES
            LABELS "migration_8_2_0;query;parity" TIMEOUT 180)
    endforeach()
endif()

add_executable(teaql_query_provenance_lifetime_8_2_0_tests
    teaql_core/tests/query_provenance_lifetime_8_2_0_tests.cpp)
target_link_libraries(teaql_query_provenance_lifetime_8_2_0_tests PRIVATE teaql::runtime)
add_test(NAME migration_8_2_0_query_provenance_lifetime
    COMMAND teaql_query_provenance_lifetime_8_2_0_tests)
if(Python3_Interpreter_FOUND AND NOT CMAKE_CROSSCOMPILING)
    foreach(mode ordinary optimized)
        set(flags)
        if(mode STREQUAL "optimized")
            list(APPEND flags -O)
        endif()
        add_test(NAME migration_8_2_0_query_provenance_${mode}_controls
            COMMAND ${Python3_EXECUTABLE} -B ${flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/query_provenance_controls.py)
    endforeach()
endif()

add_executable(teaql_rollup_navigation_8_2_0_probe tests/parity/rollup_navigation_8_2_0_probe.cpp)
target_link_libraries(teaql_rollup_navigation_8_2_0_probe PRIVATE teaql::runtime)

add_executable(teaql_rollup_navigation_lifetime_8_2_0_tests
    teaql_core/tests/rollup_navigation_lifetime_8_2_0_tests.cpp)
target_link_libraries(teaql_rollup_navigation_lifetime_8_2_0_tests PRIVATE teaql::runtime)
add_test(NAME migration_8_2_0_rollup_navigation_lifetime COMMAND teaql_rollup_navigation_lifetime_8_2_0_tests)
add_executable(teaql_rollup_navigation_sqlite_8_2_0_tests
    teaql_runtime/tests/rollup_navigation_sqlite_8_2_0_tests.cpp)
target_link_libraries(teaql_rollup_navigation_sqlite_8_2_0_tests PRIVATE teaql::provider_sqlite SQLite3::SQLite3)
foreach(scenario preserve_business clear_navigation unrelated deny_before deny_after statistical_denial invalid_metadata foreign_scope)
    add_test(NAME migration_8_2_0_rollup_navigation_sqlite_${scenario}
        COMMAND teaql_rollup_navigation_sqlite_8_2_0_tests ${scenario})
    set_tests_properties(migration_8_2_0_rollup_navigation_sqlite_${scenario} PROPERTIES
        LABELS "migration_8_2_0;navigation;sqlite;governance" TIMEOUT 60 ENVIRONMENT "TEAQL_LOG_ENDPOINT=off")
endforeach()
if(Python3_Interpreter_FOUND AND NOT CMAKE_CROSSCOMPILING)
    foreach(mode ordinary optimized)
        set(flags)
        if(mode STREQUAL "optimized")
            list(APPEND flags -O)
        endif()
        foreach(gate compare controls)
            set(extra)
            if(gate STREQUAL "controls")
                list(APPEND extra --controls)
            endif()
            add_test(NAME migration_8_2_0_rollup_navigation_${mode}_${gate}
                COMMAND ${Python3_EXECUTABLE} -B ${flags}
                    ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/rollup_navigation_qualification.py
                    --cpp $<TARGET_FILE:teaql_rollup_navigation_8_2_0_probe> ${extra})
            set_tests_properties(migration_8_2_0_rollup_navigation_${mode}_${gate} PROPERTIES
                LABELS "migration_8_2_0;navigation;parity;controls" TIMEOUT 180)
        endforeach()
    endforeach()
endif()

add_executable(teaql_context_id_8_2_0_probe tests/parity/context_id_8_2_0_probe.cpp)
target_link_libraries(teaql_context_id_8_2_0_probe PRIVATE teaql::runtime)
if(Python3_Interpreter_FOUND AND NOT CMAKE_CROSSCOMPILING)
    foreach(mode ordinary optimized)
        set(flags)
        if(mode STREQUAL "optimized")
            list(APPEND flags -O)
        endif()
        foreach(gate compare controls)
            set(extra)
            if(gate STREQUAL "controls")
                list(APPEND extra --controls)
            endif()
            add_test(NAME migration_8_2_0_context_id_${mode}_${gate}
                COMMAND ${Python3_EXECUTABLE} -B ${flags}
                    ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/context_id_qualification.py
                    --cpp $<TARGET_FILE:teaql_context_id_8_2_0_probe> ${extra})
            set_tests_properties(migration_8_2_0_context_id_${mode}_${gate} PROPERTIES
                LABELS "migration_8_2_0;runtime;ids;parity" TIMEOUT 180)
        endforeach()
    endforeach()
endif()

if(Python3_Interpreter_FOUND AND NOT CMAKE_CROSSCOMPILING)
    foreach(mode ordinary optimized)
        set(flags)
        if(mode STREQUAL "optimized")
            list(APPEND flags -O)
        endif()
        foreach(gate compare controls)
            set(extra)
            if(gate STREQUAL "controls")
                list(APPEND extra --controls)
            endif()
            set(teaql_model_json_python ${Python3_EXECUTABLE})
            if(gate STREQUAL "compare")
                set(teaql_model_json_python teaql_isolated_probe_python)
            endif()
            add_test(NAME migration_8_2_0_model_json_retained_${mode}_${gate}
                COMMAND ${teaql_model_json_python} -B ${flags}
                    ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/model_json_qualification.py
                    --cpp $<TARGET_FILE:teaql_model_json_8_2_0_tests> ${extra})
            set_tests_properties(migration_8_2_0_model_json_retained_${mode}_${gate} PROPERTIES
                LABELS "migration_8_2_0;runtime;json;parity" TIMEOUT 180 ENVIRONMENT "TEAQL_LOG_ENDPOINT=off")
        endforeach()
    endforeach()
endif()

include(${PROJECT_SOURCE_DIR}/cmake/shared_observation_8_2_0.cmake)

include(${PROJECT_SOURCE_DIR}/cmake/runtime_logger_constructors_8_2_0.cmake)
