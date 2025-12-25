/**
 * @file stdio_example.cpp
 * @brief STDIO Transport Example
 *
 * Demonstrates:
 * - Using STDIO transport for local CLI integration
 * - Integrating with local LLM tools
 * - Simple tool registration
 *
 * Usage:
 *   echo '{"jsonrpc":"2.0","id":1,"method":"tools/list","params":{}}' | ./mcp_stdio_example
 *
 * Or pipe from an LLM CLI tool:
 *   llm_cli --mcp-server ./mcp_stdio_example
 */

#include <mcp/MCP.h>
#include <iostream>
#include <fstream>
#include <sstream>
#include <ctime>

// =============================================================================
// File System Tools (example tools for LLM integration)
// =============================================================================

MCP_TOOL(read_file,
    .description("Read contents of a file")
    .param("path", "string", "Path to the file to read", true)
    .handler([](const mcp::Value& params) -> mcp::Value {
        std::string path = params["path"].asString();

        std::ifstream file(path);
        if (!file.is_open()) {
            throw std::runtime_error("Cannot open file: " + path);
        }

        std::stringstream buffer;
        buffer << file.rdbuf();
        return mcp::Value(buffer.str());
    })
    .category("filesystem")
);

MCP_TOOL(write_file,
    .description("Write contents to a file")
    .param("path", "string", "Path to the file to write", true)
    .param("content", "string", "Content to write", true)
    .param("append", "boolean", "Append to existing file", false)
    .handler([](const mcp::Value& params) -> mcp::Value {
        std::string path = params["path"].asString();
        std::string content = params["content"].asString();
        bool append = params.contains("append") ? params["append"].asBool() : false;

        std::ios_base::openmode mode = std::ios::out;
        if (append) {
            mode |= std::ios::app;
        }

        std::ofstream file(path, mode);
        if (!file.is_open()) {
            throw std::runtime_error("Cannot open file for writing: " + path);
        }

        file << content;
        file.close();

        return mcp::Value::Object{
            {"success", true},
            {"path", path},
            {"bytes_written", static_cast<int64_t>(content.size())}
        };
    })
    .category("filesystem")
);

MCP_TOOL(list_files,
    .description("List files in a directory")
    .param("path", "string", "Directory path", true)
    .handler([](const mcp::Value& params) -> mcp::Value {
        std::string path = params["path"].asString();

        // Note: This is a simplified example
        // In production, you'd use std::filesystem or platform APIs
        mcp::Value::Array files;

        // Placeholder - actual implementation would list directory
        files.push_back(mcp::Value::Object{
            {"name", "example.txt"},
            {"type", "file"},
            {"size", 1024}
        });

        return mcp::Value::Object{
            {"path", path},
            {"files", std::move(files)}
        };
    })
    .category("filesystem")
);

// =============================================================================
// Utility Tools
// =============================================================================

MCP_TOOL(get_time,
    .description("Get current date and time")
    .param("format", "string", "Time format (iso, unix, readable)", false)
    .handler([](const mcp::Value& params) -> mcp::Value {
        std::string format = params.contains("format")
            ? params["format"].asString()
            : "readable";

        std::time_t now = std::time(nullptr);

        if (format == "unix") {
            return mcp::Value(static_cast<int64_t>(now));
        }

        char buffer[100];
        std::tm* timeinfo = std::localtime(&now);

        if (format == "iso") {
            std::strftime(buffer, sizeof(buffer), "%Y-%m-%dT%H:%M:%S", timeinfo);
        } else {
            std::strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", timeinfo);
        }

        return mcp::Value(std::string(buffer));
    })
    .category("utility")
);

MCP_TOOL(execute_command,
    .description("Execute a shell command (with caution)")
    .param("command", "string", "Command to execute", true)
    .param("working_dir", "string", "Working directory", false)
    .handler([](const mcp::Value& params) -> mcp::Value {
        std::string command = params["command"].asString();

        // Security note: In production, validate and sanitize commands
        FILE* pipe = popen(command.c_str(), "r");
        if (!pipe) {
            throw std::runtime_error("Failed to execute command");
        }

        std::string result;
        char buffer[128];
        while (fgets(buffer, sizeof(buffer), pipe) != nullptr) {
            result += buffer;
        }

        int status = pclose(pipe);

        return mcp::Value::Object{
            {"output", result},
            {"exit_code", status}
        };
    })
    .category("system")
);

// =============================================================================
// Main
// =============================================================================

int main(int argc, char* argv[]) {
    // Check for help flag
    for (int i = 1; i < argc; ++i) {
        if (std::string(argv[i]) == "--help") {
            std::cerr << "MCP STDIO Server\n"
                      << "\n"
                      << "This server uses STDIO for communication.\n"
                      << "Send JSON-RPC messages to stdin, receive responses on stdout.\n"
                      << "\n"
                      << "Example:\n"
                      << "  echo '{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/list\"}' | " << argv[0] << "\n"
                      << "\n"
                      << "Available tools:\n"
                      << "  - read_file: Read file contents\n"
                      << "  - write_file: Write to a file\n"
                      << "  - list_files: List directory contents\n"
                      << "  - get_time: Get current time\n"
                      << "  - execute_command: Run a shell command\n";
            return 0;
        }
    }

    // Configure for STDIO transport
    mcp::ServerConfig config;
    config.name = "MCP STDIO Server";
    config.version = "1.0.0";
    config.enableStdio = true;
    config.enableTcp = false;
    config.enableLogging = false;  // Don't log to stderr in STDIO mode

    // Create and run server
    mcp::Server server(config);
    server.run();

    return 0;
}
