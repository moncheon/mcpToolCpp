# Android CMake Toolchain Configuration for MCP
#
# Usage:
#   cmake -DCMAKE_TOOLCHAIN_FILE=cmake/android-toolchain.cmake \
#         -DANDROID_ABI=arm64-v8a \
#         -DANDROID_PLATFORM=android-21 \
#         ..
#
# Options:
#   MCP_FORCE_DISABLED_ANDROID - Set to ON to disable MCP on Android

# Include Android NDK toolchain if available
if(DEFINED ENV{ANDROID_NDK_HOME})
    set(ANDROID_NDK $ENV{ANDROID_NDK_HOME})
elseif(DEFINED ENV{ANDROID_NDK})
    set(ANDROID_NDK $ENV{ANDROID_NDK})
endif()

if(ANDROID_NDK)
    include(${ANDROID_NDK}/build/cmake/android.toolchain.cmake)
endif()

# Default Android settings
if(NOT ANDROID_ABI)
    set(ANDROID_ABI "arm64-v8a" CACHE STRING "Android ABI")
endif()

if(NOT ANDROID_PLATFORM)
    set(ANDROID_PLATFORM "android-21" CACHE STRING "Android platform level")
endif()

# MCP Android configuration
# Set to ON to completely disable MCP functionality on Android
# This reduces binary size and avoids network dependencies
set(MCP_FORCE_DISABLED_ANDROID OFF CACHE BOOL
    "Disable MCP functionality on Android builds")

# C++ settings for Android
set(ANDROID_STL "c++_shared" CACHE STRING "Android STL")
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

message(STATUS "Android MCP Configuration:")
message(STATUS "  ABI: ${ANDROID_ABI}")
message(STATUS "  Platform: ${ANDROID_PLATFORM}")
message(STATUS "  MCP Disabled: ${MCP_FORCE_DISABLED_ANDROID}")
