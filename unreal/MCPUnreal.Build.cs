// Copyright (c) 2024. All rights reserved.

using UnrealBuildTool;
using System.IO;

public class MCPUnreal : ModuleRules
{
    public MCPUnreal(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;

        // Include paths
        PublicIncludePaths.AddRange(new string[] {
            Path.Combine(ModuleDirectory, "../include")
        });

        PrivateIncludePaths.AddRange(new string[] {
            Path.Combine(ModuleDirectory, "../src")
        });

        // Dependencies
        PublicDependencyModuleNames.AddRange(new string[] {
            "Core",
            "CoreUObject",
            "Engine"
        });

        PrivateDependencyModuleNames.AddRange(new string[] {
            "Sockets",
            "Networking"
        });

        // Define MCP enabled
        PublicDefinitions.Add("WITH_UNREAL_ENGINE=1");

        // Optionally disable MCP for specific platforms
        if (Target.Platform == UnrealTargetPlatform.Android)
        {
            // Can disable MCP on Android if needed:
            // PublicDefinitions.Add("MCP_FORCE_DISABLED_ANDROID=1");
        }

        // Platform-specific settings
        if (Target.Platform == UnrealTargetPlatform.Win64)
        {
            PublicSystemLibraries.Add("Ws2_32.lib");
        }

        // C++ standard
        CppStandard = CppStandardVersion.Cpp17;
    }
}
