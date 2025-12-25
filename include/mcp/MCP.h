/**
 * @file MCP.h
 * @brief Main MCP Library Header
 *
 * Include this header to use the MCP library.
 *
 * Usage:
 *   #include <mcp/MCP.h>
 *
 *   // Register a class with its methods
 *   MCP_REGISTER_CLASS(MyClass,
 *       .description("My class for calculation")
 *       .method("add", &MyClass::add, "Add two numbers", MCP_PARAMS("a", "b"))
 *       .method("multiply", &MyClass::multiply, "Multiply two numbers", MCP_PARAMS("a", "b"))
 *   );
 *
 *   // Register a standalone tool
 *   MCP_TOOL(echo,
 *       .description("Echo a message")
 *       .param("message", "string", "The message to echo")
 *       .handler([](const mcp::Value& params) {
 *           return params["message"];
 *       })
 *   );
 *
 *   int main() {
 *       // Create and start server
 *       mcp::ServerConfig config;
 *       config.port = 8765;
 *       config.enableStdio = true;
 *
 *       mcp::Server server(config);
 *
 *       // Register instance
 *       MyClass myInstance;
 *       server.registerInstance("calc", &myInstance);
 *
 *       // Run server
 *       server.run();
 *   }
 */

#pragma once

// Configuration and platform detection
#include "mcp/Config.h"

#if MCP_ENABLED

// Core types and value system
#include "mcp/Types.h"

// JSON parsing and serialization
#include "mcp/Json.h"

// Reflection and registration macros
#include "mcp/Reflection.h"

// Transport layer
#include "mcp/Transport.h"

// MCP Server
#include "mcp/Server.h"

/**
 * @namespace mcp
 * @brief Model Context Protocol C++ implementation
 *
 * This namespace contains all MCP-related types, classes, and functions.
 *
 * Key components:
 * - Value: JSON-compatible value type
 * - TypeRegistry: Global registry for MCP-enabled types
 * - Server: MCP protocol server
 * - Transport: Communication layer (STDIO, TCP)
 *
 * Macros:
 * - MCP_CLASS: Begin class registration
 * - MCP_REGISTER_CLASS: Register a class with auto-finalization
 * - MCP_TOOL: Register a standalone tool
 * - MCP_REGISTER_INSTANCE: Make an instance available for remote calls
 * - MCP_PARAMS: Helper for parameter names
 */

#endif // MCP_ENABLED
