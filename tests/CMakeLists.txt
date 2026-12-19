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

# Documentation consistency (man page, README, -h)
add_executable(example_check example_check.cpp)
target_link_libraries(example_check PRIVATE mbprint_core)

find_package(Python3 COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
    add_test(NAME docs
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/check_docs.py
                ${PROJECT_SOURCE_DIR} $<TARGET_FILE:mbprint> $<TARGET_FILE:example_check>)

    # Modbus RTU over a pseudo terminal
    add_test(NAME rtu COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/rtu.sh $<TARGET_FILE:mbprint> ${Python3_EXECUTABLE})
endif()
