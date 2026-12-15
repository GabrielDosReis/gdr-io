cmake_minimum_required(VERSION 4.5)

project(gdr-io
    VERSION 0.1.0
    DESCRIPTION "GDR I/O facilities (files, and later shared memory and IPC)"
    LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES ON)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

# ---------------------------------------------------------------------------
# GDR.IO.File
# ---------------------------------------------------------------------------
add_library(gdr-io-file)
add_library(gdr::io::file ALIAS gdr-io-file)

# Exported as gdr::io::file (the namespace below + this export name), matching the
# in-tree alias, rather than gdr::io::gdr-io-file.
set_target_properties(gdr-io-file PROPERTIES EXPORT_NAME file)

target_sources(gdr-io-file
    PUBLIC
        FILE_SET cxx_modules TYPE CXX_MODULES
            BASE_DIRS ${CMAKE_CURRENT_SOURCE_DIR}/src
            FILES
                src/file.ixx
                src/file-contents.ixx
)

target_compile_features(gdr-io-file PUBLIC cxx_std_23)

# Configure the Windows SDK headers globally so the definitions precede every
# inclusion of <windows.h>, including transitive ones.
if(WIN32)
    target_compile_definitions(gdr-io-file PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
endif()

# ---------------------------------------------------------------------------
# Install + export (find_package(gdr-io-file CONFIG))
#
# Module interface sources install under <prefix>/modules/ (sibling to the usual
# include/). BMIs are intentionally not installed -- they are not portable across
# compiler versions or flags -- so the package recompiles the interfaces in the
# consumer's own build tree.
# ---------------------------------------------------------------------------
install(TARGETS gdr-io-file
    EXPORT gdr-io-file-targets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    FILE_SET cxx_modules DESTINATION modules/gdr-io-file)

install(EXPORT gdr-io-file-targets
    NAMESPACE gdr::io::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/gdr-io-file
    FILE gdr-io-file-targets.cmake
    CXX_MODULES_DIRECTORY cxx-modules)

configure_package_config_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/cmake/gdr-io-file-config.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/gdr-io-file-config.cmake
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/gdr-io-file)

write_basic_package_version_file(
    ${CMAKE_CURRENT_BINARY_DIR}/gdr-io-file-config-version.cmake
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion)

install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/gdr-io-file-config.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/gdr-io-file-config-version.cmake
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/gdr-io-file)

# Tests build only when gdr-io is configured as the top-level project.
if(PROJECT_IS_TOP_LEVEL)
    enable_testing()
    add_subdirectory(tests)
endif()
