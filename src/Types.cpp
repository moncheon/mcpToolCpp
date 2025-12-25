/**
 * @file Types.cpp
 * @brief Implementation of MCP Types
 */

#include "mcp/Types.h"

#if MCP_ENABLED

#include "mcp/Json.h"

namespace mcp {

Value ToolDefinition::toSchema() const {
    Value::Object schema;
    schema["name"] = name;
    schema["description"] = description;

    Value::Object inputSchema;
    inputSchema["type"] = "object";

    Value::Object properties;
    Value::Array required;

    for (const auto& param : parameters) {
        Value::Object propSchema;
        propSchema["type"] = param.type;
        if (!param.description.empty()) {
            propSchema["description"] = param.description;
        }
        if (!param.enumValues.empty()) {
            Value::Array enumArr;
            for (const auto& e : param.enumValues) {
                enumArr.push_back(e);
            }
            propSchema["enum"] = std::move(enumArr);
        }
        properties[param.name] = std::move(propSchema);

        if (param.required) {
            required.push_back(param.name);
        }
    }

    inputSchema["properties"] = std::move(properties);
    if (!required.empty()) {
        inputSchema["required"] = std::move(required);
    }

    schema["inputSchema"] = std::move(inputSchema);

    return schema;
}

} // namespace mcp

#endif // MCP_ENABLED
