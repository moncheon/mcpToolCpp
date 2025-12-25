/**
 * @file Reflection.h
 * @brief MCP Reflection System and Registration Macros
 *
 * Provides macros for registering classes, methods, and properties
 * to be exposed via MCP protocol.
 *
 * Usage:
 *   MCP_CLASS(MyClass, MCP="true")
 *   MCP_METHOD(myMethod, MCP="true")
 */

#pragma once

#include "mcp/Config.h"

#if MCP_ENABLED

#include "mcp/Types.h"
#include <string>
#include <vector>
#include <map>
#include <memory>
#include <functional>
#include <typeindex>
#include <type_traits>
#include <tuple>

namespace mcp {

// =============================================================================
// Method Wrapper Traits
// =============================================================================

namespace detail {

/**
 * @brief Extract function signature components
 */
template<typename T>
struct FunctionTraits;

// Free function
template<typename R, typename... Args>
struct FunctionTraits<R(*)(Args...)> {
    using ReturnType = R;
    using ArgsTuple = std::tuple<Args...>;
    static constexpr size_t ArgCount = sizeof...(Args);
};

// Member function
template<typename C, typename R, typename... Args>
struct FunctionTraits<R(C::*)(Args...)> {
    using ClassType = C;
    using ReturnType = R;
    using ArgsTuple = std::tuple<Args...>;
    static constexpr size_t ArgCount = sizeof...(Args);
    static constexpr bool IsConst = false;
};

// Const member function
template<typename C, typename R, typename... Args>
struct FunctionTraits<R(C::*)(Args...) const> {
    using ClassType = C;
    using ReturnType = R;
    using ArgsTuple = std::tuple<Args...>;
    static constexpr size_t ArgCount = sizeof...(Args);
    static constexpr bool IsConst = true;
};

// Lambda/functor
template<typename T>
struct FunctionTraits : FunctionTraits<decltype(&T::operator())> {};

/**
 * @brief Extract argument at index from Value array
 */
template<typename T>
T extractArg(const Value& params, size_t index, const std::string& name) {
    if (params.isArray() && index < params.size()) {
        return fromValue<T>(params[index]);
    }
    if (params.isObject() && params.contains(name)) {
        return fromValue<T>(params[name]);
    }
    return T{};
}

/**
 * @brief Helper to invoke function with extracted arguments
 */
template<typename F, typename Tuple, size_t... I>
auto invokeWithTuple(F&& f, const Value& params,
                      const std::vector<std::string>& names,
                      std::index_sequence<I...>) {
    return f(extractArg<std::tuple_element_t<I, Tuple>>(params, I, names[I])...);
}

} // namespace detail

// =============================================================================
// Method Info
// =============================================================================

/**
 * @brief Describes a registered method
 */
struct MCP_API MethodInfo {
    std::string name;
    std::string description;
    std::vector<ParamSchema> parameters;
    std::string returnType;
    bool isStatic = false;
    bool isConst = false;
    std::function<Value(void*, const Value&)> invoker;

    Value toSchema() const {
        Value::Object schema;
        schema["name"] = name;
        schema["description"] = description;
        schema["returnType"] = returnType;

        Value::Array params;
        for (const auto& p : parameters) {
            params.push_back(Value::Object{
                {"name", p.name},
                {"type", p.type},
                {"description", p.description},
                {"required", p.required}
            });
        }
        schema["parameters"] = std::move(params);

        return schema;
    }
};

// =============================================================================
// Property Info
// =============================================================================

/**
 * @brief Describes a registered property
 */
struct MCP_API PropertyInfo {
    std::string name;
    std::string type;
    std::string description;
    bool readable = true;
    bool writable = true;
    std::function<Value(void*)> getter;
    std::function<void(void*, const Value&)> setter;
};

// =============================================================================
// Class Info
// =============================================================================

/**
 * @brief Describes a registered class
 */
struct MCP_API ClassInfo {
    std::string name;
    std::string description;
    std::type_index typeIndex;
    std::vector<std::string> baseClasses;
    std::vector<std::string> interfaces;
    std::map<std::string, MethodInfo> methods;
    std::map<std::string, PropertyInfo> properties;
    std::function<void*()> defaultConstructor;
    std::function<void(void*)> destructor;

    ClassInfo() : typeIndex(typeid(void)) {}

    Value toSchema() const {
        Value::Object schema;
        schema["name"] = name;
        schema["description"] = description;

        Value::Array bases;
        for (const auto& b : baseClasses) bases.push_back(b);
        schema["baseClasses"] = std::move(bases);

        Value::Array ifaces;
        for (const auto& i : interfaces) ifaces.push_back(i);
        schema["interfaces"] = std::move(ifaces);

        Value::Object methodsObj;
        for (const auto& [mname, minfo] : methods) {
            methodsObj[mname] = minfo.toSchema();
        }
        schema["methods"] = std::move(methodsObj);

        return schema;
    }
};

// =============================================================================
// Interface Info
// =============================================================================

/**
 * @brief Describes a registered interface
 */
struct MCP_API InterfaceInfo {
    std::string name;
    std::string description;
    std::type_index typeIndex;
    std::vector<MethodInfo> requiredMethods;

    InterfaceInfo() : typeIndex(typeid(void)) {}
};

// =============================================================================
// Type Registry
// =============================================================================

/**
 * @brief Global registry for MCP-enabled types
 */
class MCP_API TypeRegistry {
public:
    static TypeRegistry& instance() {
        static TypeRegistry registry;
        return registry;
    }

    // Class registration
    void registerClass(const std::string& name, ClassInfo info) {
        classes_[name] = std::move(info);
        typeToClass_[info.typeIndex] = name;
    }

    ClassInfo* getClass(const std::string& name) {
        auto it = classes_.find(name);
        return it != classes_.end() ? &it->second : nullptr;
    }

    template<typename T>
    ClassInfo* getClassByType() {
        auto it = typeToClass_.find(std::type_index(typeid(T)));
        if (it != typeToClass_.end()) {
            return getClass(it->second);
        }
        return nullptr;
    }

    // Interface registration
    void registerInterface(const std::string& name, InterfaceInfo info) {
        interfaces_[name] = std::move(info);
    }

    InterfaceInfo* getInterface(const std::string& name) {
        auto it = interfaces_.find(name);
        return it != interfaces_.end() ? &it->second : nullptr;
    }

    // Free function tools
    void registerTool(ToolDefinition tool) {
        tools_[tool.name] = std::move(tool);
    }

    ToolDefinition* getTool(const std::string& name) {
        auto it = tools_.find(name);
        return it != tools_.end() ? &it->second : nullptr;
    }

    // Instance management
    template<typename T>
    void registerInstance(const std::string& name, T* instance) {
        instances_[name] = {instance, std::type_index(typeid(T))};
    }

    void* getInstance(const std::string& name, std::type_index* outType = nullptr) {
        auto it = instances_.find(name);
        if (it != instances_.end()) {
            if (outType) *outType = it->second.second;
            return it->second.first;
        }
        return nullptr;
    }

    void unregisterInstance(const std::string& name) {
        instances_.erase(name);
    }

    // Enumeration
    const std::map<std::string, ClassInfo>& allClasses() const { return classes_; }
    const std::map<std::string, InterfaceInfo>& allInterfaces() const { return interfaces_; }
    const std::map<std::string, ToolDefinition>& allTools() const { return tools_; }

    // Generate full schema
    Value generateSchema() const {
        Value::Object schema;

        Value::Object classesObj;
        for (const auto& [name, info] : classes_) {
            classesObj[name] = info.toSchema();
        }
        schema["classes"] = std::move(classesObj);

        Value::Object toolsObj;
        for (const auto& [name, tool] : tools_) {
            toolsObj[name] = tool.toSchema();
        }
        schema["tools"] = std::move(toolsObj);

        return schema;
    }

private:
    TypeRegistry() = default;

    std::map<std::string, ClassInfo> classes_;
    std::map<std::type_index, std::string> typeToClass_;
    std::map<std::string, InterfaceInfo> interfaces_;
    std::map<std::string, ToolDefinition> tools_;
    std::map<std::string, std::pair<void*, std::type_index>> instances_;
};

// =============================================================================
// Registration Helpers
// =============================================================================

/**
 * @brief Builder for registering a class
 */
template<typename T>
class ClassRegistrar {
public:
    explicit ClassRegistrar(const std::string& name) {
        info_.name = name;
        info_.typeIndex = std::type_index(typeid(T));

        // Default constructor if available
        if constexpr (std::is_default_constructible_v<T>) {
            info_.defaultConstructor = []() -> void* { return new T(); };
        }

        // Destructor
        info_.destructor = [](void* p) { delete static_cast<T*>(p); };
    }

    ClassRegistrar& description(const std::string& desc) {
        info_.description = desc;
        return *this;
    }

    template<typename Base>
    ClassRegistrar& baseClass() {
        auto* baseInfo = TypeRegistry::instance().template getClassByType<Base>();
        if (baseInfo) {
            info_.baseClasses.push_back(baseInfo->name);
        }
        return *this;
    }

    ClassRegistrar& implements(const std::string& interfaceName) {
        info_.interfaces.push_back(interfaceName);
        return *this;
    }

    template<typename R, typename... Args>
    ClassRegistrar& method(const std::string& name, R(T::*func)(Args...),
                          const std::string& desc = "",
                          std::vector<std::string> paramNames = {}) {
        MethodInfo mi;
        mi.name = name;
        mi.description = desc;
        mi.returnType = TypeToSchema<R>::name();
        mi.isConst = false;

        // Build parameter info
        buildParams<Args...>(mi.parameters, paramNames);

        // Create invoker
        mi.invoker = [func, paramNames](void* obj, const Value& params) -> Value {
            T* self = static_cast<T*>(obj);
            if constexpr (std::is_void_v<R>) {
                detail::invokeWithTuple<decltype([self, func](Args... args) {
                    (self->*func)(std::forward<Args>(args)...);
                }), std::tuple<Args...>>(
                    [self, func](Args... args) { (self->*func)(std::forward<Args>(args)...); },
                    params, paramNames, std::index_sequence_for<Args...>{});
                return Value();
            } else {
                return toValue(detail::invokeWithTuple<decltype([self, func](Args... args) {
                    return (self->*func)(std::forward<Args>(args)...);
                }), std::tuple<Args...>>(
                    [self, func](Args... args) { return (self->*func)(std::forward<Args>(args)...); },
                    params, paramNames, std::index_sequence_for<Args...>{}));
            }
        };

        info_.methods[name] = std::move(mi);
        return *this;
    }

    template<typename R, typename... Args>
    ClassRegistrar& method(const std::string& name, R(T::*func)(Args...) const,
                          const std::string& desc = "",
                          std::vector<std::string> paramNames = {}) {
        MethodInfo mi;
        mi.name = name;
        mi.description = desc;
        mi.returnType = TypeToSchema<R>::name();
        mi.isConst = true;

        buildParams<Args...>(mi.parameters, paramNames);

        mi.invoker = [func, paramNames](void* obj, const Value& params) -> Value {
            const T* self = static_cast<const T*>(obj);
            if constexpr (std::is_void_v<R>) {
                detail::invokeWithTuple<decltype([self, func](Args... args) {
                    (self->*func)(std::forward<Args>(args)...);
                }), std::tuple<Args...>>(
                    [self, func](Args... args) { (self->*func)(std::forward<Args>(args)...); },
                    params, paramNames, std::index_sequence_for<Args...>{});
                return Value();
            } else {
                return toValue(detail::invokeWithTuple<decltype([self, func](Args... args) {
                    return (self->*func)(std::forward<Args>(args)...);
                }), std::tuple<Args...>>(
                    [self, func](Args... args) { return (self->*func)(std::forward<Args>(args)...); },
                    params, paramNames, std::index_sequence_for<Args...>{}));
            }
        };

        info_.methods[name] = std::move(mi);
        return *this;
    }

    template<typename PropType>
    ClassRegistrar& property(const std::string& name,
                            PropType T::*member,
                            const std::string& desc = "") {
        PropertyInfo pi;
        pi.name = name;
        pi.type = TypeToSchema<PropType>::name();
        pi.description = desc;

        pi.getter = [member](void* obj) -> Value {
            return toValue(static_cast<T*>(obj)->*member);
        };

        pi.setter = [member](void* obj, const Value& val) {
            static_cast<T*>(obj)->*member = fromValue<PropType>(val);
        };

        info_.properties[name] = std::move(pi);
        return *this;
    }

    void finalize() {
        TypeRegistry::instance().registerClass(info_.name, std::move(info_));
    }

private:
    template<typename... Args>
    void buildParams(std::vector<ParamSchema>& params, const std::vector<std::string>& names) {
        size_t i = 0;
        ((params.push_back(ParamSchema{
            i < names.size() ? names[i] : "arg" + std::to_string(i),
            TypeToSchema<Args>::name()
        }), ++i), ...);
    }

    ClassInfo info_;
};

/**
 * @brief Builder for registering free function tools
 */
class MCP_API ToolRegistrar {
public:
    explicit ToolRegistrar(const std::string& name) {
        tool_.name = name;
    }

    ToolRegistrar& description(const std::string& desc) {
        tool_.description = desc;
        return *this;
    }

    ToolRegistrar& param(const std::string& name, const std::string& type,
                        const std::string& desc = "", bool required = true) {
        tool_.parameters.push_back(ParamSchema{name, type, desc, required});
        return *this;
    }

    ToolRegistrar& handler(ToolHandler h) {
        tool_.handler = std::move(h);
        return *this;
    }

    ToolRegistrar& category(const std::string& cat) {
        tool_.category = cat;
        return *this;
    }

    void finalize() {
        TypeRegistry::instance().registerTool(std::move(tool_));
    }

private:
    ToolDefinition tool_;
};

// =============================================================================
// Auto-Registration Helper
// =============================================================================

/**
 * @brief RAII helper for automatic registration at static initialization
 */
template<typename F>
class AutoRegister {
public:
    explicit AutoRegister(F&& f) { f(); }
};

} // namespace mcp

// =============================================================================
// Registration Macros
// =============================================================================

/**
 * @brief Begin class registration block
 *
 * Usage:
 *   MCP_CLASS(MyClass)
 *       .description("My class description")
 *       .method("myMethod", &MyClass::myMethod)
 *       .finalize();
 */
#define MCP_CLASS(ClassName) \
    mcp::ClassRegistrar<ClassName>(#ClassName)

/**
 * @brief Register a class with automatic finalization
 */
#define MCP_REGISTER_CLASS(ClassName, ...) \
    static mcp::AutoRegister _mcp_reg_##ClassName([]() { \
        MCP_CLASS(ClassName) __VA_ARGS__ .finalize(); \
    })

/**
 * @brief Register a free function as a tool
 */
#define MCP_REGISTER_TOOL(Name) \
    mcp::ToolRegistrar(Name)

/**
 * @brief Auto-register a tool
 */
#define MCP_TOOL(Name, ...) \
    static mcp::AutoRegister _mcp_tool_##Name([]() { \
        mcp::ToolRegistrar(#Name) __VA_ARGS__ .finalize(); \
    })

/**
 * @brief Register an instance for remote access
 */
#define MCP_REGISTER_INSTANCE(Name, Instance) \
    mcp::TypeRegistry::instance().registerInstance(Name, Instance)

/**
 * @brief Unregister an instance
 */
#define MCP_UNREGISTER_INSTANCE(Name) \
    mcp::TypeRegistry::instance().unregisterInstance(Name)

/**
 * @brief Helper macro for method parameter names
 */
#define MCP_PARAMS(...) std::vector<std::string>{__VA_ARGS__}

#endif // MCP_ENABLED
