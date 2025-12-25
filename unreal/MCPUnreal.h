/**
 * @file MCPUnreal.h
 * @brief Unreal Engine Integration for MCP
 *
 * Provides UObject-compatible wrappers and macros for MCP functionality.
 * Use this header when integrating MCP with Unreal Engine projects.
 *
 * Features:
 * - UMCP_CLASS: Macro to register UObject-derived classes
 * - UMCP_FUNCTION: Macro to expose UFUNCTIONs
 * - FMCPValue: Unreal-friendly wrapper for mcp::Value
 * - UMCPServer: UObject wrapper for mcp::Server
 */

#pragma once

#include "mcp/Config.h"

#if MCP_ENABLED && MCP_ENGINE_UNREAL

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Async/Async.h"
#include "mcp/MCP.h"

// =============================================================================
// Unreal Value Wrapper
// =============================================================================

/**
 * @brief Unreal-compatible wrapper for MCP Value
 */
USTRUCT(BlueprintType)
struct MCPUNREAL_API FMCPValue
{
    GENERATED_BODY()

    FMCPValue() = default;

    FMCPValue(const mcp::Value& InValue) : Value(InValue) {}

    mcp::Value Value;

    // Conversion helpers
    static FMCPValue FromBool(bool InValue) { return FMCPValue(mcp::Value(InValue)); }
    static FMCPValue FromInt(int32 InValue) { return FMCPValue(mcp::Value(static_cast<int64_t>(InValue))); }
    static FMCPValue FromFloat(float InValue) { return FMCPValue(mcp::Value(static_cast<double>(InValue))); }
    static FMCPValue FromString(const FString& InValue) { return FMCPValue(mcp::Value(TCHAR_TO_UTF8(*InValue))); }

    bool GetBool() const { return Value.getBool(); }
    int32 GetInt() const { return static_cast<int32>(Value.getInt()); }
    float GetFloat() const { return static_cast<float>(Value.getDouble()); }
    FString GetString() const { return UTF8_TO_TCHAR(Value.getString().c_str()); }
};

// =============================================================================
// Unreal MCP Server Component
// =============================================================================

/**
 * @brief Actor Component for MCP Server
 */
UCLASS(ClassGroup=(MCP), meta=(BlueprintSpawnableComponent))
class MCPUNREAL_API UMCPServerComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UMCPServerComponent();

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    UFUNCTION(BlueprintCallable, Category = "MCP")
    void StartServer();

    UFUNCTION(BlueprintCallable, Category = "MCP")
    void StopServer();

    UFUNCTION(BlueprintCallable, Category = "MCP")
    bool IsRunning() const;

    UFUNCTION(BlueprintCallable, Category = "MCP")
    void RegisterObject(const FString& Name, UObject* Object);

    UFUNCTION(BlueprintCallable, Category = "MCP")
    void UnregisterObject(const FString& Name);

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MCP")
    int32 Port = MCP_DEFAULT_PORT;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MCP")
    bool bAutoStart = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MCP")
    FString ServerName = TEXT("Unreal MCP Server");

private:
    TUniquePtr<mcp::Server> Server;
    TMap<FString, UObject*> RegisteredObjects;
};

// =============================================================================
// UObject Method Wrapper
// =============================================================================

namespace mcp {
namespace unreal {

/**
 * @brief Helper to register UObject methods
 */
template<typename T>
class UObjectRegistrar {
    static_assert(std::is_base_of_v<UObject, T>, "T must derive from UObject");

public:
    explicit UObjectRegistrar(const FString& ClassName) {
        ClassInfo.name = TCHAR_TO_UTF8(*ClassName);
        ClassInfo.typeIndex = std::type_index(typeid(T));
    }

    template<typename R, typename... Args>
    UObjectRegistrar& Method(const FString& Name, R(T::*Func)(Args...),
                            const FString& Description = TEXT("")) {
        mcp::MethodInfo mi;
        mi.name = TCHAR_TO_UTF8(*Name);
        mi.description = TCHAR_TO_UTF8(*Description);
        mi.returnType = mcp::TypeToSchema<R>::name();

        // Create invoker that works with UObject
        mi.invoker = [Func](void* obj, const mcp::Value& params) -> mcp::Value {
            T* self = static_cast<T*>(obj);
            if (!IsValid(self)) {
                throw std::runtime_error("Invalid UObject");
            }

            // TODO: Extract and invoke with proper argument handling
            if constexpr (std::is_void_v<R>) {
                (self->*Func)();
                return mcp::Value();
            } else {
                return mcp::toValue((self->*Func)());
            }
        };

        ClassInfo.methods[mi.name] = std::move(mi);
        return *this;
    }

    void Finalize() {
        mcp::TypeRegistry::instance().registerClass(ClassInfo.name, std::move(ClassInfo));
    }

private:
    mcp::ClassInfo ClassInfo;
};

/**
 * @brief Register a UObject instance for MCP access
 */
template<typename T>
void RegisterUObject(const FString& Name, T* Object) {
    static_assert(std::is_base_of_v<UObject, T>, "T must derive from UObject");
    if (IsValid(Object)) {
        mcp::TypeRegistry::instance().registerInstance(TCHAR_TO_UTF8(*Name), Object);
    }
}

/**
 * @brief Unregister a UObject instance
 */
inline void UnregisterUObject(const FString& Name) {
    mcp::TypeRegistry::instance().unregisterInstance(TCHAR_TO_UTF8(*Name));
}

} // namespace unreal
} // namespace mcp

// =============================================================================
// Unreal MCP Macros
// =============================================================================

/**
 * @brief Register a UObject-derived class for MCP
 *
 * Usage:
 *   UMCP_CLASS(UMyClass)
 *       .Method("DoSomething", &UMyClass::DoSomething, "Does something")
 *       .Finalize();
 */
#define UMCP_CLASS(ClassName) \
    mcp::unreal::UObjectRegistrar<ClassName>(TEXT(#ClassName))

/**
 * @brief Register a UObject class with auto-finalization
 */
#define UMCP_REGISTER_CLASS(ClassName, ...) \
    static struct FMCPReg_##ClassName { \
        FMCPReg_##ClassName() { \
            UMCP_CLASS(ClassName) __VA_ARGS__ .Finalize(); \
        } \
    } GMCPReg_##ClassName;

/**
 * @brief Register a UFUNCTION for MCP exposure
 *
 * Usage in class declaration:
 *   UFUNCTION(BlueprintCallable, meta=(MCP="true"))
 *   void MyFunction();
 */
#define UMCP_FUNCTION(...)

/**
 * @brief Register a UObject instance for MCP access
 */
#define UMCP_REGISTER_INSTANCE(Name, Object) \
    mcp::unreal::RegisterUObject(TEXT(Name), Object)

/**
 * @brief Unregister a UObject instance
 */
#define UMCP_UNREGISTER_INSTANCE(Name) \
    mcp::unreal::UnregisterUObject(TEXT(Name))

#endif // MCP_ENABLED && MCP_ENGINE_UNREAL

// =============================================================================
// Stub Macros for Non-Unreal or Disabled MCP
// =============================================================================

#if !MCP_ENABLED || !MCP_ENGINE_UNREAL
    #define UMCP_CLASS(...)
    #define UMCP_REGISTER_CLASS(...)
    #define UMCP_FUNCTION(...)
    #define UMCP_REGISTER_INSTANCE(...)
    #define UMCP_UNREGISTER_INSTANCE(...)
#endif
