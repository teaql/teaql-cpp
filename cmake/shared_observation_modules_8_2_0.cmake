# Canonical observer body, executed through the actual Runtime module facade.
foreach(mode ordinary optimized)
    set(teaql_shared_observation_module_flags -B)
    if(mode STREQUAL "optimized")
        list(APPEND teaql_shared_observation_module_flags -O)
    endif()
    add_test(NAME module_migration_8_2_0_shared_observation_${mode}_differential
        COMMAND ${Python3_EXECUTABLE} ${teaql_shared_observation_module_flags}
            ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/compare_shared_observation.py
            --cpp $<TARGET_FILE:teaql_module_shared_observation_8_2_0_probe>
            --report ${CMAKE_CURRENT_BINARY_DIR}/shared_observation_${mode}.json
            --expected ${PROJECT_SOURCE_DIR}/measurements/migration/2026_11_23_rust_8_2_0/shared_observation_original_public_metadata/original_observations.json)
    set_tests_properties(module_migration_8_2_0_shared_observation_${mode}_differential PROPERTIES
        LABELS "migration_8_2_0;runtime;telemetry;stream;lifetime;modules" TIMEOUT 180)
endforeach()
