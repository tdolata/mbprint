cmake_minimum_required(VERSION 3.10)
project(mbprint VERSION 1.1.0 LANGUAGES CXX)

include(GNUInstallDirs)
find_package(PkgConfig REQUIRED)

option(MBPRINT_BUILD_TESTS "Build unit and integration tests" ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_INTERPROCEDURAL_OPTIMIZATION true)

add_compile_options(-Wall -Wextra)

pkg_search_module(MODBUS REQUIRED libmodbus)

# Logic independent of libmodbus (unit tested)
add_library(mbprint_core STATIC
    config.cpp
    batch.cpp
    format.cpp
    loop.cpp
    output.cpp
    pattern.cpp
    poll.cpp
)
target_include_directories(mbprint_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

add_executable(mbprint
    mbprint.cpp
    connect.cpp
)
target_include_directories(mbprint SYSTEM PRIVATE ${MODBUS_INCLUDE_DIRS})
target_link_libraries(mbprint PRIVATE mbprint_core ${MODBUS_LDFLAGS})
target_link_libraries(mbprint PRIVATE optimized -s)

# Manual page with the project version filled in
configure_file(doc/mbprint.1.in ${CMAKE_CURRENT_BINARY_DIR}/mbprint.1 @ONLY)

install(TARGETS mbprint RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/mbprint.1 DESTINATION ${CMAKE_INSTALL_MANDIR}/man1)
install(FILES README.md LICENSE DESTINATION ${CMAKE_INSTALL_DOCDIR})

if(MBPRINT_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
