# Shared public request/list/stream observations; original sources remain isolated.
add_executable(teaql_shared_observation_8_2_0_probe
    tests/migration_8_2_0/shared_observation_probe.cpp)
target_link_libraries(teaql_shared_observation_8_2_0_probe PRIVATE teaql::runtime)
if(Python3_Interpreter_FOUND AND NOT CMAKE_CROSSCOMPILING)
    foreach(mode ordinary optimized)
        set(teaql_shared_observation_flags -B)
        if(mode STREQUAL "optimized")
            list(APPEND teaql_shared_observation_flags -O)
        endif()
        add_test(NAME migration_8_2_0_shared_observation_${mode}_differential
            COMMAND ${Python3_EXECUTABLE} ${teaql_shared_observation_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/compare_shared_observation.py
                --cpp $<TARGET_FILE:teaql_shared_observation_8_2_0_probe>
                --report ${PROJECT_BINARY_DIR}/shared_observation_${mode}.json
                --expected ${PROJECT_SOURCE_DIR}/measurements/migration/2026_11_23_rust_8_2_0/shared_observation_original_public_metadata/original_observations.json)
        add_test(NAME migration_8_2_0_shared_observation_${mode}_controls
            COMMAND ${Python3_EXECUTABLE} ${teaql_shared_observation_flags}
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/shared_observation_controls.py)
        set_tests_properties(migration_8_2_0_shared_observation_${mode}_differential
            migration_8_2_0_shared_observation_${mode}_controls PROPERTIES
            LABELS "migration_8_2_0;runtime;telemetry;stream;lifetime" TIMEOUT 180)
    endforeach()
endif()
