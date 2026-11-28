# Keep unchanged 5.0.6 observers separate from current runtime unit execution.
include_guard(GLOBAL)
if(NOT BUILD_TESTING OR CMAKE_CROSSCOMPILING OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8
        OR NOT CMAKE_SYSTEM_NAME STREQUAL "Linux"
        OR NOT CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|amd64|AMD64)$"
        OR NOT EXISTS "${PROJECT_SOURCE_DIR}/migration_targets.lock.json")
    return()
endif()
file(READ "${PROJECT_SOURCE_DIR}/migration_targets.lock.json" teaql_entity_migration_targets)
string(JSON teaql_entity_migration_runtime GET "${teaql_entity_migration_targets}" runtime version)
if(NOT teaql_entity_migration_runtime STREQUAL "8.2.0" OR NOT Python3_Interpreter_FOUND)
    message(FATAL_ERROR "Review historical entity-runtime routing and activate the locked migration tools")
endif()
set(TEAQL_HISTORICAL_ENTITY_RUNTIME_ROUTING ON)
set(teaql_entity_default_evidence
    "${PROJECT_SOURCE_DIR}/measurements/migration/2026_11_23_rust_8_2_0/historical_entity_runtime_original")
if(NOT EXISTS "${teaql_entity_default_evidence}/report.json")
    set(teaql_entity_default_evidence "${PROJECT_BINARY_DIR}/historical_evidence/entity_runtime_5_0_6")
endif()
set(TEAQL_HISTORICAL_ENTITY_RUNTIME_EVIDENCE "${teaql_entity_default_evidence}" CACHE PATH
    "Complete original entity-runtime receipt; initialize with teaql_historical_entity_runtime_replay")
get_filename_component(TEAQL_HISTORICAL_ENTITY_RUNTIME_EVIDENCE
    "${TEAQL_HISTORICAL_ENTITY_RUNTIME_EVIDENCE}" ABSOLUTE BASE_DIR "${PROJECT_BINARY_DIR}")
set(teaql_historical_entity_runtime_names
    entity_runtime_rust_parity entity_runtime_model_rust_parity dynamic_ledger_rust_parity
    json_graph_views_rust_parity loaded_view_move_rust_parity entity_runtime_equality_rust_parity
    entity_runtime_dynamic_debug_rust_parity parity_entity_runtime_driver_controls
    module_entity_runtime_rust_parity module_entity_runtime_model_rust_parity
    module_dynamic_ledger_rust_parity module_json_graph_views_rust_parity
    module_loaded_view_move_rust_parity module_entity_runtime_equality_rust_parity
    module_entity_runtime_dynamic_debug_rust_parity)

add_custom_target(teaql_historical_entity_runtime_replay
    COMMAND ${Python3_EXECUTABLE} -B
        ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/historical_entity_runtime.py
        --record-directory ${TEAQL_HISTORICAL_ENTITY_RUNTIME_EVIDENCE} --reuse-checked
    WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
    COMMENT "Execute or strictly reuse the complete unchanged 5.0.6 entity-runtime checkpoint"
    VERBATIM)

function(teaql_historical_entity_runtime_target target)
    add_custom_target(${target} DEPENDS teaql_historical_entity_runtime_replay)
    set_property(TARGET ${target} PROPERTY TEAQL_REFERENCE_ROLE historical_5_0_6)
endfunction()

function(teaql_historical_entity_runtime_test name)
    if(NOT name IN_LIST teaql_historical_entity_runtime_names)
        message(FATAL_ERROR "An unqualified check cannot use historical entity-runtime evidence: ${name}")
    endif()
    add_test(NAME ${name} COMMAND ${Python3_EXECUTABLE} -B
        ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/historical_entity_runtime.py
        --record-directory ${TEAQL_HISTORICAL_ENTITY_RUNTIME_EVIDENCE} --check-test ${name})
    set_property(GLOBAL APPEND PROPERTY TEAQL_HISTORICAL_ENTITY_RUNTIME_TESTS
        "${name}|${CMAKE_CURRENT_SOURCE_DIR}")
endfunction()

function(teaql_finalize_historical_entity_runtime)
    get_property(rows GLOBAL PROPERTY TEAQL_HISTORICAL_ENTITY_RUNTIME_TESTS)
    foreach(row IN LISTS rows)
        string(REPLACE "|" ";" entry "${row}")
        list(GET entry 0 name)
        list(GET entry 1 directory)
        # The original complete source fixtures execute inside the checkpoint.
        # Retain the shared current guard registrations for every other consumer.
        set_tests_properties(${name} DIRECTORY ${directory} PROPERTIES
            LABELS "historical_5_0_6;historical_native64;entity_runtime"
            FIXTURES_REQUIRED historical_entity_runtime_5_0_6 DEPENDS "" TIMEOUT 60
            ENVIRONMENT "TEAQL_LOG_ENDPOINT=off")
    endforeach()
    add_test(NAME historical_5_0_6_entity_runtime_checkpoint COMMAND ${Python3_EXECUTABLE} -B
        ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/historical_entity_runtime.py
        --record-directory ${TEAQL_HISTORICAL_ENTITY_RUNTIME_EVIDENCE} --check-test entity_runtime_rust_parity)
    set_tests_properties(historical_5_0_6_entity_runtime_checkpoint PROPERTIES
        FIXTURES_SETUP historical_entity_runtime_5_0_6 RUN_SERIAL TRUE TIMEOUT 60
        LABELS "historical_5_0_6;historical_native64;entity_runtime;checked_receipt")
    set(teaql_entity_profile native)
    if(TEAQL_ENABLE_MODULES)
        set(teaql_entity_profile modules_native)
    endif()
    foreach(prefix "" "module_")
        if(prefix AND NOT TEAQL_ENABLE_MODULES)
            continue()
        endif()
        foreach(stem entity_runtime entity_runtime_model dynamic_ledger
                entity_runtime_equality entity_runtime_dynamic_debug)
            get_target_property(role teaql_${prefix}${stem}_probe TYPE)
            if(NOT role STREQUAL "UTILITY")
                message(FATAL_ERROR "The unchanged historical observer cannot link current runtime: ${prefix}${stem}")
            endif()
        endforeach()
        foreach(stem json_graph_views loaded_view_move)
            get_target_property(role teaql_${prefix}${stem}_probe TYPE)
            if(NOT role STREQUAL "EXECUTABLE")
                message(FATAL_ERROR "The shared current unit executable must remain: ${prefix}${stem}")
            endif()
            set_property(TARGET teaql_${prefix}${stem}_probe PROPERTY
                TEAQL_REFERENCE_ROLE current_8_2_0_unit)
        endforeach()
    endforeach()
    foreach(mode ordinary optimized)
        set(teaql_entity_python_flags)
        if(mode STREQUAL "optimized")
            list(APPEND teaql_entity_python_flags -O)
        endif()
        add_test(NAME migration_8_2_0_historical_entity_runtime_${mode}_registration
            COMMAND ${Python3_EXECUTABLE} ${teaql_entity_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/current_entity_runtime_registration.py
                --build-dir ${PROJECT_BINARY_DIR} --profile ${teaql_entity_profile}
                --record-directory ${TEAQL_HISTORICAL_ENTITY_RUNTIME_EVIDENCE} --controls)
        add_test(NAME migration_8_2_0_historical_entity_runtime_${mode}_controls
            COMMAND ${Python3_EXECUTABLE} ${teaql_entity_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/historical_entity_runtime_controls.py
                --record-directory ${TEAQL_HISTORICAL_ENTITY_RUNTIME_EVIDENCE})
        set_tests_properties(migration_8_2_0_historical_entity_runtime_${mode}_registration PROPERTIES
            LABELS "migration_8_2_0;historical_routing;entity_runtime" TIMEOUT 90)
        set_tests_properties(migration_8_2_0_historical_entity_runtime_${mode}_controls PROPERTIES
            LABELS "migration_8_2_0;historical_routing;entity_runtime" TIMEOUT 90
            FIXTURES_REQUIRED historical_entity_runtime_5_0_6)
    endforeach()
endfunction()

cmake_language(DEFER CALL teaql_finalize_historical_entity_runtime)
