# Complete original native evidence; active C++ checks retain their own execution.
if(TEAQL_HISTORICAL_QUERY_ROUTING)
    execute_process(COMMAND ${Python3_EXECUTABLE} -B
        ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/historical_native_epoch.py --emit-cmake
        OUTPUT_FILE ${PROJECT_BINARY_DIR}/historical_native_epoch_roles.cmake
        COMMAND_ERROR_IS_FATAL ANY)
    include(${PROJECT_BINARY_DIR}/historical_native_epoch_roles.cmake)
endif()

function(teaql_native_epoch_add_test handled name)
    set(${handled} FALSE PARENT_SCOPE)
    if(NOT BUILD_TESTING OR NOT Python3_Interpreter_FOUND OR CMAKE_CROSSCOMPILING)
        return()
    endif()
    if(TEAQL_HISTORICAL_QUERY_ROUTING AND name IN_LIST teaql_historical_epoch_native_tests)
        add_test(NAME ${name} COMMAND ${Python3_EXECUTABLE} -B
            ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/historical_native_epoch.py
            --check-test ${name})
        set_property(GLOBAL APPEND PROPERTY TEAQL_NATIVE_EPOCH_RECEIPT_TESTS
            "${name}|${CMAKE_CURRENT_SOURCE_DIR}")
    elseif(name STREQUAL "deferred_resource_replacement_contracts" OR
           name STREQUAL "module_deferred_resource_replacement_contracts")
        set(resource_target teaql_deferred_resource_replacement_probe)
        if(name STREQUAL "module_deferred_resource_replacement_contracts")
            set(resource_target teaql_module_deferred_resource_replacement_probe)
        endif()
        add_test(NAME ${name} COMMAND teaql_isolated_probe_python -B
            ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/deferred_resource_current.py
            --cpp $<TARGET_FILE:${resource_target}>)
    else()
        return()
    endif()
    set(${handled} TRUE PARENT_SCOPE)
endfunction()

function(teaql_finalize_native_epoch)
    get_property(receipt_rows GLOBAL PROPERTY TEAQL_NATIVE_EPOCH_RECEIPT_TESTS)
    foreach(row IN LISTS receipt_rows)
        string(REPLACE "|" ";" entry "${row}")
        list(GET entry 0 name)
        list(GET entry 1 directory)
        set_property(TEST ${name} DIRECTORY ${directory} APPEND PROPERTY LABELS
            historical_5_0_6 historical_native64 complete_native_epoch)
    endforeach()
    foreach(mode ordinary optimized)
        set(flags -B)
        if(mode STREQUAL "optimized")
            list(APPEND flags -O)
        endif()
        foreach(kind registration controls)
            add_test(NAME migration_8_2_0_native_epoch_${mode}_${kind}
                COMMAND ${Python3_EXECUTABLE} ${flags}
                    ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/historical_native_epoch_routing.py
                    --profile ${teaql_query_profile} --build ${PROJECT_BINARY_DIR} --${kind})
            set_tests_properties(migration_8_2_0_native_epoch_${mode}_${kind} PROPERTIES
                LABELS "migration_8_2_0;historical_routing;native_epoch" TIMEOUT 180)
        endforeach()
    endforeach()
endfunction()

if(TEAQL_HISTORICAL_QUERY_ROUTING)
    cmake_language(DEFER CALL teaql_finalize_native_epoch)
endif()
