# Keep retained 5.0.6 observers out of the active, fallible 8.2.0 build.
include_guard(GLOBAL)
if(NOT BUILD_TESTING OR NOT EXISTS "${PROJECT_SOURCE_DIR}/migration_targets.lock.json")
    return()
endif()
file(READ "${PROJECT_SOURCE_DIR}/migration_targets.lock.json" teaql_migration_targets)
string(JSON teaql_migration_runtime GET "${teaql_migration_targets}" runtime version)
if(NOT teaql_migration_runtime STREQUAL "8.2.0")
    message(FATAL_ERROR "Review historical observer routing for the selected migration target")
endif()
if(NOT Python3_Interpreter_FOUND)
    message(FATAL_ERROR "Migration tests require Python for baseline-aware reference replay")
endif()
set(TEAQL_HISTORICAL_INMEMORY_ROUTING ON)
set(TEAQL_HISTORICAL_INMEMORY_EVIDENCE
    "${PROJECT_BINARY_DIR}/historical_evidence/inmemory_5_0_6")

function(teaql_historical_inmemory_target target)
    if(NOT TARGET teaql_historical_inmemory_replay)
        add_custom_target(teaql_historical_inmemory_replay
            COMMAND ${Python3_EXECUTABLE} -B
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/historical_inmemory.py
                --record-directory ${TEAQL_HISTORICAL_INMEMORY_EVIDENCE}
                --reuse-checked
            WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
            COMMENT "Replay retained 5.0.6 observers at the immutable C++ checkpoint"
            VERBATIM)
    endif()
    add_custom_target(${target} DEPENDS teaql_historical_inmemory_replay)
    set_property(TARGET ${target} PROPERTY TEAQL_REFERENCE_ROLE historical_5_0_6)
endfunction()

function(teaql_historical_inmemory_test name)
    add_test(NAME ${name} COMMAND ${Python3_EXECUTABLE} -B
        ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/historical_inmemory.py
        --record-directory ${TEAQL_HISTORICAL_INMEMORY_EVIDENCE}
        --check-test ${name})
    set_property(GLOBAL APPEND PROPERTY TEAQL_HISTORICAL_INMEMORY_TESTS
        "${name}|${CMAKE_CURRENT_SOURCE_DIR}")
endfunction()

function(teaql_historical_inmemory_generated_guard)
    cmake_parse_arguments(PARSE_ARGV 0 guard "" "NAME" "COMMAND")
    if(NOT guard_NAME STREQUAL "module_parity_inmemory_cli_source_contracts")
        message(FATAL_ERROR "Unexpected generated historical fixture guard")
    endif()
    teaql_historical_inmemory_test(${guard_NAME})
endfunction()

function(teaql_finalize_historical_inmemory)
    get_property(rows GLOBAL PROPERTY TEAQL_HISTORICAL_INMEMORY_TESTS)
    if(NOT rows)
        return()
    endif()
    foreach(row IN LISTS rows)
        string(REPLACE "|" ";" entry "${row}")
        list(GET entry 0 name)
        list(GET entry 1 directory)
        # Required source fixtures execute inside the locked checkpoint. A
        # current 8.2.0 source guard would validate the wrong implementation.
        set_tests_properties(${name} DIRECTORY ${directory} PROPERTIES
            LABELS "historical_5_0_6;historical_native64;inmemory"
            FIXTURES_REQUIRED historical_inmemory_5_0_6 TIMEOUT 60)
    endforeach()
    add_test(NAME historical_5_0_6_inmemory_checkpoint COMMAND ${Python3_EXECUTABLE} -B
        ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/historical_inmemory.py
        --record-directory ${TEAQL_HISTORICAL_INMEMORY_EVIDENCE} --reuse-checked)
    # The immutable checkpoint can reuse its verified compact execution record;
    # current runtime qualification still executes the independent 8.2.0 tests.
    set_tests_properties(historical_5_0_6_inmemory_checkpoint PROPERTIES
        FIXTURES_SETUP historical_inmemory_5_0_6 RUN_SERIAL TRUE TIMEOUT 1200
        LABELS "historical_5_0_6;historical_native64;inmemory;reference_replay"
        ENVIRONMENT "TEAQL_LOG_ENDPOINT=off")
    foreach(mode ordinary optimized)
        set(optimization "")
        if(mode STREQUAL "optimized")
            set(optimization -O)
        endif()
        add_test(NAME migration_8_2_0_historical_inmemory_${mode}_registration
            COMMAND ${Python3_EXECUTABLE} ${optimization}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/historical_inmemory_registration.py
                --build-dir ${PROJECT_BINARY_DIR} --controls)
        add_test(NAME migration_8_2_0_historical_inmemory_${mode}_controls
            COMMAND ${Python3_EXECUTABLE} ${optimization}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/historical_inmemory_controls.py
                --record-directory ${TEAQL_HISTORICAL_INMEMORY_EVIDENCE})
        set_tests_properties(migration_8_2_0_historical_inmemory_${mode}_registration PROPERTIES
            LABELS "migration_8_2_0;historical_routing" TIMEOUT 60)
        set_tests_properties(migration_8_2_0_historical_inmemory_${mode}_controls PROPERTIES
            LABELS "migration_8_2_0;historical_routing" TIMEOUT 60
            FIXTURES_REQUIRED historical_inmemory_5_0_6)
    endforeach()
endfunction()

cmake_language(DEFER CALL teaql_finalize_historical_inmemory)
