add_executable(mbprint_tests
    test_main.cpp
    test_format.cpp
    test_pattern.cpp
    test_config.cpp
    test_batch.cpp
    test_loop.cpp
    test_features.cpp
    test_output.cpp
)
target_link_libraries(mbprint_tests PRIVATE mbprint_core)
add_test(NAME unit COMMAND mbprint_tests)

add_executable(modbus_test_server modbus_test_server.cpp)
target_include_directories(modbus_test_server SYSTEM PRIVATE ${MODBUS_INCLUDE_DIRS})
target_link_libraries(modbus_test_server PRIVATE ${MODBUS_LDFLAGS})

add_test(NAME integration
    COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/integration.sh $<TARGET_FILE:mbprint> $<TARGET_FILE:modbus_test_server>)
