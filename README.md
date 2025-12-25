# MCP Tool C++

C++ native implementation of the Model Context Protocol (MCP) for exposing tools, classes, and methods to LLM agents.

## Features

- **Native C++ Implementation**: No external dependencies for core functionality
- **MCP Protocol Compliant**: JSON-RPC 2.0 based MCP protocol
- **Reflection System**: Register classes and methods using simple macros
- **Multiple Transports**: STDIO (for local CLI) and TCP (for network)
- **Unreal Engine Support**: UObject-compatible wrappers and macros
- **Android Compatible**: Conditional compilation to disable MCP on Android builds
- **Single Endpoint**: One server handles both local and remote connections

## Quick Start

```cpp
#include <mcp/MCP.h>

// Register a standalone tool
MCP_TOOL(greet,
    .description("Generate a greeting")
    .param("name", "string", "Name to greet", true)
    .handler([](const mcp::Value& params) {
        return mcp::Value("Hello, " + params["name"].asString() + "!");
    })
);

// Register a class with methods
class Calculator {
public:
    double add(double a, double b) { return a + b; }
    double multiply(double a, double b) { return a * b; }
};

MCP_REGISTER_CLASS(Calculator,
    .description("Basic calculator")
    .method("add", &Calculator::add, "Add two numbers", MCP_PARAMS("a", "b"))
    .method("multiply", &Calculator::multiply, "Multiply two numbers", MCP_PARAMS("a", "b"))
);

int main() {
    // Create instance and register
    Calculator calc;

    // Configure and start server
    mcp::ServerConfig config;
    config.port = 8765;
    config.enableTcp = true;

    mcp::Server server(config);
    server.registerInstance("calc", &calc);
    server.run();  // Blocks until stopped
}
```

## Building

### Prerequisites

- CMake 3.14+
- C++17 compatible compiler

### Build Commands

```bash
mkdir build && cd build
cmake ..
make
```

### Build Options

| Option | Default | Description |
|--------|---------|-------------|
| `MCP_ENABLED` | ON | Enable MCP functionality |
| `MCP_BUILD_EXAMPLES` | ON | Build example applications |
| `MCP_BUILD_TESTS` | OFF | Build tests |
| `MCP_FORCE_DISABLED_ANDROID` | OFF | Disable MCP on Android |

### Android Build

```bash
cmake -DCMAKE_TOOLCHAIN_FILE=cmake/android-toolchain.cmake \
      -DANDROID_ABI=arm64-v8a \
      -DMCP_FORCE_DISABLED_ANDROID=OFF \
      ..
```

To completely disable MCP for Android:

```bash
cmake -DMCP_FORCE_DISABLED_ANDROID=ON ..
```

## Usage

### Registering Tools

```cpp
// Simple tool
MCP_TOOL(my_tool,
    .description("Tool description")
    .param("input", "string", "Input parameter")
    .handler([](const mcp::Value& params) {
        return mcp::Value("Result");
    })
);
```

### Registering Classes

```cpp
class MyClass {
public:
    std::string process(const std::string& input) {
        return "Processed: " + input;
    }
};

MCP_REGISTER_CLASS(MyClass,
    .description("My class description")
    .method("process", &MyClass::process, "Process input", MCP_PARAMS("input"))
);

// Register instance
MyClass instance;
server.registerInstance("myInstance", &instance);
```

### Transports

**TCP (Default):**
```cpp
mcp::ServerConfig config;
config.port = 8765;
config.enableTcp = true;
```

**STDIO (for CLI tools):**
```cpp
mcp::ServerConfig config;
config.enableStdio = true;
config.enableTcp = false;
```

### Client Connection

Connect using any MCP-compatible client:

```bash
# Using netcat
echo '{"jsonrpc":"2.0","id":1,"method":"tools/list","params":{}}' | nc localhost 8765
```

## Unreal Engine Integration

### Setup

1. Copy `unreal/` folder to your Unreal project's `Source/` directory
2. Add `MCPUnreal` to your module dependencies
3. Use Unreal-specific macros

### Usage in Unreal

```cpp
#include "MCPUnreal.h"

UCLASS()
class UMyGameObject : public UObject
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable)
    FString GetStatus() { return TEXT("Active"); }
};

// Register with MCP
UMCP_REGISTER_CLASS(UMyGameObject,
    .Method("GetStatus", &UMyGameObject::GetStatus, "Get current status")
);

// In your game code
UMCPServerComponent* MCPServer = GetOwner()->AddComponent<UMCPServerComponent>();
MCPServer->RegisterObject("gameObject", MyGameObject);
```

## MCP Protocol

The server implements MCP over JSON-RPC 2.0:

### Initialize
```json
{
    "jsonrpc": "2.0",
    "id": 1,
    "method": "initialize",
    "params": {
        "protocolVersion": "2024-11-05",
        "capabilities": {}
    }
}
```

### List Tools
```json
{
    "jsonrpc": "2.0",
    "id": 2,
    "method": "tools/list",
    "params": {}
}
```

### Call Tool
```json
{
    "jsonrpc": "2.0",
    "id": 3,
    "method": "tools/call",
    "params": {
        "name": "Calculator.add",
        "arguments": {
            "_instance": "calc",
            "a": 5,
            "b": 3
        }
    }
}
```

## Architecture

```
include/mcp/
├── MCP.h          # Main header (include this)
├── Config.h       # Configuration and platform detection
├── Types.h        # Value type and tool definitions
├── Json.h         # JSON parser/serializer
├── Reflection.h   # Registration macros and type registry
├── Transport.h    # STDIO and TCP transports
└── Server.h       # MCP server implementation

unreal/
├── MCPUnreal.h    # Unreal Engine integration
└── MCPUnreal.cpp  # UObject wrappers

examples/
├── server_example.cpp      # Basic server
├── calculator_example.cpp  # Class registration
└── stdio_example.cpp       # STDIO transport
```

## Conditional Compilation

When MCP is disabled (`MCP_DISABLED=1`), all macros become no-ops:

```cpp
#if !MCP_ENABLED
    #define MCP_TOOL(...)           // no-op
    #define MCP_CLASS(...)          // no-op
    #define MCP_REGISTER_CLASS(...) // no-op
#endif
```

This allows the same codebase to compile with or without MCP support.

## License

MIT License
