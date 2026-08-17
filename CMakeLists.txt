cmake_minimum_required(VERSION 3.16)
project(sys_info VERSION 1.0.0 LANGUAGES C)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

option(SYS_INFO_BUILD_CLI "Build the optional sysinfo console app" ON)
option(BUILD_SHARED_LIBS "Build sys_info as a shared library" ON)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)
set(CMAKE_C_VISIBILITY_PRESET hidden)
set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")

add_library(sys_info src/sys_info.c)
add_library(sys_info::sys_info ALIAS sys_info)

target_include_directories(sys_info
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

set_target_properties(sys_info PROPERTIES
    VERSION ${PROJECT_VERSION}
    SOVERSION 1
    OUTPUT_NAME sys_info
    PUBLIC_HEADER include/sys_info.h
)

if(BUILD_SHARED_LIBS)
    target_compile_definitions(sys_info PRIVATE SYS_INFO_EXPORTS)
else()
    target_compile_definitions(sys_info PUBLIC SYS_INFO_STATIC)
endif()

if(MSVC)
    target_compile_options(sys_info PRIVATE /W4)
else()
    target_compile_options(sys_info PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(WIN32)
    target_link_libraries(sys_info PRIVATE advapi32)
    target_compile_definitions(sys_info PRIVATE UNICODE _UNICODE)
endif()

if(SYS_INFO_BUILD_CLI)
    add_executable(sysinfo src/sys_info_cli.c)
    target_link_libraries(sysinfo PRIVATE sys_info)
    if(MSVC)
        target_compile_options(sysinfo PRIVATE /W4)
    else()
        target_compile_options(sysinfo PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endif()

configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/sys_info.pc.in"
    "${CMAKE_CURRENT_BINARY_DIR}/sys_info.pc"
    @ONLY
)

configure_package_config_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/sys_infoConfig.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/sys_infoConfig.cmake"
    INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/sys_info"
)

write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/sys_infoConfigVersion.cmake"
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
)

install(TARGETS sys_info
    EXPORT sys_infoTargets
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    PUBLIC_HEADER DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)

if(SYS_INFO_BUILD_CLI)
    install(TARGETS sysinfo RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
endif()

install(EXPORT sys_infoTargets
    FILE sys_infoTargets.cmake
    NAMESPACE sys_info::
    DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/sys_info"
)

install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/sys_infoConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/sys_infoConfigVersion.cmake"
    DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/sys_info"
)

install(FILES "${CMAKE_CURRENT_BINARY_DIR}/sys_info.pc"
    DESTINATION "${CMAKE_INSTALL_LIBDIR}/pkgconfig"
)
