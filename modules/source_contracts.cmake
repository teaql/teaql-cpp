# Source checks run independently of an existing header-native build tree.
set(_teaql_source_contract_tool ${PROJECT_SOURCE_DIR}/scripts/module_source_contracts.py)
set(_teaql_source_contract_manifest ${CMAKE_CURRENT_SOURCE_DIR}/source_contracts.json)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    ${_teaql_source_contract_tool} ${_teaql_source_contract_manifest}
    ${PROJECT_SOURCE_DIR}/tests/parity/frontend_bindings_5_0_6.py)
if(CMAKE_BUILD_TYPE MATCHES "^(Release|RelWithDebInfo|MinSizeRel)$")
    set(_teaql_source_contract_profile release)
else()
    set(_teaql_source_contract_profile debug)
endif()
execute_process(COMMAND ${Python3_EXECUTABLE} -B ${_teaql_source_contract_tool} emit
    --build-dir ${PROJECT_BINARY_DIR} --python ${Python3_EXECUTABLE}
    --assert-profile ${_teaql_source_contract_profile} --pointer-bytes ${CMAKE_SIZEOF_VOID_P}
    --output ${CMAKE_CURRENT_BINARY_DIR}/source_contracts.cmake
    COMMAND_ERROR_IS_FATAL ANY)
if(TEAQL_HISTORICAL_INMEMORY_ROUTING)
    # Preserve the retained producer/manifest. Change this one generated call
    # through a separate active output, then use the ordinary property mapping.
    file(READ ${CMAKE_CURRENT_BINARY_DIR}/source_contracts.cmake teaql_active_source_contracts)
    set(teaql_historical_guard "add_test(NAME module_parity_inmemory_cli_source_contracts COMMAND")
    string(REGEX MATCHALL "add_test\\(NAME module_parity_inmemory_cli_source_contracts COMMAND"
        teaql_historical_guard_matches "${teaql_active_source_contracts}")
    list(LENGTH teaql_historical_guard_matches teaql_historical_guard_count)
    if(NOT teaql_historical_guard_count EQUAL 1)
        message(FATAL_ERROR "Review the exact historical module fixture transition")
    endif()
    string(REPLACE "${teaql_historical_guard}"
        "teaql_historical_inmemory_generated_guard(NAME module_parity_inmemory_cli_source_contracts COMMAND"
        teaql_active_source_contracts "${teaql_active_source_contracts}")
    if(TEAQL_HISTORICAL_QUERY_ROUTING)
        # Keep the original producer and frozen manifest unchanged. All changes
        # belong to the explicitly checked active registration output.
        string(REPLACE "add_test(" "teaql_query_add_test("
            teaql_active_source_contracts "${teaql_active_source_contracts}")
    endif()
    file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/source_contracts_8_2_0.cmake "${teaql_active_source_contracts}")
    include(${CMAKE_CURRENT_BINARY_DIR}/source_contracts_8_2_0.cmake)
else()
    include(${CMAKE_CURRENT_BINARY_DIR}/source_contracts.cmake)
endif()
