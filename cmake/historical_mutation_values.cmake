if(NOT BUILD_TESTING)
    return()
endif()
option(TEAQL_HISTORICAL_MUTATION_VALUES_ROUTING
    "Keep 5.0.6 mutation observers on the unchanged C++ checkpoint" ON)
if(CMAKE_CROSSCOMPILING OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    set(TEAQL_HISTORICAL_MUTATION_VALUES_ROUTING OFF)
endif()
if(NOT TEAQL_HISTORICAL_MUTATION_VALUES_ROUTING)
    return()
endif()
set(teaql_mutation_default_evidence
    "${PROJECT_SOURCE_DIR}/measurements/migration/2026_11_23_rust_8_2_0/indexed_mutation_values_historical")
set(TEAQL_HISTORICAL_MUTATION_VALUES_EVIDENCE "${teaql_mutation_default_evidence}" CACHE PATH
    "Complete original mutation observer receipt")
get_filename_component(TEAQL_HISTORICAL_MUTATION_VALUES_EVIDENCE
    "${TEAQL_HISTORICAL_MUTATION_VALUES_EVIDENCE}" ABSOLUTE BASE_DIR "${PROJECT_BINARY_DIR}")
set(teaql_historical_mutation_values_names
    mutation_debug_contracts mutation_debug_rust_parity mutation_model_api_rust_parity
    core_mutation_boundaries_rust_parity module_mutation_debug_contracts
    module_mutation_debug_rust_parity module_mutation_model_api_rust_parity
    module_core_mutation_boundaries_rust_parity)
add_custom_target(teaql_historical_mutation_values_replay
    COMMAND ${Python3_EXECUTABLE} -B
        ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/historical_mutation_values.py
        --record-directory ${TEAQL_HISTORICAL_MUTATION_VALUES_EVIDENCE} --reuse-checked
    WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
    COMMENT "Execute or strictly reuse the complete unchanged 5.0.6 mutation checkpoint"
    VERBATIM)
function(teaql_historical_mutation_values_target target)
    add_custom_target(${target} DEPENDS teaql_historical_mutation_values_replay)
    set_property(TARGET ${target} PROPERTY TEAQL_REFERENCE_ROLE historical_5_0_6)
endfunction()
function(teaql_historical_mutation_values_test name)
    if(NOT name IN_LIST teaql_historical_mutation_values_names)
        message(FATAL_ERROR "Unqualified historical mutation consumer: ${name}")
    endif()
    add_test(NAME ${name} COMMAND ${Python3_EXECUTABLE} -B
        ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/historical_mutation_values.py
        --record-directory ${TEAQL_HISTORICAL_MUTATION_VALUES_EVIDENCE} --check-test ${name})
    set_property(GLOBAL APPEND PROPERTY TEAQL_HISTORICAL_MUTATION_VALUES_TESTS
        "${name}|${CMAKE_CURRENT_SOURCE_DIR}")
endfunction()
function(teaql_finalize_historical_mutation_values)
    get_property(rows GLOBAL PROPERTY TEAQL_HISTORICAL_MUTATION_VALUES_TESTS)
    foreach(row IN LISTS rows)
        string(REPLACE "|" ";" entry "${row}")
        list(GET entry 0 name)
        list(GET entry 1 directory)
        set_tests_properties(${name} DIRECTORY ${directory} PROPERTIES
            LABELS "historical_5_0_6;historical_native64;mutation_values"
            FIXTURES_REQUIRED historical_mutation_values_5_0_6 DEPENDS "" TIMEOUT 60
            ENVIRONMENT "TEAQL_LOG_ENDPOINT=off")
    endforeach()
    add_test(NAME historical_5_0_6_mutation_values_checkpoint COMMAND ${Python3_EXECUTABLE} -B
        ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/historical_mutation_values.py
        --record-directory ${TEAQL_HISTORICAL_MUTATION_VALUES_EVIDENCE}
        --check-test mutation_debug_rust_parity)
    set_tests_properties(historical_5_0_6_mutation_values_checkpoint PROPERTIES
        FIXTURES_SETUP historical_mutation_values_5_0_6 RUN_SERIAL TRUE TIMEOUT 60
        LABELS "historical_5_0_6;historical_native64;mutation_values;checked_receipt")
    set(teaql_mutation_profile native)
    if(TEAQL_ENABLE_MODULES)
        set(teaql_mutation_profile modules_native)
    endif()
    foreach(mode ordinary optimized)
        set(flags)
        if(mode STREQUAL "optimized")
            list(APPEND flags -O)
        endif()
        foreach(kind registration controls)
            add_test(NAME migration_8_2_0_historical_mutation_values_${mode}_${kind}
                COMMAND ${Python3_EXECUTABLE} ${flags}
                    ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/historical_mutation_values_registration.py
                    --build ${PROJECT_BINARY_DIR} --profile ${teaql_mutation_profile}
                    --evidence ${TEAQL_HISTORICAL_MUTATION_VALUES_EVIDENCE} --${kind})
            set_tests_properties(migration_8_2_0_historical_mutation_values_${mode}_${kind}
                PROPERTIES LABELS migration_8_2_0)
        endforeach()
    endforeach()
endfunction()
cmake_language(DEFER CALL teaql_finalize_historical_mutation_values)
