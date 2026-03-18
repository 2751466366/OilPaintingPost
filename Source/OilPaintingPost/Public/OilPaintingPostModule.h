#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"

class FOilPaintingPostModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

private:
	void RegisterViewExtension();
	void UnregisterViewExtension();

private:
	FDelegateHandle PostEngineInitHandle;
	TSharedPtr<class FOilPaintingViewExtension, ESPMode::ThreadSafe> ViewExtension;
};

