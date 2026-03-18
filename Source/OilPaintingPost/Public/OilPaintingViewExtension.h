#pragma once

#include "CoreMinimal.h"
#include "SceneViewExtension.h"

class FOilPaintingViewExtension : public FSceneViewExtensionBase
{
public:
	FOilPaintingViewExtension(const FAutoRegister& AutoRegister);

	// ISceneViewExtension interface
	virtual void SetupViewFamily(FSceneViewFamily& InViewFamily) override;
	virtual void SubscribeToPostProcessingPass(
		EPostProcessingPass Pass,
		const FSceneView& InView,
		FPostProcessingPassDelegateArray& InOutPassCallbacks,
		bool bIsPassEnabled) override;

private:
	FScreenPassTexture AddOilPaintingPass(
		FRDGBuilder& GraphBuilder,
		const FSceneView& View,
		const struct FPostProcessMaterialInputs& Inputs) const;
};

