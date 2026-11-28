# Preserve original importing observations without executing migrated code against them.
if(TEAQL_HISTORICAL_QUERY_ROUTING AND TEAQL_ENABLE_MODULES)
    execute_process(COMMAND ${Python3_EXECUTABLE} -B
        ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/historical_imported_epoch.py --emit-cmake
        OUTPUT_FILE ${PROJECT_BINARY_DIR}/historical_imported_epoch_roles.cmake
        COMMAND_ERROR_IS_FATAL ANY)
    include(${PROJECT_BINARY_DIR}/historical_imported_epoch_roles.cmake)
endif()

function(teaql_imported_epoch_add_test handled name)
    set(${handled} FALSE PARENT_SCOPE)
    if(NOT TEAQL_HISTORICAL_QUERY_ROUTING OR NOT TEAQL_ENABLE_MODULES OR
       NOT name IN_LIST teaql_historical_epoch_importing_tests)
        return()
    endif()
    add_test(NAME ${name} COMMAND ${Python3_EXECUTABLE} -B
        ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/historical_imported_epoch.py
        --check-test ${name})
    set_property(GLOBAL APPEND PROPERTY TEAQL_IMPORTED_EPOCH_RECEIPT_TESTS
        "${name}|${CMAKE_CURRENT_SOURCE_DIR}")
    set(${handled} TRUE PARENT_SCOPE)
endfunction()

function(teaql_finalize_imported_epoch)
    get_property(rows GLOBAL PROPERTY TEAQL_IMPORTED_EPOCH_RECEIPT_TESTS)
    foreach(row IN LISTS rows)
        string(REPLACE "|" ";" entry "${row}")
        list(GET entry 0 name)
        list(GET entry 1 directory)
        set_property(TEST ${name} DIRECTORY ${directory} APPEND PROPERTY LABELS
            historical_5_0_6 historical_importing original_importing_epoch)
    endforeach()
    foreach(mode ordinary optimized)
        set(flags -B)
        if(mode STREQUAL "optimized")
            list(APPEND flags -O)
        endif()
        foreach(kind registration controls)
            add_test(NAME module_migration_8_2_0_imported_epoch_${mode}_${kind}
                COMMAND ${Python3_EXECUTABLE} ${flags}
                    ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/historical_imported_epoch_routing.py
                    --profile modules_native --build ${PROJECT_BINARY_DIR} --${kind})
            set_tests_properties(module_migration_8_2_0_imported_epoch_${mode}_${kind} PROPERTIES
                LABELS "historical_routing;migration_8_2_0;imported_epoch;modules" TIMEOUT 180)
        endforeach()
    endforeach()
endfunction()

if(TEAQL_HISTORICAL_QUERY_ROUTING AND TEAQL_ENABLE_MODULES)
    cmake_language(DEFER CALL teaql_finalize_imported_epoch)
endif()
