// Fill out your copyright notice in the Description page of Project Settings.

using UnrealBuildTool;

public class Proyecto_Megaboing : ModuleRules
{
	public Proyecto_Megaboing(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
	
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput" });

		// AssetRegistry: el comando MegaGiveWeapon busca los Data Assets de armas por nombre
		PrivateDependencyModuleNames.AddRange(new string[] { "AssetRegistry" });

		// Permite incluir con rutas desde la raíz del módulo (p. ej. "Combat/MegaHealthComponent.h")
		PublicIncludePaths.Add(ModuleDirectory);

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });
		
		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
