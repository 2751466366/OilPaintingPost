#include "OilPaintingViewExtension.h"

#include "GlobalShader.h"
#include "HAL/IConsoleManager.h"
#include "PostProcess/PostProcessMaterialInputs.h"
#include "RendererInterface.h"
#include "SceneRenderTargetParameters.h"
#include "SceneView.h"
#include "SceneViewExtension.h"
#include "ScreenPass.h"
#include "ShaderParameterStruct.h"

// 开关：0=直通, 1=开启
static TAutoConsoleVariable<int32> CVarOilPaintingPostEnable(
	TEXT("r.OilPaintingPost.Enable"),
	1,
	TEXT("0=关闭油画后处理(直通), 1=开启。"),
	ECVF_RenderThreadSafe);

// 阶段 1 算法参数（可通过控制台实时调整）
static TAutoConsoleVariable<float> CVarOilPaintingPostStrength(
	TEXT("r.OilPaintingPost.Strength"),
	0.8f,
	TEXT("整体混合强度 [0,1]，0=原图，1=完全油画。"),
	ECVF_RenderThreadSafe);

static TAutoConsoleVariable<float> CVarOilPaintingPostBlurRadius(
	TEXT("r.OilPaintingPost.BlurRadius"),
	5.0f,
	TEXT("双边滤波半径（像素，1=3x3，2=5x5，3=7x7）。"),
	ECVF_RenderThreadSafe);

static TAutoConsoleVariable<float> CVarOilPaintingPostNoiseStrength(
	TEXT("r.OilPaintingPost.NoiseStrength"),
	0.1f,
	TEXT("噪声强度 [0,1]，0=无噪声。"),
	ECVF_RenderThreadSafe);

// --- Global Shader: OilPainting Pass-Through PS ---
class FOilPaintingPS : public FGlobalShader
{
public:
	DECLARE_GLOBAL_SHADER(FOilPaintingPS);
	SHADER_USE_PARAMETER_STRUCT(FOilPaintingPS, FGlobalShader);

	BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
		SHADER_PARAMETER_RDG_TEXTURE(Texture2D, SceneColorTexture)
		SHADER_PARAMETER_SAMPLER(SamplerState, SceneColorSampler)
		SHADER_PARAMETER_STRUCT_INCLUDE(FSceneTextureShaderParameters, SceneTextures)
		SHADER_PARAMETER(float, OilStrength)
		SHADER_PARAMETER(float, BlurRadius)
		SHADER_PARAMETER(float, NoiseStrength)
		SHADER_PARAMETER(FVector2f, InvScreenSize)
		RENDER_TARGET_BINDING_SLOTS()
	END_SHADER_PARAMETER_STRUCT()

	static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
	{
		return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5);
	}
};

IMPLEMENT_GLOBAL_SHADER(FOilPaintingPS, "/Plugins/OilPaintingPost/OilPainting.usf", "MainPS", SF_Pixel);

// --- View Extension ---
FOilPaintingViewExtension::FOilPaintingViewExtension(const FAutoRegister& AutoRegister)
	: FSceneViewExtensionBase(AutoRegister)
{
}

void FOilPaintingViewExtension::SetupViewFamily(FSceneViewFamily& InViewFamily)
{
	// Always active for now; can add flags or world filtering later.
}

void FOilPaintingViewExtension::SubscribeToPostProcessingPass(
	EPostProcessingPass Pass,
	const FSceneView& InView,
	FPostProcessingPassDelegateArray& InOutPassCallbacks,
	bool bIsPassEnabled)
{
	if (!bIsPassEnabled)
	{
		return;
	}

	// 只订阅 Tonemap (After)：在引擎 Tonemap 之后执行，保证拿到的是已做色阶/ LDR 的 SceneColor，
	// 这样编辑器视口和 PIE 游戏视口走同一逻辑，避免 ReplacingTonemapper 在 PIE 路径无效或输入格式不一致导致黑屏
	if (Pass == EPostProcessingPass::Tonemap)
	{
		InOutPassCallbacks.Add(FPostProcessingPassDelegate::CreateLambda(
			[this](FRDGBuilder& GraphBuilder, const FSceneView& View, const FPostProcessMaterialInputs& Inputs)
			{
				return AddOilPaintingPass(GraphBuilder, View, Inputs);
			}));
	}
}

FScreenPassTexture FOilPaintingViewExtension::AddOilPaintingPass(
	FRDGBuilder& GraphBuilder,
	const FSceneView& View,
	const FPostProcessMaterialInputs& Inputs) const
{
	const bool bEnable = CVarOilPaintingPostEnable.GetValueOnRenderThread() != 0;

	FScreenPassTextureSlice SceneColorSlice = Inputs.GetInput(EPostProcessMaterialInput::SceneColor);
	if (!SceneColorSlice.IsValid())
	{
		return FScreenPassTexture();
	}

	// 关闭时直通，便于确认黑屏是否由本 Pass 导致
	if (!bEnable)
	{
		return Inputs.ReturnUntouchedSceneColorForPostProcessing(GraphBuilder);
	}

	FScreenPassTexture SceneColor = FScreenPassTexture::CopyFromSlice(GraphBuilder, SceneColorSlice);
	if (!SceneColor.IsValid())
	{
		return FScreenPassTexture();
	}

	// 优先使用引擎提供的 OverrideOutput（PIE 下常为最终呈现的 RT），避免自建 RT 未参与呈现导致黑屏
	FScreenPassRenderTarget Output;
	if (Inputs.OverrideOutput.IsValid())
	{
		Output = Inputs.OverrideOutput;
	}
	else
	{
		Output = FScreenPassRenderTarget::CreateFromInput(
			GraphBuilder,
			SceneColor,
			ERenderTargetLoadAction::ENoAction,
			TEXT("OilPainting"));
	}

	const FScreenPassTextureViewport InputViewport(SceneColor);
	const FScreenPassTextureViewport OutputViewport(Output);

	FOilPaintingPS::FParameters* PassParameters = GraphBuilder.AllocParameters<FOilPaintingPS::FParameters>();
	PassParameters->SceneColorTexture = SceneColor.Texture;
	PassParameters->SceneColorSampler = TStaticSamplerState<SF_Bilinear, AM_Clamp, AM_Clamp, AM_Clamp>::GetRHI();
	PassParameters->SceneTextures = Inputs.SceneTextures;
	// Shader 参数：从 CVar 读取并计算屏幕尺寸
	const FIntPoint ViewSize = SceneColor.ViewRect.Size();
	const FVector2f InvScreenSize(
		ViewSize.X > 0 ? 1.0f / static_cast<float>(ViewSize.X) : 0.0f,
		ViewSize.Y > 0 ? 1.0f / static_cast<float>(ViewSize.Y) : 0.0f);

	PassParameters->OilStrength   = FMath::Clamp(CVarOilPaintingPostStrength.GetValueOnRenderThread(), 0.0f, 1.0f);
	PassParameters->BlurRadius    = CVarOilPaintingPostBlurRadius.GetValueOnRenderThread();
	PassParameters->NoiseStrength = FMath::Clamp(CVarOilPaintingPostNoiseStrength.GetValueOnRenderThread(), 0.0f, 1.0f);
	PassParameters->InvScreenSize = InvScreenSize;
	PassParameters->RenderTargets[0] = Output.GetRenderTargetBinding();

	const FGlobalShaderMap* ShaderMap = GetGlobalShaderMap(View.FeatureLevel);
	TShaderMapRef<FScreenPassVS> VertexShader(ShaderMap);
	TShaderMapRef<FOilPaintingPS> PixelShader(ShaderMap);

	AddDrawScreenPass(
		GraphBuilder,
		RDG_EVENT_NAME("OilPainting"),
		FScreenPassViewInfo(View),
		OutputViewport,
		InputViewport,
		VertexShader,
		PixelShader,
		PassParameters);

	// 显式沿用 ViewRect，与链上一致
	return FScreenPassTexture(Output.Texture, Output.ViewRect);
}

