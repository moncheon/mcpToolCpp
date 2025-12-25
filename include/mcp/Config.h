/**
 * @file Config.h
 * @brief MCP Library Configuration
 *
 * Configuration macros for conditional compilation.
 * Supports Unreal Engine, Android builds, and MCP feature toggling.
 */

#pragma once

// =============================================================================
// Platform Detection
// =============================================================================

#if defined(__ANDROID__)
    #define MCP_PLATFORM_ANDROID 1
#else
    #define MCP_PLATFORM_ANDROID 0
#endif

#if defined(_WIN32) || defined(_WIN64)
    #define MCP_PLATFORM_WINDOWS 1
#else
    #define MCP_PLATFORM_WINDOWS 0
#endif

#if defined(__linux__) && !defined(__ANDROID__)
    #define MCP_PLATFORM_LINUX 1
#else
    #define MCP_PLATFORM_LINUX 0
#endif

#if defined(__APPLE__)
    #define MCP_PLATFORM_APPLE 1
#else
    #define MCP_PLATFORM_APPLE 0
#endif

// =============================================================================
// Engine Detection
// =============================================================================

#if defined(WITH_UNREAL_ENGINE) || defined(UE_BUILD_DEBUG) || defined(UE_BUILD_DEVELOPMENT) || defined(UE_BUILD_SHIPPING)
    #define MCP_ENGINE_UNREAL 1
#else
    #define MCP_ENGINE_UNREAL 0
#endif

// =============================================================================
// MCP Feature Toggle
// =============================================================================

/**
 * MCP_ENABLED controls whether MCP functionality is compiled in.
 * Can be disabled via build system: -DMCP_DISABLED=1
 *
 * Android builds can optionally disable MCP to reduce binary size
 * and avoid unnecessary network dependencies.
 */
#if defined(MCP_DISABLED) && MCP_DISABLED
    #define MCP_ENABLED 0
#elif defined(MCP_FORCE_DISABLED_ANDROID) && MCP_PLATFORM_ANDROID
    #define MCP_ENABLED 0
#else
    #define MCP_ENABLED 1
#endif

// =============================================================================
// Export Macros
// =============================================================================

#if MCP_PLATFORM_WINDOWS
    #ifdef MCP_BUILDING_LIBRARY
        #define MCP_API __declspec(dllexport)
    #else
        #define MCP_API __declspec(dllimport)
    #endif
#else
    #define MCP_API __attribute__((visibility("default")))
#endif

// =============================================================================
// Unreal Engine Compatibility
// =============================================================================

#if MCP_ENGINE_UNREAL
    // Use Unreal's memory allocation
    #define MCP_USE_UNREAL_ALLOC 1

    // Use Unreal's string types when available
    #define MCP_USE_UNREAL_STRINGS 1
#else
    #define MCP_USE_UNREAL_ALLOC 0
    #define MCP_USE_UNREAL_STRINGS 0
#endif

// =============================================================================
// C++ Standard Features
// =============================================================================

#if __cplusplus >= 201703L
    #define MCP_HAS_CPP17 1
#else
    #define MCP_HAS_CPP17 0
#endif

#if __cplusplus >= 202002L
    #define MCP_HAS_CPP20 1
#else
    #define MCP_HAS_CPP20 0
#endif

// =============================================================================
// Configuration Defaults
// =============================================================================

#ifndef MCP_DEFAULT_PORT
    #define MCP_DEFAULT_PORT 8765
#endif

#ifndef MCP_MAX_CONNECTIONS
    #define MCP_MAX_CONNECTIONS 16
#endif

#ifndef MCP_BUFFER_SIZE
    #define MCP_BUFFER_SIZE 65536
#endif

#ifndef MCP_ENABLE_LOGGING
    #define MCP_ENABLE_LOGGING 1
#endif

// =============================================================================
// Stub Macros for Disabled MCP
// =============================================================================

#if !MCP_ENABLED
    // When MCP is disabled, these macros become no-ops
    #define MCP_TOOL(...)
    #define MCP_CLASS(...)
    #define MCP_METHOD(...)
    #define MCP_PROPERTY(...)
    #define MCP_INTERFACE(...)
    #define MCP_IMPLEMENTS(...)
#endif
