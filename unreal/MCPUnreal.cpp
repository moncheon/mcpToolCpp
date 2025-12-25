/**
 * @file MCPUnreal.cpp
 * @brief Unreal Engine MCP Implementation
 */

#include "MCPUnreal.h"

#if MCP_ENABLED && MCP_ENGINE_UNREAL

UMCPServerComponent::UMCPServerComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

void UMCPServerComponent::BeginPlay()
{
    Super::BeginPlay();

    if (bAutoStart)
    {
        StartServer();
    }
}

void UMCPServerComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    StopServer();
    Super::EndPlay(EndPlayReason);
}

void UMCPServerComponent::StartServer()
{
    if (Server && Server->isRunning())
    {
        return;
    }

    mcp::ServerConfig Config;
    Config.name = TCHAR_TO_UTF8(*ServerName);
    Config.port = Port;
    Config.enableTcp = true;
    Config.enableStdio = false;

    Server = MakeUnique<mcp::Server>(Config);

    // Start on background thread
    AsyncTask(ENamedThreads::AnyBackgroundThreadNormalTask, [this]()
    {
        Server->start();
    });

    UE_LOG(LogTemp, Log, TEXT("MCP Server started on port %d"), Port);
}

void UMCPServerComponent::StopServer()
{
    if (Server)
    {
        Server->stop();
        Server.Reset();
        UE_LOG(LogTemp, Log, TEXT("MCP Server stopped"));
    }
}

bool UMCPServerComponent::IsRunning() const
{
    return Server && Server->isRunning();
}

void UMCPServerComponent::RegisterObject(const FString& Name, UObject* Object)
{
    if (!IsValid(Object))
    {
        UE_LOG(LogTemp, Warning, TEXT("MCP: Cannot register invalid object '%s'"), *Name);
        return;
    }

    RegisteredObjects.Add(Name, Object);
    mcp::TypeRegistry::instance().registerInstance(
        TCHAR_TO_UTF8(*Name),
        Object
    );

    UE_LOG(LogTemp, Log, TEXT("MCP: Registered object '%s'"), *Name);
}

void UMCPServerComponent::UnregisterObject(const FString& Name)
{
    if (RegisteredObjects.Remove(Name) > 0)
    {
        mcp::TypeRegistry::instance().unregisterInstance(TCHAR_TO_UTF8(*Name));
        UE_LOG(LogTemp, Log, TEXT("MCP: Unregistered object '%s'"), *Name);
    }
}

#endif // MCP_ENABLED && MCP_ENGINE_UNREAL
