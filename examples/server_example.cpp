/**
 * @file server_example.cpp
 * @brief Basic MCP Server Example
 *
 * Demonstrates:
 * - Creating an MCP server with TCP transport
 * - Registering standalone tools
 * - Handling tool invocations
 *
 * Usage:
 *   ./mcp_server_example
 *
 * Then connect with an MCP client on port 8765
 */

#include <mcp/MCP.h>
#include <iostream>
#include <csignal>

// Global server pointer for signal handling
mcp::Server* g_server = nullptr;

void signalHandler(int signum) {
    std::cout << "\nShutting down..." << std::endl;
    if (g_server) {
        g_server->stop();
    }
}

// Register standalone tools using the MCP_TOOL macro
MCP_TOOL(echo,
    .description("Echo a message back")
    .param("message", "string", "The message to echo", true)
    .handler([](const mcp::Value& params) -> mcp::Value {
        return params["message"];
    })
);

MCP_TOOL(add,
    .description("Add two numbers")
    .param("a", "number", "First number", true)
    .param("b", "number", "Second number", true)
    .handler([](const mcp::Value& params) -> mcp::Value {
        double a = params["a"].asDouble();
        double b = params["b"].asDouble();
        return mcp::Value(a + b);
    })
);

MCP_TOOL(greet,
    .description("Generate a greeting message")
    .param("name", "string", "Name to greet", true)
    .param("formal", "boolean", "Use formal greeting", false)
    .handler([](const mcp::Value& params) -> mcp::Value {
        std::string name = params["name"].asString();
        bool formal = params.contains("formal") ? params["formal"].asBool() : false;

        if (formal) {
            return mcp::Value("Good day, " + name + ". How may I assist you?");
        } else {
            return mcp::Value("Hey " + name + "! What's up?");
        }
    })
);

MCP_TOOL(get_info,
    .description("Get server information")
    .handler([](const mcp::Value& params) -> mcp::Value {
        return mcp::Value::Object{
            {"name", "MCP C++ Example Server"},
            {"version", "1.0.0"},
            {"platform",
#if MCP_PLATFORM_WINDOWS
                "Windows"
#elif MCP_PLATFORM_LINUX
                "Linux"
#elif MCP_PLATFORM_APPLE
                "macOS"
#else
                "Unknown"
#endif
            }
        };
    })
);

int main(int argc, char* argv[]) {
    // Setup signal handler for graceful shutdown
    std::signal(SIGINT, signalHandler);
    std::signal(SIGTERM, signalHandler);

    // Configure server
    mcp::ServerConfig config;
    config.name = "MCP C++ Example Server";
    config.version = "1.0.0";
    config.port = 8765;
    config.enableTcp = true;
    config.enableStdio = false;
    config.enableLogging = true;

    // Parse command line arguments
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--port" && i + 1 < argc) {
            config.port = std::stoi(argv[++i]);
        } else if (arg == "--stdio") {
            config.enableStdio = true;
            config.enableTcp = false;
        } else if (arg == "--help") {
            std::cout << "Usage: " << argv[0] << " [options]\n"
                      << "Options:\n"
                      << "  --port <port>  Set server port (default: 8765)\n"
                      << "  --stdio        Use STDIO transport instead of TCP\n"
                      << "  --help         Show this help message\n";
            return 0;
        }
    }

    // Create and start server
    mcp::Server server(config);
    g_server = &server;

    std::cout << "Starting MCP Server..." << std::endl;
    std::cout << "Port: " << config.port << std::endl;
    std::cout << "Transport: " << (config.enableStdio ? "STDIO" : "TCP") << std::endl;
    std::cout << "Press Ctrl+C to stop\n" << std::endl;

    // Run (blocks until stopped)
    server.run();

    std::cout << "Server stopped." << std::endl;
    return 0;
}
