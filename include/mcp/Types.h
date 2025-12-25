/**
 * @file Types.h
 * @brief Core MCP Types and Value System
 *
 * Defines JSON-compatible value types and MCP protocol structures.
 */

#pragma once

#include "mcp/Config.h"

#if MCP_ENABLED

#include <string>
#include <vector>
#include <map>
#include <memory>
#include <variant>
#include <optional>
#include <functional>
#include <any>
#include <typeindex>

namespace mcp {

// =============================================================================
// Forward Declarations
// =============================================================================

class Value;
class ToolInfo;
class MethodInfo;
class ClassInfo;

// =============================================================================
// JSON Value Type
// =============================================================================

/**
 * @brief Represents a JSON-compatible value
 *
 * Can hold null, boolean, number (int64/double), string, array, or object.
 */
class MCP_API Value {
public:
    using Null = std::monostate;
    using Bool = bool;
    using Int = int64_t;
    using Double = double;
    using String = std::string;
    using Array = std::vector<Value>;
    using Object = std::map<std::string, Value>;

    using Variant = std::variant<Null, Bool, Int, Double, String, Array, Object>;

private:
    Variant data_;

public:
    // Constructors
    Value() : data_(Null{}) {}
    Value(std::nullptr_t) : data_(Null{}) {}
    Value(bool v) : data_(v) {}
    Value(int v) : data_(static_cast<Int>(v)) {}
    Value(int64_t v) : data_(v) {}
    Value(double v) : data_(v) {}
    Value(const char* v) : data_(String(v)) {}
    Value(const String& v) : data_(v) {}
    Value(String&& v) : data_(std::move(v)) {}
    Value(const Array& v) : data_(v) {}
    Value(Array&& v) : data_(std::move(v)) {}
    Value(const Object& v) : data_(v) {}
    Value(Object&& v) : data_(std::move(v)) {}

    // Initializer list constructors
    Value(std::initializer_list<Value> arr) : data_(Array(arr)) {}
    Value(std::initializer_list<std::pair<std::string, Value>> obj) {
        Object o;
        for (const auto& p : obj) {
            o[p.first] = p.second;
        }
        data_ = std::move(o);
    }

    // Type checks
    bool isNull() const { return std::holds_alternative<Null>(data_); }
    bool isBool() const { return std::holds_alternative<Bool>(data_); }
    bool isInt() const { return std::holds_alternative<Int>(data_); }
    bool isDouble() const { return std::holds_alternative<Double>(data_); }
    bool isNumber() const { return isInt() || isDouble(); }
    bool isString() const { return std::holds_alternative<String>(data_); }
    bool isArray() const { return std::holds_alternative<Array>(data_); }
    bool isObject() const { return std::holds_alternative<Object>(data_); }

    // Getters (with type checking)
    Bool asBool() const { return std::get<Bool>(data_); }
    Int asInt() const {
        if (isInt()) return std::get<Int>(data_);
        if (isDouble()) return static_cast<Int>(std::get<Double>(data_));
        throw std::bad_variant_access();
    }
    Double asDouble() const {
        if (isDouble()) return std::get<Double>(data_);
        if (isInt()) return static_cast<Double>(std::get<Int>(data_));
        throw std::bad_variant_access();
    }
    const String& asString() const { return std::get<String>(data_); }
    const Array& asArray() const { return std::get<Array>(data_); }
    const Object& asObject() const { return std::get<Object>(data_); }

    // Mutable getters
    String& asString() { return std::get<String>(data_); }
    Array& asArray() { return std::get<Array>(data_); }
    Object& asObject() { return std::get<Object>(data_); }

    // Safe getters with defaults
    Bool getBool(Bool defaultVal = false) const {
        return isBool() ? asBool() : defaultVal;
    }
    Int getInt(Int defaultVal = 0) const {
        return isNumber() ? asInt() : defaultVal;
    }
    Double getDouble(Double defaultVal = 0.0) const {
        return isNumber() ? asDouble() : defaultVal;
    }
    String getString(const String& defaultVal = "") const {
        return isString() ? asString() : defaultVal;
    }

    // Object access operators
    Value& operator[](const std::string& key) {
        if (!isObject()) data_ = Object{};
        return std::get<Object>(data_)[key];
    }

    const Value& operator[](const std::string& key) const {
        static const Value nullValue;
        if (!isObject()) return nullValue;
        auto& obj = std::get<Object>(data_);
        auto it = obj.find(key);
        return it != obj.end() ? it->second : nullValue;
    }

    // Array access
    Value& operator[](size_t index) {
        return std::get<Array>(data_)[index];
    }

    const Value& operator[](size_t index) const {
        return std::get<Array>(data_)[index];
    }

    // Check if key exists in object
    bool contains(const std::string& key) const {
        if (!isObject()) return false;
        return std::get<Object>(data_).count(key) > 0;
    }

    // Get size (for arrays and objects)
    size_t size() const {
        if (isArray()) return std::get<Array>(data_).size();
        if (isObject()) return std::get<Object>(data_).size();
        return 0;
    }

    // Comparison
    bool operator==(const Value& other) const { return data_ == other.data_; }
    bool operator!=(const Value& other) const { return data_ != other.data_; }

    // Get underlying variant
    const Variant& variant() const { return data_; }
    Variant& variant() { return data_; }
};

// =============================================================================
// Parameter Schema
// =============================================================================

/**
 * @brief Describes a parameter for a tool or method
 */
struct MCP_API ParamSchema {
    std::string name;
    std::string type;           // "string", "number", "boolean", "object", "array"
    std::string description;
    bool required = true;
    Value defaultValue;
    std::vector<Value> enumValues;  // For enum-like parameters

    ParamSchema() = default;
    ParamSchema(std::string n, std::string t, std::string desc = "", bool req = true)
        : name(std::move(n)), type(std::move(t)), description(std::move(desc)), required(req) {}
};

// =============================================================================
// Tool Definition
// =============================================================================

/**
 * @brief Function signature for tool handlers
 */
using ToolHandler = std::function<Value(const Value& params)>;

/**
 * @brief Complete tool definition
 */
struct MCP_API ToolDefinition {
    std::string name;
    std::string description;
    std::vector<ParamSchema> parameters;
    ToolHandler handler;
    std::string category;          // Optional grouping
    std::vector<std::string> tags; // Optional tags for filtering

    Value toSchema() const;
};

// =============================================================================
// Method Invocation Context
// =============================================================================

/**
 * @brief Context passed to method handlers
 */
struct MCP_API InvocationContext {
    std::string toolName;
    std::string methodName;
    void* instance = nullptr;    // For class methods
    std::type_index instanceType = std::type_index(typeid(void));
    Value metadata;

    InvocationContext() : instanceType(typeid(void)) {}
};

// =============================================================================
// Result Types
// =============================================================================

/**
 * @brief Result of a tool invocation
 */
struct MCP_API ToolResult {
    bool success = true;
    Value content;
    std::string errorMessage;
    int errorCode = 0;

    static ToolResult ok(Value content = Value()) {
        return {true, std::move(content), "", 0};
    }

    static ToolResult error(const std::string& message, int code = -1) {
        return {false, Value(), message, code};
    }

    Value toValue() const {
        if (success) {
            return content;
        } else {
            return Value::Object{
                {"error", Value::Object{
                    {"code", errorCode},
                    {"message", errorMessage}
                }}
            };
        }
    }
};

// =============================================================================
// Type Conversion Utilities
// =============================================================================

/**
 * @brief Type traits for converting C++ types to JSON schema types
 */
template<typename T>
struct TypeToSchema {
    static std::string name() { return "object"; }
};

template<> struct TypeToSchema<bool> {
    static std::string name() { return "boolean"; }
};

template<> struct TypeToSchema<int> {
    static std::string name() { return "integer"; }
};

template<> struct TypeToSchema<int64_t> {
    static std::string name() { return "integer"; }
};

template<> struct TypeToSchema<float> {
    static std::string name() { return "number"; }
};

template<> struct TypeToSchema<double> {
    static std::string name() { return "number"; }
};

template<> struct TypeToSchema<std::string> {
    static std::string name() { return "string"; }
};

template<> struct TypeToSchema<const char*> {
    static std::string name() { return "string"; }
};

template<typename T>
struct TypeToSchema<std::vector<T>> {
    static std::string name() { return "array"; }
};

template<typename K, typename V>
struct TypeToSchema<std::map<K, V>> {
    static std::string name() { return "object"; }
};

// =============================================================================
// Value Conversion
// =============================================================================

/**
 * @brief Convert Value to C++ type
 */
template<typename T>
T fromValue(const Value& v);

template<>
inline bool fromValue<bool>(const Value& v) { return v.asBool(); }

template<>
inline int fromValue<int>(const Value& v) { return static_cast<int>(v.asInt()); }

template<>
inline int64_t fromValue<int64_t>(const Value& v) { return v.asInt(); }

template<>
inline float fromValue<float>(const Value& v) { return static_cast<float>(v.asDouble()); }

template<>
inline double fromValue<double>(const Value& v) { return v.asDouble(); }

template<>
inline std::string fromValue<std::string>(const Value& v) { return v.asString(); }

/**
 * @brief Convert C++ type to Value
 */
template<typename T>
Value toValue(const T& v);

template<>
inline Value toValue<bool>(const bool& v) { return Value(v); }

template<>
inline Value toValue<int>(const int& v) { return Value(v); }

template<>
inline Value toValue<int64_t>(const int64_t& v) { return Value(v); }

template<>
inline Value toValue<float>(const float& v) { return Value(static_cast<double>(v)); }

template<>
inline Value toValue<double>(const double& v) { return Value(v); }

template<>
inline Value toValue<std::string>(const std::string& v) { return Value(v); }

template<>
inline Value toValue<const char*>(const char* const& v) { return Value(v); }

template<>
inline Value toValue<Value>(const Value& v) { return v; }

} // namespace mcp

#endif // MCP_ENABLED
