cmake_minimum_required(VERSION 3.14)
project(mcpToolCpp VERSION 1.0.0 LANGUAGES CXX)

# C++ Standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Options
option(MCP_ENABLED "Enable MCP functionality" ON)
option(MCP_BUILD_EXAMPLES "Build example applications" ON)
option(MCP_BUILD_TESTS "Build tests" OFF)
option(MCP_FORCE_DISABLED_ANDROID "Disable MCP on Android platform" OFF)

# Platform detection
if(ANDROID)
    set(MCP_PLATFORM_ANDROID ON)
    message(STATUS "Building for Android")
    if(MCP_FORCE_DISABLED_ANDROID)
        set(MCP_ENABLED OFF)
        message(STATUS "MCP disabled for Android build")
    endif()
elseif(WIN32)
    set(MCP_PLATFORM_WINDOWS ON)
elseif(APPLE)
    set(MCP_PLATFORM_APPLE ON)
elseif(UNIX)
    set(MCP_PLATFORM_LINUX ON)
endif()

# Library sources
set(MCP_SOURCES
    src/Types.cpp
)

set(MCP_HEADERS
    include/mcp/MCP.h
    include/mcp/Config.h
    include/mcp/Types.h
    include/mcp/Json.h
    include/mcp/Reflection.h
    include/mcp/Transport.h
    include/mcp/Server.h
)

# Main library
if(MCP_ENABLED)
    add_library(mcp ${MCP_SOURCES} ${MCP_HEADERS})
    target_include_directories(mcp PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
    )

    # Compile definitions
    target_compile_definitions(mcp PUBLIC
        MCP_ENABLED=1
        $<$<BOOL:${MCP_PLATFORM_ANDROID}>:MCP_PLATFORM_ANDROID=1>
        $<$<BOOL:${MCP_PLATFORM_WINDOWS}>:MCP_PLATFORM_WINDOWS=1>
        $<$<BOOL:${MCP_PLATFORM_LINUX}>:MCP_PLATFORM_LINUX=1>
        $<$<BOOL:${MCP_PLATFORM_APPLE}>:MCP_PLATFORM_APPLE=1>
    )

    # Platform-specific libraries
    if(WIN32)
        target_link_libraries(mcp PUBLIC ws2_32)
    endif()

    if(UNIX AND NOT APPLE AND NOT ANDROID)
        target_link_libraries(mcp PUBLIC pthread)
    endif()

    # Export settings for DLL
    target_compile_definitions(mcp PRIVATE MCP_BUILDING_LIBRARY=1)

    # Install targets
    install(TARGETS mcp
        EXPORT mcpTargets
        LIBRARY DESTINATION lib
        ARCHIVE DESTINATION lib
        RUNTIME DESTINATION bin
    )

    install(DIRECTORY include/mcp
        DESTINATION include
    )

    # Export package config
    include(CMakePackageConfigHelpers)
    write_basic_package_version_file(
        "${CMAKE_CURRENT_BINARY_DIR}/mcpConfigVersion.cmake"
        VERSION ${PROJECT_VERSION}
        COMPATIBILITY SameMajorVersion
    )

    install(EXPORT mcpTargets
        FILE mcpTargets.cmake
        NAMESPACE mcp::
        DESTINATION lib/cmake/mcp
    )

else()
    # Create interface-only library when MCP is disabled
    add_library(mcp INTERFACE)
    target_include_directories(mcp INTERFACE
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
    )
    target_compile_definitions(mcp INTERFACE MCP_DISABLED=1)

    message(STATUS "MCP disabled - creating stub library")
endif()

# Alias for find_package compatibility
add_library(mcp::mcp ALIAS mcp)

# Examples
if(MCP_BUILD_EXAMPLES AND MCP_ENABLED)
    add_subdirectory(examples)
endif()

# Tests
if(MCP_BUILD_TESTS AND MCP_ENABLED)
    enable_testing()
    # add_subdirectory(tests)
endif()

# Summary
message(STATUS "")
message(STATUS "MCP C++ Library Configuration:")
message(STATUS "  Version: ${PROJECT_VERSION}")
message(STATUS "  MCP Enabled: ${MCP_ENABLED}")
message(STATUS "  Build Examples: ${MCP_BUILD_EXAMPLES}")
message(STATUS "  Build Tests: ${MCP_BUILD_TESTS}")
message(STATUS "  C++ Standard: ${CMAKE_CXX_STANDARD}")
message(STATUS "")
