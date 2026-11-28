# Versioned development comparisons; current runtime checks remain independent.
include_guard(GLOBAL)
if(NOT BUILD_TESTING OR CMAKE_CROSSCOMPILING OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8
        OR NOT CMAKE_SYSTEM_NAME STREQUAL "Linux"
        OR NOT CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|amd64|AMD64)$"
        OR NOT EXISTS "${PROJECT_SOURCE_DIR}/migration_targets.lock.json")
    return()
endif()
file(READ "${PROJECT_SOURCE_DIR}/migration_targets.lock.json" teaql_logging_migration_targets)
string(JSON teaql_logging_migration_runtime GET "${teaql_logging_migration_targets}" runtime version)
if(NOT teaql_logging_migration_runtime STREQUAL "8.2.0" OR NOT Python3_Interpreter_FOUND)
    message(FATAL_ERROR "Review historical logging routing and activate the locked migration tools")
endif()
set(TEAQL_HISTORICAL_LOGGING_ROUTING ON)
set(teaql_logging_default_evidence
    "${PROJECT_SOURCE_DIR}/measurements/migration/2026_11_23_rust_8_2_0/historical_logging_original")
if(NOT EXISTS "${teaql_logging_default_evidence}/report.json")
    set(teaql_logging_default_evidence "${PROJECT_BINARY_DIR}/historical_evidence/logging_5_0_6")
endif()
set(TEAQL_HISTORICAL_LOGGING_EVIDENCE "${teaql_logging_default_evidence}" CACHE PATH
    "Strict original logging receipt; initialize missing evidence with teaql_historical_logging_replay")
get_filename_component(TEAQL_HISTORICAL_LOGGING_EVIDENCE
    "${TEAQL_HISTORICAL_LOGGING_EVIDENCE}" ABSOLUTE BASE_DIR "${PROJECT_BINARY_DIR}")
set(teaql_historical_logging_names
    log_manager_contracts log_formatter_contracts log_manager_rust_parity
    log_formatter_rust_parity audit_event_rust_parity parity_logging_cli_source_controls
    logging_cli_source_rust_parity parity_profile_public_cli_source_controls
    parity_profile_case_admission module_log_manager_contracts module_log_formatter_contracts
    module_log_manager_rust_parity module_log_formatter_rust_parity module_audit_event_rust_parity)

add_custom_target(teaql_historical_logging_replay
    COMMAND ${Python3_EXECUTABLE} -B
        ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/historical_logging_acceptance.py
        --record-directory ${TEAQL_HISTORICAL_LOGGING_EVIDENCE} --reuse-checked
    WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
    COMMENT "Execute or strictly reuse the complete unchanged 5.0.6 logging checkpoint"
    VERBATIM)

function(teaql_historical_logging_target target)
    add_custom_target(${target} DEPENDS teaql_historical_logging_replay)
    set_property(TARGET ${target} PROPERTY TEAQL_REFERENCE_ROLE historical_5_0_6)
endfunction()

function(teaql_historical_logging_test name)
    if(NOT name IN_LIST teaql_historical_logging_names)
        message(FATAL_ERROR "An unqualified test cannot use historical logging evidence: ${name}")
    endif()
    add_test(NAME ${name} COMMAND ${Python3_EXECUTABLE} -B
        ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/historical_logging_acceptance.py
        --record-directory ${TEAQL_HISTORICAL_LOGGING_EVIDENCE} --check-test ${name})
    set_property(GLOBAL APPEND PROPERTY TEAQL_HISTORICAL_LOGGING_TESTS
        "${name}|${CMAKE_CURRENT_SOURCE_DIR}")
endfunction()

function(teaql_finalize_historical_logging)
    get_property(rows GLOBAL PROPERTY TEAQL_HISTORICAL_LOGGING_TESTS)
    foreach(row IN LISTS rows)
        string(REPLACE "|" ";" entry "${row}")
        list(GET entry 0 name)
        list(GET entry 1 directory)
        # All original guards execute inside the qualified original checkpoint.
        # Shared guards keep their current registrations for their other consumers.
        set_tests_properties(${name} DIRECTORY ${directory} PROPERTIES
            LABELS "historical_5_0_6;historical_native64;logging"
            FIXTURES_REQUIRED historical_logging_5_0_6 DEPENDS "" TIMEOUT 60
            ENVIRONMENT "TEAQL_LOG_ENDPOINT=off")
    endforeach()
    add_test(NAME historical_5_0_6_logging_checkpoint COMMAND ${Python3_EXECUTABLE} -B
        ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/historical_logging_acceptance.py
        --record-directory ${TEAQL_HISTORICAL_LOGGING_EVIDENCE} --check-test log_manager_contracts)
    set_tests_properties(historical_5_0_6_logging_checkpoint PROPERTIES
        FIXTURES_SETUP historical_logging_5_0_6 RUN_SERIAL TRUE TIMEOUT 60
        LABELS "historical_5_0_6;historical_native64;logging;checked_receipt")
    set(teaql_logging_profile native)
    if(TEAQL_ENABLE_MODULES)
        set(teaql_logging_profile modules_native)
    endif()
    foreach(mode ordinary optimized)
        set(teaql_logging_python_flags)
        if(mode STREQUAL "optimized")
            list(APPEND teaql_logging_python_flags -O)
        endif()
        add_test(NAME migration_8_2_0_historical_logging_${mode}_registration
            COMMAND ${Python3_EXECUTABLE} ${teaql_logging_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/current_logging_registration.py
                --build-dir ${PROJECT_BINARY_DIR} --profile ${teaql_logging_profile}
                --record-directory ${TEAQL_HISTORICAL_LOGGING_EVIDENCE} --controls)
        add_test(NAME migration_8_2_0_historical_logging_${mode}_controls
            COMMAND ${Python3_EXECUTABLE} ${teaql_logging_python_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/historical_logging_controls.py
                --record-directory ${TEAQL_HISTORICAL_LOGGING_EVIDENCE})
        set_tests_properties(migration_8_2_0_historical_logging_${mode}_registration PROPERTIES
            LABELS "migration_8_2_0;historical_routing;logging" TIMEOUT 90)
        set_tests_properties(migration_8_2_0_historical_logging_${mode}_controls PROPERTIES
            LABELS "migration_8_2_0;historical_routing;logging" TIMEOUT 90
            FIXTURES_REQUIRED historical_logging_5_0_6)
    endforeach()
endfunction()

cmake_language(DEFER CALL teaql_finalize_historical_logging)
