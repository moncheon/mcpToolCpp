/**
 * @file Server.h
 * @brief MCP Server Implementation
 *
 * Provides JSON-RPC 2.0 compliant MCP server that exposes
 * registered tools and methods to clients.
 */

#pragma once

#include "mcp/Config.h"

#if MCP_ENABLED

#include "mcp/Types.h"
#include "mcp/Json.h"
#include "mcp/Transport.h"
#include "mcp/Reflection.h"
#include <string>
#include <memory>
#include <functional>
#include <map>
#include <iostream>

namespace mcp {

// =============================================================================
// JSON-RPC Constants
// =============================================================================

namespace jsonrpc {
    constexpr const char* VERSION = "2.0";

    // Standard error codes
    constexpr int PARSE_ERROR = -32700;
    constexpr int INVALID_REQUEST = -32600;
    constexpr int METHOD_NOT_FOUND = -32601;
    constexpr int INVALID_PARAMS = -32602;
    constexpr int INTERNAL_ERROR = -32603;

    // MCP-specific error codes
    constexpr int TOOL_NOT_FOUND = -32001;
    constexpr int INSTANCE_NOT_FOUND = -32002;
    constexpr int INVOCATION_ERROR = -32003;
}

// =============================================================================
// Server Configuration
// =============================================================================

/**
 * @brief Server configuration options
 */
struct MCP_API ServerConfig {
    std::string name = "MCP C++ Server";
    std::string version = "1.0.0";
    int port = MCP_DEFAULT_PORT;
    bool enableStdio = false;
    bool enableTcp = true;
    bool enableLogging = MCP_ENABLE_LOGGING;

    // Capabilities
    bool supportsTools = true;
    bool supportsPrompts = false;
    bool supportsResources = false;
};

// =============================================================================
// MCP Server
// =============================================================================

/**
 * @brief Main MCP Server class
 *
 * Handles JSON-RPC requests and routes them to registered tools/methods.
 */
class MCP_API Server {
public:
    explicit Server(ServerConfig config = {})
        : config_(std::move(config))
        , running_(false) {}

    ~Server() {
        stop();
    }

    /**
     * @brief Start the server
     */
    bool start() {
        if (running_) return true;

        if (config_.enableStdio) {
            stdioTransport_ = std::make_unique<StdioTransport>();
            stdioTransport_->setMessageHandler(
                [this](const std::string& msg, std::function<void(const std::string&)> respond) {
                    handleMessage(msg, respond);
                }
            );
            if (!stdioTransport_->start()) {
                log("Failed to start STDIO transport");
                return false;
            }
        }

        if (config_.enableTcp) {
            tcpTransport_ = std::make_unique<TcpTransport>(config_.port);
            tcpTransport_->setMessageHandler(
                [this](const std::string& msg, std::function<void(const std::string&)> respond) {
                    handleMessage(msg, respond);
                }
            );
            if (!tcpTransport_->start()) {
                log("Failed to start TCP transport on port " + std::to_string(config_.port));
                return false;
            }
            log("MCP Server listening on port " + std::to_string(config_.port));
        }

        running_ = true;
        return true;
    }

    /**
     * @brief Stop the server
     */
    void stop() {
        if (!running_) return;
        running_ = false;

        if (stdioTransport_) {
            stdioTransport_->stop();
            stdioTransport_.reset();
        }

        if (tcpTransport_) {
            tcpTransport_->stop();
            tcpTransport_.reset();
        }

        log("MCP Server stopped");
    }

    /**
     * @brief Check if server is running
     */
    bool isRunning() const { return running_; }

    /**
     * @brief Run the server (blocking)
     */
    void run() {
        if (!start()) return;

        while (running_) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
    }

    /**
     * @brief Get server configuration
     */
    const ServerConfig& getConfig() const { return config_; }

    /**
     * @brief Register a tool directly on the server
     */
    void registerTool(ToolDefinition tool) {
        TypeRegistry::instance().registerTool(std::move(tool));
    }

    /**
     * @brief Register an instance for method invocation
     */
    template<typename T>
    void registerInstance(const std::string& name, T* instance) {
        TypeRegistry::instance().registerInstance(name, instance);
    }

    /**
     * @brief Set custom logger
     */
    void setLogger(std::function<void(const std::string&)> logger) {
        logger_ = std::move(logger);
    }

private:
    void log(const std::string& message) {
        if (!config_.enableLogging) return;
        if (logger_) {
            logger_(message);
        } else {
            std::cerr << "[MCP] " << message << std::endl;
        }
    }

    void handleMessage(const std::string& message,
                      std::function<void(const std::string&)> respond) {
        Value response;

        try {
            Value request = json::parse(message);
            response = processRequest(request);
        } catch (const json::ParseError& e) {
            response = makeError(nullptr, jsonrpc::PARSE_ERROR, "Parse error: " + std::string(e.what()));
        } catch (const std::exception& e) {
            response = makeError(nullptr, jsonrpc::INTERNAL_ERROR, "Internal error: " + std::string(e.what()));
        }

        std::string responseStr = json::stringify(response);
        respond(responseStr);
    }

    Value processRequest(const Value& request) {
        // Validate JSON-RPC format
        if (!request.isObject()) {
            return makeError(nullptr, jsonrpc::INVALID_REQUEST, "Request must be an object");
        }

        // Extract id (can be null, number, or string)
        Value id = request.contains("id") ? request["id"] : Value();

        // Validate jsonrpc version
        if (!request.contains("jsonrpc") || request["jsonrpc"].getString() != jsonrpc::VERSION) {
            return makeError(id, jsonrpc::INVALID_REQUEST, "Invalid JSON-RPC version");
        }

        // Get method
        if (!request.contains("method") || !request["method"].isString()) {
            return makeError(id, jsonrpc::INVALID_REQUEST, "Missing or invalid method");
        }

        std::string method = request["method"].asString();
        Value params = request.contains("params") ? request["params"] : Value::Object{};

        // Route to handler
        return routeMethod(id, method, params);
    }

    Value routeMethod(const Value& id, const std::string& method, const Value& params) {
        // MCP Protocol Methods
        if (method == "initialize") {
            return handleInitialize(id, params);
        }
        if (method == "initialized") {
            return handleInitialized(id);
        }
        if (method == "tools/list") {
            return handleToolsList(id, params);
        }
        if (method == "tools/call") {
            return handleToolsCall(id, params);
        }
        if (method == "ping") {
            return makeResult(id, Value::Object{});
        }

        // Check for direct tool invocation (tool_name or instance.method)
        size_t dotPos = method.find('.');
        if (dotPos != std::string::npos) {
            std::string instanceName = method.substr(0, dotPos);
            std::string methodName = method.substr(dotPos + 1);
            return invokeInstanceMethod(id, instanceName, methodName, params);
        }

        // Try as direct tool call
        auto* tool = TypeRegistry::instance().getTool(method);
        if (tool) {
            return invokeTool(id, *tool, params);
        }

        return makeError(id, jsonrpc::METHOD_NOT_FOUND, "Method not found: " + method);
    }

    Value handleInitialize(const Value& id, const Value& params) {
        Value::Object capabilities;

        if (config_.supportsTools) {
            capabilities["tools"] = Value::Object{
                {"listChanged", false}
            };
        }

        Value::Object result;
        result["protocolVersion"] = "2024-11-05";
        result["capabilities"] = std::move(capabilities);
        result["serverInfo"] = Value::Object{
            {"name", config_.name},
            {"version", config_.version}
        };

        return makeResult(id, result);
    }

    Value handleInitialized(const Value& id) {
        // Client acknowledged initialization
        return makeResult(id, Value::Object{});
    }

    Value handleToolsList(const Value& id, const Value& params) {
        Value::Array tools;

        // Add registered tools
        for (const auto& [name, tool] : TypeRegistry::instance().allTools()) {
            tools.push_back(tool.toSchema());
        }

        // Add class methods as tools
        for (const auto& [className, classInfo] : TypeRegistry::instance().allClasses()) {
            for (const auto& [methodName, methodInfo] : classInfo.methods) {
                Value::Object toolSchema;
                toolSchema["name"] = className + "." + methodName;
                toolSchema["description"] = methodInfo.description.empty()
                    ? "Method " + methodName + " of class " + className
                    : methodInfo.description;

                Value::Object inputSchema;
                inputSchema["type"] = "object";

                Value::Object properties;
                Value::Array required;

                // Add instance parameter
                properties["_instance"] = Value::Object{
                    {"type", "string"},
                    {"description", "Instance name to invoke method on"}
                };
                required.push_back("_instance");

                // Add method parameters
                for (const auto& p : methodInfo.parameters) {
                    properties[p.name] = Value::Object{
                        {"type", p.type},
                        {"description", p.description}
                    };
                    if (p.required) {
                        required.push_back(p.name);
                    }
                }

                inputSchema["properties"] = std::move(properties);
                inputSchema["required"] = std::move(required);
                toolSchema["inputSchema"] = std::move(inputSchema);

                tools.push_back(std::move(toolSchema));
            }
        }

        return makeResult(id, Value::Object{{"tools", std::move(tools)}});
    }

    Value handleToolsCall(const Value& id, const Value& params) {
        if (!params.contains("name") || !params["name"].isString()) {
            return makeError(id, jsonrpc::INVALID_PARAMS, "Missing tool name");
        }

        std::string toolName = params["name"].asString();
        Value arguments = params.contains("arguments") ? params["arguments"] : Value::Object{};

        // Check for class.method format
        size_t dotPos = toolName.find('.');
        if (dotPos != std::string::npos) {
            std::string className = toolName.substr(0, dotPos);
            std::string methodName = toolName.substr(dotPos + 1);

            // Get instance name from arguments
            std::string instanceName;
            if (arguments.contains("_instance")) {
                instanceName = arguments["_instance"].asString();
            }

            return invokeClassMethod(id, className, methodName, instanceName, arguments);
        }

        // Look up direct tool
        auto* tool = TypeRegistry::instance().getTool(toolName);
        if (!tool) {
            return makeError(id, jsonrpc::TOOL_NOT_FOUND, "Tool not found: " + toolName);
        }

        return invokeTool(id, *tool, arguments);
    }

    Value invokeTool(const Value& id, const ToolDefinition& tool, const Value& params) {
        try {
            Value result = tool.handler(params);
            return makeToolResult(id, result);
        } catch (const std::exception& e) {
            return makeToolError(id, e.what());
        }
    }

    Value invokeInstanceMethod(const Value& id, const std::string& instanceName,
                               const std::string& methodName, const Value& params) {
        std::type_index typeIdx(typeid(void));
        void* instance = TypeRegistry::instance().getInstance(instanceName, &typeIdx);

        if (!instance) {
            return makeError(id, jsonrpc::INSTANCE_NOT_FOUND,
                           "Instance not found: " + instanceName);
        }

        // Find the class info
        for (const auto& [className, classInfo] : TypeRegistry::instance().allClasses()) {
            if (classInfo.typeIndex == typeIdx) {
                auto it = classInfo.methods.find(methodName);
                if (it != classInfo.methods.end()) {
                    try {
                        Value result = it->second.invoker(instance, params);
                        return makeResult(id, result);
                    } catch (const std::exception& e) {
                        return makeError(id, jsonrpc::INVOCATION_ERROR, e.what());
                    }
                }
            }
        }

        return makeError(id, jsonrpc::METHOD_NOT_FOUND,
                        "Method not found: " + instanceName + "." + methodName);
    }

    Value invokeClassMethod(const Value& id, const std::string& className,
                           const std::string& methodName, const std::string& instanceName,
                           const Value& params) {
        auto* classInfo = TypeRegistry::instance().getClass(className);
        if (!classInfo) {
            return makeError(id, jsonrpc::METHOD_NOT_FOUND, "Class not found: " + className);
        }

        auto it = classInfo->methods.find(methodName);
        if (it == classInfo->methods.end()) {
            return makeError(id, jsonrpc::METHOD_NOT_FOUND,
                           "Method not found: " + className + "." + methodName);
        }

        // Get instance
        void* instance = nullptr;
        if (!instanceName.empty()) {
            instance = TypeRegistry::instance().getInstance(instanceName);
        }

        if (!instance) {
            return makeError(id, jsonrpc::INSTANCE_NOT_FOUND,
                           "Instance not found or not specified");
        }

        try {
            Value result = it->second.invoker(instance, params);
            return makeToolResult(id, result);
        } catch (const std::exception& e) {
            return makeToolError(id, e.what());
        }
    }

    Value makeResult(const Value& id, Value result) {
        return Value::Object{
            {"jsonrpc", jsonrpc::VERSION},
            {"id", id},
            {"result", std::move(result)}
        };
    }

    Value makeToolResult(const Value& id, Value content) {
        return Value::Object{
            {"jsonrpc", jsonrpc::VERSION},
            {"id", id},
            {"result", Value::Object{
                {"content", Value::Array{
                    Value::Object{
                        {"type", "text"},
                        {"text", json::stringify(content)}
                    }
                }},
                {"isError", false}
            }}
        };
    }

    Value makeToolError(const Value& id, const std::string& message) {
        return Value::Object{
            {"jsonrpc", jsonrpc::VERSION},
            {"id", id},
            {"result", Value::Object{
                {"content", Value::Array{
                    Value::Object{
                        {"type", "text"},
                        {"text", message}
                    }
                }},
                {"isError", true}
            }}
        };
    }

    Value makeError(const Value& id, int code, const std::string& message) {
        return Value::Object{
            {"jsonrpc", jsonrpc::VERSION},
            {"id", id},
            {"error", Value::Object{
                {"code", code},
                {"message", message}
            }}
        };
    }

    ServerConfig config_;
    std::atomic<bool> running_;
    std::unique_ptr<StdioTransport> stdioTransport_;
    std::unique_ptr<TcpTransport> tcpTransport_;
    std::function<void(const std::string&)> logger_;
};

// =============================================================================
// Convenience Singleton
// =============================================================================

/**
 * @brief Get the global MCP server instance
 */
inline Server& getServer() {
    static Server server;
    return server;
}

} // namespace mcp

#endif // MCP_ENABLED
