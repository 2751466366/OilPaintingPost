#include "OilPaintingPostModule.h"
#include "OilPaintingViewExtension.h"

#include "Interfaces/IPluginManager.h"
#include "Misc/CoreDelegates.h"
#include "Modules/ModuleManager.h"
#include "RenderingThread.h"
#include "ShaderCore.h"

IMPLEMENT_MODULE(FOilPaintingPostModule, OilPaintingPost);

void FOilPaintingPostModule::StartupModule()
{
	// Map the plugin shader directory
	const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("OilPaintingPost"));
	if (Plugin.IsValid())
	{
		const FString ShaderDir = Plugin->GetBaseDir() / TEXT("Shaders");
		AddShaderSourceDirectoryMapping(TEXT("/Plugins/OilPaintingPost"), ShaderDir);
	}

	// 延后到 PostEngineInit 再注册视图扩展，确保 GEngine->ViewExtensions 已存在
	PostEngineInitHandle = FCoreDelegates::OnPostEngineInit.AddLambda([this]()
	{
		RegisterViewExtension();
	});
}

void FOilPaintingPostModule::ShutdownModule()
{
	if (PostEngineInitHandle.IsValid())
	{
		FCoreDelegates::OnPostEngineInit.Remove(PostEngineInitHandle);
		PostEngineInitHandle.Reset();
	}
	UnregisterViewExtension();
}

void FOilPaintingPostModule::RegisterViewExtension()
{
	if (!ViewExtension.IsValid())
	{
		ViewExtension = FSceneViewExtensions::NewExtension<FOilPaintingViewExtension>();
	}
}

void FOilPaintingPostModule::UnregisterViewExtension()
{
	ViewExtension.Reset();
}

