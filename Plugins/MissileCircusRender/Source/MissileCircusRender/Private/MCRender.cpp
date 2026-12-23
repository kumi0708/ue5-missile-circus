#include "MCRender.h"

#include <atomic>

#include "Engine/World.h"
#include "Algo/BinarySearch.h"
#include "GlobalShader.h"
#include "PipelineStateCache.h"
#include "RHIStaticStates.h"
#include "SystemTextures.h"
#include "CommonRenderResources.h"
#include "PixelShaderUtils.h"
#include "PostProcess/PostProcessMaterialInputs.h"
#include "RenderGraphUtils.h"
#include "RenderingThread.h"
#include "RHIGPUReadback.h"
#include "SceneRenderTargetParameters.h"
#include "SceneTexturesConfig.h"
#include "SceneView.h"
#include "SceneViewExtension.h"
#include "ScreenPass.h"
#include "ShaderParameterStruct.h"

DECLARE_GPU_STAT_NAMED(MCClouds, TEXT("MC Clouds"));
DECLARE_GPU_STAT_NAMED(MCSmoke, TEXT("MC Smoke"));
DECLARE_GPU_STAT_NAMED(MCComposite, TEXT("MC Composite"));
DECLARE_GPU_STAT_NAMED(MCGlow, TEXT("MC Glow"));

BEGIN_GLOBAL_SHADER_PARAMETER_STRUCT(FMCUniforms, )
	SHADER_PARAMETER(FVector3f, CameraPos)
	SHADER_PARAMETER(float, Time)
	SHADER_PARAMETER(FVector3f, CloudWind)
	SHADER_PARAMETER(uint32, FrameIndex)
	SHADER_PARAMETER(float, CloudBase)
	SHADER_PARAMETER(float, CloudTop)
	SHADER_PARAMETER(float, CloudCover)
	SHADER_PARAMETER(float, CloudDensity)
	SHADER_PARAMETER_ARRAY(FVector4f, Towers, [4])
	SHADER_PARAMETER_ARRAY(FVector4f, LightPos, [8])
	SHADER_PARAMETER_ARRAY(FVector4f, LightColor, [8])
	SHADER_PARAMETER_ARRAY(FVector4f, ShockPos, [4])
	SHADER_PARAMETER_ARRAY(FVector4f, ShockParam, [4])
	SHADER_PARAMETER(FVector3f, ShadowCenter)
	SHADER_PARAMETER(float, ShadowExtent)
	SHADER_PARAMETER(FVector3f, ShadowX)
	SHADER_PARAMETER(float, ShadowDepth)
	SHADER_PARAMETER(FVector3f, ShadowY)
	SHADER_PARAMETER(float, CirrusAmount)
	SHADER_PARAMETER(FVector3f, InfCenter)
	SHADER_PARAMETER(float, InfRadius)
	SHADER_PARAMETER(float, InfMorph)
	SHADER_PARAMETER(float, InfReveal)
	SHADER_PARAMETER(float, InfCollapse)
	SHADER_PARAMETER(float, InfGain)
	SHADER_PARAMETER(FVector3f, CelTop)
	SHADER_PARAMETER(float, Cel)
	SHADER_PARAMETER(FVector3f, CelMid)
	SHADER_PARAMETER(float, StarAmount)
	SHADER_PARAMETER(FVector3f, CelHaze)
	SHADER_PARAMETER(float, FireGain)
	SHADER_PARAMETER(FVector3f, CelSea)
	SHADER_PARAMETER(float, PaperWhite)
	SHADER_PARAMETER(float, LayerClouds)
	SHADER_PARAMETER(float, LayerSea)
	SHADER_PARAMETER(float, LayerOutline)
	SHADER_PARAMETER(float, CloudShadows)
	SHADER_PARAMETER(int32, DebugMode)
END_GLOBAL_SHADER_PARAMETER_STRUCT()
IMPLEMENT_GLOBAL_SHADER_PARAMETER_STRUCT(FMCUniforms, "MC");

namespace MC
{
constexpr int32 SortBins = 8192, ArgCount = 16;

BEGIN_SHADER_PARAMETER_STRUCT(FCommon, )
	SHADER_PARAMETER_STRUCT_REF(FViewUniformShaderParameters, View)
	SHADER_PARAMETER_STRUCT_REF(FMCUniforms, MC)
	SHADER_PARAMETER_RDG_TEXTURE(Texture3D, MCNoiseTex)
	SHADER_PARAMETER_RDG_TEXTURE(Texture3D, MCDetailTex)
	SHADER_PARAMETER_RDG_TEXTURE(Texture2D, MCWeatherTex)
	SHADER_PARAMETER_SAMPLER(SamplerState, MCWrap)
	SHADER_PARAMETER_SAMPLER(SamplerState, MCClamp)
END_SHADER_PARAMETER_STRUCT()

class FShaderBase : public FGlobalShader
{
public:
	FShaderBase() {}
	FShaderBase(const ShaderMetaType::CompiledShaderInitializerType& I) : FGlobalShader(I) {}
	static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& P) { return IsFeatureLevelSupported(P.Platform, ERHIFeatureLevel::SM5); }
};


struct FNoiseCS : public FShaderBase
{
	BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
		SHADER_PARAMETER(int32, Size)
		SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture3D<float4>, OutVolume)
		SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture2D<float4>, OutWeather)
	END_SHADER_PARAMETER_STRUCT()
};
BEGIN_SHADER_PARAMETER_STRUCT(FCloudParams, )
	SHADER_PARAMETER_STRUCT_INCLUDE(FCommon, C)
	SHADER_PARAMETER(FMatrix44f, PrevRelToClip)
	SHADER_PARAMETER(FVector3f, CameraDelta)
	SHADER_PARAMETER(float, HistoryWeight)
	SHADER_PARAMETER(int32, MaxSteps)
	SHADER_PARAMETER(int32, LightSteps)
	SHADER_PARAMETER(FVector4f, ViewRect)
	SHADER_PARAMETER(FVector4f, OutSize)
	SHADER_PARAMETER_RDG_TEXTURE(Texture2D, SceneDepthTex)
	SHADER_PARAMETER_RDG_TEXTURE(Texture2D, HistoryColor)
	SHADER_PARAMETER_RDG_TEXTURE(Texture2D, HistoryDepth)
	SHADER_PARAMETER_RDG_TEXTURE(Texture2D, CurColor)
	SHADER_PARAMETER_RDG_TEXTURE(Texture2D, CurDepth)
	SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture2D<float4>, OutColor)
	SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture2D<float>, OutDepth)
	SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture3D<float4>, OutFroxel)
END_SHADER_PARAMETER_STRUCT()

BEGIN_SHADER_PARAMETER_STRUCT(FSmokeParams, )
	SHADER_PARAMETER_STRUCT_INCLUDE(FCommon, C)
	SHADER_PARAMETER(uint32, First)
	SHADER_PARAMETER(uint32, Count)
	SHADER_PARAMETER(uint32, MaxDraw)
	SHADER_PARAMETER(float, KeepFar)
	SHADER_PARAMETER(FVector4f, ViewSize)
	SHADER_PARAMETER(FVector4f, ViewRect)
	SHADER_PARAMETER(FVector3f, CamRight)
	SHADER_PARAMETER(FVector3f, CamUp)
	SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<FPuff>, Puffs)
	SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<FPuffDraw>, Draws)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<FPuffDraw>, OutDraws)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<uint>, OutKeys)
	SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<uint>, Keys)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<uint>, Bins)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWStructuredBuffer<uint>, Sorted)
	SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<uint>, SortedIn)
	SHADER_PARAMETER_RDG_BUFFER_UAV(RWBuffer<uint>, Args)
	SHADER_PARAMETER_RDG_TEXTURE(Texture3D, CloudFroxel)
	SHADER_PARAMETER_RDG_TEXTURE(Texture2D, ShadowA)
	SHADER_PARAMETER_RDG_TEXTURE(Texture2D, ShadowB)
	SHADER_PARAMETER_RDG_TEXTURE(Texture2D, SceneDepthTex)
END_SHADER_PARAMETER_STRUCT()
BEGIN_SHADER_PARAMETER_STRUCT(FSmokeDrawParams, )
	SHADER_PARAMETER_STRUCT_INCLUDE(FSmokeParams, S)
	RDG_BUFFER_ACCESS(IndirectArgs, ERHIAccess::IndirectArgs)
	RENDER_TARGET_BINDING_SLOTS()
END_SHADER_PARAMETER_STRUCT()

BEGIN_SHADER_PARAMETER_STRUCT(FGlowParams, )
	SHADER_PARAMETER_STRUCT_INCLUDE(FCommon, C)
	SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<FGlow>, Glows)
	SHADER_PARAMETER(uint32, GlowFirst)
	SHADER_PARAMETER(uint32, GlowMode)
	SHADER_PARAMETER(FVector3f, GlowOffset)
	SHADER_PARAMETER(uint32, SegPerCurve)
	SHADER_PARAMETER(uint32, CurveCount)
	SHADER_PARAMETER(FVector4f, ViewRect)
	SHADER_PARAMETER_RDG_TEXTURE(Texture2D, SceneDepthTex)
	SHADER_PARAMETER_RDG_TEXTURE(Texture2D, SmokeColor)
	SHADER_PARAMETER_RDG_TEXTURE(Texture2D, SmokeMeta)
	SHADER_PARAMETER_RDG_TEXTURE(Texture3D, CloudFroxel)
	RENDER_TARGET_BINDING_SLOTS()
END_SHADER_PARAMETER_STRUCT()

BEGIN_SHADER_PARAMETER_STRUCT(FCompositeParams, )
	SHADER_PARAMETER_STRUCT_INCLUDE(FCommon, C)
	SHADER_PARAMETER_STRUCT_INCLUDE(FSceneTextureShaderParameters, SceneTextures)
	SHADER_PARAMETER(FVector4f, ViewRect)
	SHADER_PARAMETER(FVector4f, SmokeSize)
	SHADER_PARAMETER_RDG_TEXTURE(Texture2D, SceneColorTex)
	SHADER_PARAMETER_RDG_TEXTURE(Texture2D, SceneDepthTex)
	SHADER_PARAMETER_RDG_TEXTURE(Texture2D, CloudColor)
	SHADER_PARAMETER_RDG_TEXTURE(Texture2D, SmokeColor)
	SHADER_PARAMETER_RDG_TEXTURE(Texture2D, SmokeMeta)
	SHADER_PARAMETER_RDG_TEXTURE(Texture2D, SmokeDepth)
	SHADER_PARAMETER_RDG_TEXTURE(Texture3D, CloudFroxel)
	SHADER_PARAMETER_RDG_TEXTURE(Texture2D, LensIn)
	SHADER_PARAMETER(FVector4f, LensUv)
	SHADER_PARAMETER(FVector4f, LensOutRect)
	SHADER_PARAMETER(float, LensAmount)
	RENDER_TARGET_BINDING_SLOTS()
END_SHADER_PARAMETER_STRUCT()

#define MC_SHADER(Name, Params) class Name : public FShaderBase { public: using FParameters = Params; DECLARE_GLOBAL_SHADER(Name); SHADER_USE_PARAMETER_STRUCT(Name, FShaderBase); }
MC_SHADER(FNoiseBaseCS, FNoiseCS::FParameters);
MC_SHADER(FNoiseDetailCS, FNoiseCS::FParameters);
MC_SHADER(FNoiseWeatherCS, FNoiseCS::FParameters);
MC_SHADER(FCloudMarchCS, FCloudParams);
MC_SHADER(FCloudTemporalCS, FCloudParams);
MC_SHADER(FCloudFroxelCS, FCloudParams);
MC_SHADER(FSmokeCullCS, FSmokeParams);
MC_SHADER(FSmokeArgsCS, FSmokeParams);
MC_SHADER(FSmokeScanCS, FSmokeParams);
MC_SHADER(FSmokeScatterCS, FSmokeParams);
MC_SHADER(FSmokeShadowVS, FSmokeDrawParams);
MC_SHADER(FSmokeShadowPS, FSmokeDrawParams);
MC_SHADER(FSmokeVS, FSmokeDrawParams);
MC_SHADER(FSmokePS, FSmokeDrawParams);
MC_SHADER(FSmokeCelPS, FSmokeDrawParams);
MC_SHADER(FGlowVS, FGlowParams);
MC_SHADER(FGlowPS, FGlowParams);
MC_SHADER(FCompositePS, FCompositeParams);
MC_SHADER(FLensPS, FCompositeParams);

IMPLEMENT_GLOBAL_SHADER(FNoiseBaseCS, "/MissileCircus/MCNoise.usf", "BaseCS", SF_Compute);
IMPLEMENT_GLOBAL_SHADER(FNoiseDetailCS, "/MissileCircus/MCNoise.usf", "DetailCS", SF_Compute);
IMPLEMENT_GLOBAL_SHADER(FNoiseWeatherCS, "/MissileCircus/MCNoise.usf", "WeatherCS", SF_Compute);
IMPLEMENT_GLOBAL_SHADER(FCloudMarchCS, "/MissileCircus/MCClouds.usf", "MarchCS", SF_Compute);
IMPLEMENT_GLOBAL_SHADER(FCloudTemporalCS, "/MissileCircus/MCClouds.usf", "TemporalCS", SF_Compute);
IMPLEMENT_GLOBAL_SHADER(FCloudFroxelCS, "/MissileCircus/MCClouds.usf", "FroxelCS", SF_Compute);
IMPLEMENT_GLOBAL_SHADER(FSmokeCullCS, "/MissileCircus/MCSmoke.usf", "CullCS", SF_Compute);
IMPLEMENT_GLOBAL_SHADER(FSmokeArgsCS, "/MissileCircus/MCSmoke.usf", "ArgsCS", SF_Compute);
IMPLEMENT_GLOBAL_SHADER(FSmokeScanCS, "/MissileCircus/MCSmoke.usf", "ScanCS", SF_Compute);
IMPLEMENT_GLOBAL_SHADER(FSmokeScatterCS, "/MissileCircus/MCSmoke.usf", "ScatterCS", SF_Compute);
IMPLEMENT_GLOBAL_SHADER(FSmokeShadowVS, "/MissileCircus/MCSmoke.usf", "ShadowVS", SF_Vertex);
IMPLEMENT_GLOBAL_SHADER(FSmokeShadowPS, "/MissileCircus/MCSmoke.usf", "ShadowPS", SF_Pixel);
IMPLEMENT_GLOBAL_SHADER(FSmokeVS, "/MissileCircus/MCSmoke.usf", "SmokeVS", SF_Vertex);
IMPLEMENT_GLOBAL_SHADER(FSmokePS, "/MissileCircus/MCSmoke.usf", "SmokePS", SF_Pixel);
IMPLEMENT_GLOBAL_SHADER(FSmokeCelPS, "/MissileCircus/MCSmoke.usf", "CelPS", SF_Pixel);
IMPLEMENT_GLOBAL_SHADER(FGlowVS, "/MissileCircus/MCGlow.usf", "GlowVS", SF_Vertex);
IMPLEMENT_GLOBAL_SHADER(FGlowPS, "/MissileCircus/MCGlow.usf", "GlowPS", SF_Pixel);
IMPLEMENT_GLOBAL_SHADER(FCompositePS, "/MissileCircus/MCComposite.usf", "MainPS", SF_Pixel);
IMPLEMENT_GLOBAL_SHADER(FLensPS, "/MissileCircus/MCComposite.usf", "LensPS", SF_Pixel);

template <typename TShader, typename TParams>
void Compute(FRDGBuilder& G, FRDGEventName&& Name, const FSceneView& View, TParams Values, FIntVector Groups)
{
	TShaderMapRef<TShader> Shader(GetGlobalShaderMap(View.GetFeatureLevel()));
	TParams* P = G.AllocParameters<TParams>(); *P = Values;
	ClearUnusedGraphResources(Shader, P);
	FComputeShaderUtils::AddPass(G, MoveTemp(Name), Shader, P, Groups);
}

/** Vertex-less draw. ArgsOffset < 0 draws Instances directly. */
template <typename TVS, typename TPS, typename TParams>
void Draw(FRDGBuilder& G, FRDGEventName&& Name, const FSceneView& View, TParams Values, FIntRect Rect, FRHIBlendState* Blend, FRHIDepthStencilState* Depth, uint32 Instances, FRDGBufferRef Indirect = nullptr, uint32 ArgsOffset = 0)
{
	FGlobalShaderMap* Map = GetGlobalShaderMap(View.GetFeatureLevel());
	TShaderMapRef<TVS> VS(Map); TShaderMapRef<TPS> PS(Map);
	TParams* P = G.AllocParameters<TParams>(); *P = Values;
	ClearUnusedGraphResources(VS, PS, P);
	G.AddPass(MoveTemp(Name), P, ERDGPassFlags::Raster, [=](FRHICommandList& R)
	{
		FGraphicsPipelineStateInitializer Pso;
		R.ApplyCachedRenderTargets(Pso);
		Pso.BlendState = Blend; Pso.DepthStencilState = Depth;
		Pso.RasterizerState = TStaticRasterizerState<FM_Solid, CM_None>::GetRHI();
		Pso.PrimitiveType = PT_TriangleList;
		Pso.BoundShaderState.VertexDeclarationRHI = GEmptyVertexDeclaration.VertexDeclarationRHI;
		Pso.BoundShaderState.VertexShaderRHI = VS.GetVertexShader();
		Pso.BoundShaderState.PixelShaderRHI = PS.GetPixelShader();
		SetGraphicsPipelineState(R, Pso, 0);
		R.SetViewport(Rect.Min.X, Rect.Min.Y, 0, Rect.Max.X, Rect.Max.Y, 1);
		SetShaderParameters(R, VS, VS.GetVertexShader(), *P);
		SetShaderParameters(R, PS, PS.GetPixelShader(), *P);
		if (Indirect) { Indirect->MarkResourceAsUsed(); R.DrawPrimitiveIndirect(Indirect->GetRHI(), ArgsOffset); }
		else { R.DrawPrimitive(0, 2, Instances); }
	});
}

struct FViewSizes { FIntRect Rect; FIntPoint Cloud, Smoke; };

class FExtension final : public FWorldSceneViewExtension
{
public:
	FExtension(const FAutoRegister& A, UWorld* W) : FWorldSceneViewExtension(A, W) {}

	virtual void SubscribeToPostProcessingPass(EPostProcessingPass Pass, const FSceneView& View, FPostProcessingPassDelegateArray& Out, bool bEnabled) override
	{
		if (!bHasFrame || !View.bIsViewInfo || View.bIsSceneCapture) return;
		if (Pass == EPostProcessingPass::BeforeDOF) Out.Add(FPostProcessingPassDelegate::CreateRaw(this, &FExtension::Render));
		if (Pass == EPostProcessingPass::MotionBlur && FMath::Abs(Frame.Fisheye) > 0.001f) Out.Add(FPostProcessingPassDelegate::CreateRaw(this, &FExtension::Lens));
	}

	FScreenPassTexture Render(FRDGBuilder& G, const FSceneView& View, const FPostProcessMaterialInputs& In);
	FScreenPassTexture Lens(FRDGBuilder& G, const FSceneView& View, const FPostProcessMaterialInputs& In);
	void EnsureResources(FRDGBuilder& G, const FSceneView& View);

	FMCFrame Frame; bool bHasFrame = false;
	TSharedPtr<const FMCStaticData, ESPMode::ThreadSafe> Data; bool bUpload = false;

	TRefCountPtr<IPooledRenderTarget> Noise, Detail, Weather, HistColor, HistDepth;
	TRefCountPtr<FRDGPooledBuffer> PuffBuf, TrailBuf, SparkBuf;
	FMatrix44f PrevRelToClip = FMatrix44f::Identity; FVector PrevCamera = FVector::ZeroVector;
	uint32 FrameIndex = 0, HistAge = 0; bool bPendingCut = true;
	TUniquePtr<FRHIGPUBufferReadback> Readback; bool bReadbackPending = false;
};

FCriticalSection GStatLock; FMCStats GStats; std::atomic<bool> GReady{ false };
TSharedPtr<FExtension, ESPMode::ThreadSafe> GExt;

/** First element whose Birth is >= T. */
template <typename T> int32 Lower(const TArray<T>& A, float Time) { return Algo::LowerBoundBy(A, Time, [](const T& X) { return X.Birth; }); }

void FExtension::EnsureResources(FRDGBuilder& G, const FSceneView& View)
{
	if (!Noise)
	{
		auto Make = [&](auto Tag, const TCHAR* Name, int32 Size, bool bVolume, TRefCountPtr<IPooledRenderTarget>& Out)
		{
			using TShader = decltype(Tag);
			constexpr ETextureCreateFlags Flags = TexCreate_ShaderResource | TexCreate_UAV;
			FRDGTextureRef T = G.CreateTexture(bVolume ? FRDGTextureDesc::Create3D(FIntVector(Size), PF_B8G8R8A8, FClearValueBinding::None, Flags)
				: FRDGTextureDesc::Create2D(FIntPoint(Size), PF_FloatRGBA, FClearValueBinding::None, Flags), Name);
			FNoiseCS::FParameters P; P.Size = Size;
			if (bVolume) P.OutVolume = G.CreateUAV(T); else P.OutWeather = G.CreateUAV(T);
			Compute<TShader>(G, RDG_EVENT_NAME("MC Generate %s", Name), View, P, bVolume ? FIntVector(Size / 4) : FIntVector(Size / 8, Size / 8, 1));
			Out = G.ConvertToExternalTexture(T);
		};
		Make(FNoiseBaseCS(), TEXT("MC.Noise"), 128, true, Noise);
		Make(FNoiseDetailCS(), TEXT("MC.Detail"), 64, true, Detail);
		Make(FNoiseWeatherCS(), TEXT("MC.Weather"), 512, false, Weather);
	}
	if (bUpload && Data)
	{
		auto Up = [&](const auto& A, const TCHAR* Name) { return G.ConvertToExternalBuffer(CreateStructuredBuffer(G, Name, A, ERDGInitialDataFlags::NoCopy)); };
		PuffBuf = Up(Data->Puffs, TEXT("MC.Puffs")); TrailBuf = Up(Data->Trails, TEXT("MC.Trails")); SparkBuf = Up(Data->Sparks, TEXT("MC.Sparks"));
		bUpload = false;
	}
}

FScreenPassTexture FExtension::Render(FRDGBuilder& G, const FSceneView& View, const FPostProcessMaterialInputs& In)
{
	const FScreenPassTexture Color = FScreenPassTexture::CopyFromSlice(G, In.GetInput(EPostProcessMaterialInput::SceneColor));
	if (!Data) return Color;
	EnsureResources(G, View);

	const FMCFrame& F = Frame; const FMCQuality& Q = F.Quality;
	const FIntRect Rect = Color.ViewRect; const FIntPoint Size = Rect.Size();
	FRDGTextureRef Depth = In.SceneTextures.SceneTextures->GetParameters()->SceneDepthTexture;
	FRDGTextureRef Black2D = GSystemTextures.GetBlackDummy(G), Black3D = GSystemTextures.GetVolumetricBlackDummy(G);
	const FVector Cam = View.ViewMatrices.GetViewOrigin() * 0.01;
	const FVector4f VRect(Rect.Min.X, Rect.Min.Y, Size.X, Size.Y);

	// --- constants
	FMCUniforms U{};
	U.CameraPos = FVector3f(Cam); U.Time = float(F.Time); U.CloudWind = F.CloudWind; U.FrameIndex = FrameIndex;
	U.CloudBase = F.CloudBase; U.CloudTop = F.CloudTop; U.CloudCover = F.CloudCover; U.CloudDensity = F.CloudDensity;
	for (int32 i = 0; i < 4; i++) { U.Towers[i] = F.Towers[i]; const FVector S = FVector(F.ShockPos[i]) - Cam; U.ShockPos[i] = FVector4f(FVector3f(S), F.ShockPos[i].W); U.ShockParam[i] = F.ShockParam[i]; }
	for (int32 i = 0; i < 8; i++) { U.LightPos[i] = FVector4f(FVector3f(FVector(F.LightPos[i]) - Cam), 0); U.LightColor[i] = F.LightColor[i]; }
	const FVector Sun = F.SunDirection.GetSafeNormal();
	const FVector SX = FVector::CrossProduct(Sun, FVector::UpVector).GetSafeNormal(), SY = FVector::CrossProduct(SX, Sun);
	{
		// Snap the light box to whole texels, otherwise smoke shadows crawl while it follows the camera.
		const double Texel = 2.0 * F.ShadowExtent / 1024; const FVector C = F.ShadowCenter;
		const FVector Snapped = SX * (FMath::RoundToDouble((C | SX) / Texel) * Texel) + SY * (FMath::RoundToDouble((C | SY) / Texel) * Texel) + Sun * (C | Sun);
		U.ShadowCenter = FVector3f(Snapped - Cam);
	}
	U.ShadowExtent = F.ShadowExtent; U.ShadowDepth = F.ShadowDepth; U.ShadowX = FVector3f(SX); U.ShadowY = FVector3f(SY);
	U.CirrusAmount = F.Cirrus; U.InfCenter = FVector3f(F.InfCenter - Cam); U.InfRadius = F.InfRadius; U.InfMorph = F.InfMorph; U.InfReveal = F.InfReveal; U.InfCollapse = F.InfCollapse; U.InfGain = F.InfGain;
	U.CelTop = F.CelTop; U.CelMid = F.CelMid; U.CelHaze = F.CelHaze; U.CelSea = F.CelSea; U.Cel = F.bCel ? 1 : 0;
	U.StarAmount = F.Stars; U.FireGain = F.FireGain; U.PaperWhite = F.PaperWhite;
	U.LayerClouds = F.bClouds; U.LayerSea = F.bSea; U.LayerOutline = F.bOutline; U.CloudShadows = Q.bCloudShadows && F.bClouds; U.DebugMode = F.DebugMode;

	FCommon C;
	C.View = View.ViewUniformBuffer;
	C.MC = TUniformBufferRef<FMCUniforms>::CreateUniformBufferImmediate(U, UniformBuffer_SingleFrame);
	C.MCNoiseTex = G.RegisterExternalTexture(Noise); C.MCDetailTex = G.RegisterExternalTexture(Detail); C.MCWeatherTex = G.RegisterExternalTexture(Weather);
	C.MCWrap = TStaticSamplerState<SF_Trilinear, AM_Wrap, AM_Wrap, AM_Wrap>::GetRHI(); C.MCClamp = TStaticSamplerState<SF_Bilinear, AM_Clamp, AM_Clamp, AM_Clamp>::GetRHI();

	auto Scaled = [&](float S) { return FIntPoint(FMath::Max(16, FMath::CeilToInt(Size.X * S)), FMath::Max(16, FMath::CeilToInt(Size.Y * S))); };
	auto SizeVec = [](FIntPoint S) { return FVector4f(S.X, S.Y, 1.f / S.X, 1.f / S.Y); };
	const FIntPoint CloudSize = Scaled(Q.CloudScale), SmokeSize = Scaled(F.bCel ? 1.f : Q.SmokeScale);

	// --- clouds
	FRDGTextureRef CloudOut, Froxel;
	{
		RDG_EVENT_SCOPE_STAT(G, MCClouds, "MC Clouds");
		auto Tex = [&](EPixelFormat Fmt, const TCHAR* N) { return G.CreateTexture(FRDGTextureDesc::Create2D(CloudSize, Fmt, FClearValueBinding::None, TexCreate_ShaderResource | TexCreate_UAV), N); };
		FRDGTextureRef Cur = Tex(PF_FloatRGBA, TEXT("MC.CloudCur")), CurD = Tex(PF_R32_FLOAT, TEXT("MC.CloudCurDepth"));
		CloudOut = Tex(PF_FloatRGBA, TEXT("MC.Cloud")); FRDGTextureRef OutD = Tex(PF_R32_FLOAT, TEXT("MC.CloudDepth"));
		Froxel = G.CreateTexture(FRDGTextureDesc::Create3D(FIntVector(160, 90, 48), PF_FloatRGBA, FClearValueBinding::None, TexCreate_ShaderResource | TexCreate_UAV), TEXT("MC.Froxel"));

		if (F.bCut) bPendingCut = true;
		const bool bHist = HistColor && HistColor->GetDesc().Extent == CloudSize && !bPendingCut;
		HistAge = bHist ? FMath::Min(HistAge + 1, 64u) : 0; bPendingCut = false;

		FCloudParams P{};
		P.C = C; P.MaxSteps = Q.CloudSteps; P.LightSteps = Q.CloudLightSteps; P.ViewRect = VRect; P.OutSize = SizeVec(CloudSize); P.SceneDepthTex = Depth;
		P.PrevRelToClip = PrevRelToClip; P.CameraDelta = FVector3f(Cam - PrevCamera);
		P.HistoryWeight = bHist ? FMath::Min(0.92f, 1.f - 1.f / (HistAge + 1)) : 0;
		P.HistoryColor = bHist ? G.RegisterExternalTexture(HistColor) : Black2D; P.HistoryDepth = bHist ? G.RegisterExternalTexture(HistDepth) : Black2D;
		const FIntVector Groups = FComputeShaderUtils::GetGroupCount(CloudSize, 8);
		P.OutColor = G.CreateUAV(Cur); P.OutDepth = G.CreateUAV(CurD);
		Compute<FCloudMarchCS>(G, RDG_EVENT_NAME("March %dx%d", CloudSize.X, CloudSize.Y), View, P, Groups);
		P.CurColor = Cur; P.CurDepth = CurD; P.OutColor = G.CreateUAV(CloudOut); P.OutDepth = G.CreateUAV(OutD);
		Compute<FCloudTemporalCS>(G, RDG_EVENT_NAME("Temporal"), View, P, Groups);
		P.OutFroxel = G.CreateUAV(Froxel);
		Compute<FCloudFroxelCS>(G, RDG_EVENT_NAME("Froxel"), View, P, FIntVector(40, 23, 1));
		G.QueueTextureExtraction(CloudOut, &HistColor); G.QueueTextureExtraction(OutD, &HistDepth);
		PrevRelToClip = FMatrix44f(View.ViewMatrices.GetTranslatedViewProjectionMatrix()); PrevCamera = Cam;
		// The shader works in metres, the engine matrix in centimetres; the shader multiplies by 100 before using it.
	}

	// --- smoke
	FRDGTextureRef SmokeColor = Black2D, SmokeMeta = Black2D, SmokeDepth = Black2D;
	const float T = float(F.Time);
	FMCStats Now; Now.Internal = Size; Now.Smoke = SmokeSize; Now.Cloud = CloudSize;
	if (F.bSmoke && Data->Puffs.Num())
	{
		RDG_EVENT_SCOPE_STAT(G, MCSmoke, "MC Smoke");
		int32 A = Lower(Data->Puffs, T - Data->MaxPuffLife), B = Lower(Data->Puffs, T);
		if (B - A > Q.MaxAlive) { Now.Dropped += B - A - Q.MaxAlive; A = B - Q.MaxAlive; }     // oldest, already faint puffs go first
		const uint32 Count = FMath::Max(B - A, 0); Now.Evaluated = Count;
		const uint32 MaxDraw = Q.MaxPuffs;
		FRDGBufferRef DrawBuf = G.CreateBuffer(FRDGBufferDesc::CreateStructuredDesc(64, MaxDraw), TEXT("MC.PuffDraw"));
		FRDGBufferRef Keys = G.CreateBuffer(FRDGBufferDesc::CreateStructuredDesc(4, MaxDraw), TEXT("MC.Keys"));
		FRDGBufferRef Sorted = G.CreateBuffer(FRDGBufferDesc::CreateStructuredDesc(4, MaxDraw), TEXT("MC.Sorted"));
		FRDGBufferRef Bins = G.CreateBuffer(FRDGBufferDesc::CreateStructuredDesc(4, SortBins), TEXT("MC.Bins"));
		FRDGBufferDesc ArgDesc = FRDGBufferDesc::CreateIndirectDesc(4, ArgCount); ArgDesc.Usage |= BUF_SourceCopy;
		FRDGBufferRef Args = G.CreateBuffer(ArgDesc, TEXT("MC.Args"));
		FRDGBufferUAVRef ArgsU = G.CreateUAV(Args, PF_R32_UINT), BinsU = G.CreateUAV(Bins);
		AddClearUAVPass(G, ArgsU, 0u); AddClearUAVPass(G, BinsU, 0u);

		const FIntPoint ShadowSize(1024, 1024);
		auto ShadowTex = [&](const TCHAR* N) { return G.CreateTexture(FRDGTextureDesc::Create2D(ShadowSize, PF_FloatRGBA, FClearValueBinding::Transparent, TexCreate_ShaderResource | TexCreate_RenderTargetable), N); };
		FRDGTextureRef SA = ShadowTex(TEXT("MC.ShadowA")), SB = ShadowTex(TEXT("MC.ShadowB"));

		FSmokeParams P{};
		P.C = C; P.First = A; P.Count = Count; P.MaxDraw = MaxDraw; P.KeepFar = Q.KeepFar; P.ViewSize = SizeVec(SmokeSize); P.ViewRect = VRect;
		P.CamRight = FVector3f(View.GetViewRight()); P.CamUp = FVector3f(View.GetViewUp());
		P.CloudFroxel = Froxel; P.SceneDepthTex = Depth;
		P.Puffs = G.CreateSRV(G.RegisterExternalBuffer(PuffBuf)); P.Args = ArgsU;
		P.OutDraws = G.CreateUAV(DrawBuf); P.OutKeys = G.CreateUAV(Keys); P.Bins = BinsU;
		if (!Count) { AddClearUAVPass(G, P.OutKeys, 0u); AddClearUAVPass(G, P.OutDraws, 0u); }     // quiet moments have no smoke, but the sort still reads its inputs
		if (Count) Compute<FSmokeCullCS>(G, RDG_EVENT_NAME("Cull %d", Count), View, P, FComputeShaderUtils::GetGroupCount(Count, 64));
		Compute<FSmokeArgsCS>(G, RDG_EVENT_NAME("Args"), View, P, FIntVector(1));
		Compute<FSmokeScanCS>(G, RDG_EVENT_NAME("DepthSort.Scan"), View, P, FIntVector(1));
		P.Keys = G.CreateSRV(Keys); P.Sorted = G.CreateUAV(Sorted);
		{
			TShaderMapRef<FSmokeScatterCS> S(GetGlobalShaderMap(View.GetFeatureLevel()));
			Compute<FSmokeScatterCS>(G, RDG_EVENT_NAME("DepthSort.Scatter"), View, P, FComputeShaderUtils::GetGroupCount(FMath::Min(Count, MaxDraw) + 1, 64));
		}
		P.Draws = G.CreateSRV(DrawBuf); P.SortedIn = G.CreateSRV(Sorted); 
		FSmokeDrawParams D{}; D.S = P; D.IndirectArgs = Args;
		FRHIBlendState* Add2 = TStaticBlendState<CW_RGBA, BO_Add, BF_One, BF_One, BO_Add, BF_One, BF_One, CW_RGBA, BO_Add, BF_One, BF_One, BO_Add, BF_One, BF_One>::GetRHI();
		D.RenderTargets[0] = FRenderTargetBinding(SA, ERenderTargetLoadAction::EClear); D.RenderTargets[1] = FRenderTargetBinding(SB, ERenderTargetLoadAction::EClear);
		Draw<FSmokeShadowVS, FSmokeShadowPS>(G, RDG_EVENT_NAME("OpacityShadow"), View, D, FIntRect(FIntPoint::ZeroValue, ShadowSize), Add2, TStaticDepthStencilState<false, CF_Always>::GetRHI(), 0, Args, 16);
		D.S.ShadowA = SA; D.S.ShadowB = SB;

		SmokeColor = G.CreateTexture(FRDGTextureDesc::Create2D(SmokeSize, PF_FloatRGBA, FClearValueBinding::Transparent, TexCreate_ShaderResource | TexCreate_RenderTargetable), TEXT("MC.SmokeColor"));
		D.RenderTargets[0] = FRenderTargetBinding(SmokeColor, ERenderTargetLoadAction::EClear);
		const FIntRect SRect(FIntPoint::ZeroValue, SmokeSize);
		if (F.bCel)
		{
			SmokeDepth = G.CreateTexture(FRDGTextureDesc::Create2D(SmokeSize, PF_DepthStencil, FClearValueBinding::DepthFar, TexCreate_ShaderResource | TexCreate_DepthStencilTargetable), TEXT("MC.SmokeDepth"));
			D.RenderTargets[1] = FRenderTargetBinding();
			D.RenderTargets.DepthStencil = FDepthStencilBinding(SmokeDepth, ERenderTargetLoadAction::EClear, FExclusiveDepthStencil::DepthWrite_StencilNop);
			Draw<FSmokeVS, FSmokeCelPS>(G, RDG_EVENT_NAME("CelSpheres"), View, D, SRect, TStaticBlendState<>::GetRHI(), TStaticDepthStencilState<true, CF_DepthNearOrEqual>::GetRHI(), 0, Args, 0);
		}
		else
		{
			SmokeMeta = G.CreateTexture(FRDGTextureDesc::Create2D(SmokeSize, PF_FloatRGBA, FClearValueBinding::Transparent, TexCreate_ShaderResource | TexCreate_RenderTargetable), TEXT("MC.SmokeMeta"));
			D.RenderTargets[1] = FRenderTargetBinding(SmokeMeta, ERenderTargetLoadAction::EClear);
			FRHIBlendState* Over = TStaticBlendState<CW_RGBA, BO_Add, BF_One, BF_InverseSourceAlpha, BO_Add, BF_One, BF_InverseSourceAlpha, CW_RGBA, BO_Add, BF_One, BF_InverseSourceAlpha, BO_Add, BF_One, BF_InverseSourceAlpha>::GetRHI();
			Draw<FSmokeVS, FSmokePS>(G, RDG_EVENT_NAME("Sprites"), View, D, SRect, Over, TStaticDepthStencilState<false, CF_Always>::GetRHI(), 0, Args, 0);
		}

		// Counters come back a few frames late and never stall the pipeline.
		if (!Readback) Readback = MakeUnique<FRHIGPUBufferReadback>(TEXT("MC.Stats"));
		if (bReadbackPending && Readback->IsReady())
		{
			if (const uint32* V = static_cast<const uint32*>(Readback->Lock(ArgCount * 4))) { FScopeLock L(&GStatLock); GStats.Alive = V[12]; GStats.Drawn = V[1]; GStats.Dropped = V[14]; }
			Readback->Unlock(); bReadbackPending = false;
		}
		if (!bReadbackPending && FrameIndex % 8 == 0) { AddEnqueueCopyPass(G, Readback.Get(), Args, ArgCount * 4); bReadbackPending = true; }
	}
	{ FScopeLock L(&GStatLock); GStats.Evaluated = Now.Evaluated; GStats.Internal = Now.Internal; GStats.Smoke = Now.Smoke; GStats.Cloud = Now.Cloud; }

	// --- composite
	FRDGTextureDesc OutDesc = Color.Texture->Desc; OutDesc.Flags = TexCreate_ShaderResource | TexCreate_RenderTargetable | TexCreate_UAV; OutDesc.Format = PF_FloatRGBA; OutDesc.ClearValue = FClearValueBinding::Black;
	FRDGTextureRef Out = G.CreateTexture(OutDesc, TEXT("MC.SceneColor"));
	{
		RDG_EVENT_SCOPE_STAT(G, MCComposite, "MC Composite");
		FCompositeParams* P = G.AllocParameters<FCompositeParams>();
		P->C = C; P->SceneTextures = In.SceneTextures; P->ViewRect = VRect; P->SmokeSize = SizeVec(SmokeSize);
		P->SceneColorTex = Color.Texture; P->SceneDepthTex = Depth; P->CloudColor = CloudOut; P->CloudFroxel = Froxel;
		P->SmokeColor = SmokeColor; P->SmokeMeta = SmokeMeta; P->SmokeDepth = SmokeDepth; P->LensIn = Black2D;
		P->RenderTargets[0] = FRenderTargetBinding(Out, ERenderTargetLoadAction::ENoAction);
		TShaderMapRef<FCompositePS> PS(GetGlobalShaderMap(View.GetFeatureLevel()));
		ClearUnusedGraphResources(PS, P);
		FPixelShaderUtils::AddFullscreenPass(G, GetGlobalShaderMap(View.GetFeatureLevel()), RDG_EVENT_NAME("Composite"), PS, P, Rect);
	}

	// --- light
	if (F.bGlow)
	{
		RDG_EVENT_SCOPE_STAT(G, MCGlow, "MC Glow");
		FGlowParams P{};
		P.C = C; P.ViewRect = VRect; P.SceneDepthTex = Depth; P.SmokeColor = SmokeColor; P.SmokeMeta = SmokeMeta; P.CloudFroxel = Froxel; P.SegPerCurve = Q.InfinitySegments; P.CurveCount = Q.InfinityCurves;
		P.RenderTargets[0] = FRenderTargetBinding(Out, ERenderTargetLoadAction::ELoad);
		FRHIBlendState* Add = TStaticBlendState<CW_RGB, BO_Add, BF_One, BF_One>::GetRHI(); FRHIDepthStencilState* NoZ = TStaticDepthStencilState<false, CF_Always>::GetRHI();
		auto Lines = [&](FRDGEventName&& Name, FRDGBufferSRVRef Buf, uint32 Mode, int32 First, int32 Num, const FVector& Offset)
		{
			if (Num <= 0) return;
			P.Glows = Buf; P.GlowMode = Mode; P.GlowFirst = First; P.GlowOffset = FVector3f(Offset);
			Draw<FGlowVS, FGlowPS>(G, MoveTemp(Name), View, P, Rect, Add, NoZ, Num);
		};
		int32 A = Lower(Data->Trails, T - Data->MaxTrailLife), B = Lower(Data->Trails, T);
		Lines(RDG_EVENT_NAME("Trails %d", B - A), G.CreateSRV(G.RegisterExternalBuffer(TrailBuf)), 0, A, B - A, -Cam);
		A = Lower(Data->Sparks, T - Data->MaxSparkLife); B = Lower(Data->Sparks, T);
		Lines(RDG_EVENT_NAME("Sparks %d", B - A), G.CreateSRV(G.RegisterExternalBuffer(SparkBuf)), 1, A, B - A, -Cam);
		FRDGBufferSRVRef FlareSrv = G.CreateSRV(CreateStructuredBuffer(G, TEXT("MC.Flares"), F.Flares));
		Lines(RDG_EVENT_NAME("Flares %d", F.Flares.Num()), FlareSrv, 2, 0, F.Flares.Num(), F.FlareOrigin - Cam);
		if (F.InfReveal > 0 && F.InfGain > 0) Lines(RDG_EVENT_NAME("Infinity"), FlareSrv, 3, 0, Q.InfinityCurves * Q.InfinitySegments, FVector::ZeroVector);
	}
	FrameIndex++;
	GReady = true;
	return FScreenPassTexture(Out, Rect);
}

FScreenPassTexture FExtension::Lens(FRDGBuilder& G, const FSceneView& View, const FPostProcessMaterialInputs& In)
{
	const FScreenPassTexture Src = FScreenPassTexture::CopyFromSlice(G, In.GetInput(EPostProcessMaterialInput::SceneColor));
	FScreenPassRenderTarget Dst = In.OverrideOutput.IsValid() ? In.OverrideOutput : FScreenPassRenderTarget::CreateFromInput(G, Src, ERenderTargetLoadAction::ENoAction, TEXT("MC.Lens"));
	const FVector2f E(Src.Texture->Desc.Extent.X, Src.Texture->Desc.Extent.Y); const FIntRect R = Src.ViewRect;
	FCompositeParams* P = G.AllocParameters<FCompositeParams>();
	P->C.MCClamp = TStaticSamplerState<SF_Bilinear, AM_Clamp, AM_Clamp, AM_Clamp>::GetRHI();
	P->LensIn = Src.Texture; P->LensUv = FVector4f(R.Min.X / E.X, R.Min.Y / E.Y, R.Width() / E.X, R.Height() / E.Y);
	P->LensOutRect = FVector4f(Dst.ViewRect.Min.X, Dst.ViewRect.Min.Y, Dst.ViewRect.Width(), Dst.ViewRect.Height()); P->LensAmount = Frame.Fisheye;
	P->RenderTargets[0] = Dst.GetRenderTargetBinding();
	TShaderMapRef<FLensPS> PS(GetGlobalShaderMap(View.GetFeatureLevel()));
	ClearUnusedGraphResources(PS, P);
	FPixelShaderUtils::AddFullscreenPass(G, GetGlobalShaderMap(View.GetFeatureLevel()), RDG_EVENT_NAME("MC Fisheye"), PS, P, Dst.ViewRect);
	return MoveTemp(Dst);
}
} // namespace MC

void FMCRenderer::Start(UWorld* World)
{
	Stop(); MC::GExt = FSceneViewExtensions::NewExtension<MC::FExtension>(World);
	// The engine-wide start-up precompile is off (see Config/Windows/WindowsEngine.ini). Only the compute pipelines this film uses are prepared, on worker threads.
	ENQUEUE_RENDER_COMMAND(MCPrecache)([](FRHICommandListImmediate&)
	{
		auto Prepare = [](FRHIComputeShader* S) { if (S) { FPSOPrecacheRequestParams P; P.PrecachePriority = EPSOPrecachePriority::Highest; PipelineStateCache::PrecacheComputePipelineState(FComputePipelineStateInitializer(S), P); } };
		FGlobalShaderMap* M = GetGlobalShaderMap(GMaxRHIFeatureLevel); using namespace MC;
		Prepare(TShaderMapRef<FNoiseBaseCS>(M).GetComputeShader()); Prepare(TShaderMapRef<FNoiseDetailCS>(M).GetComputeShader()); Prepare(TShaderMapRef<FNoiseWeatherCS>(M).GetComputeShader());
		Prepare(TShaderMapRef<FCloudMarchCS>(M).GetComputeShader()); Prepare(TShaderMapRef<FCloudTemporalCS>(M).GetComputeShader()); Prepare(TShaderMapRef<FCloudFroxelCS>(M).GetComputeShader());
		Prepare(TShaderMapRef<FSmokeCullCS>(M).GetComputeShader()); Prepare(TShaderMapRef<FSmokeArgsCS>(M).GetComputeShader()); Prepare(TShaderMapRef<FSmokeScanCS>(M).GetComputeShader()); Prepare(TShaderMapRef<FSmokeScatterCS>(M).GetComputeShader());
	});
}
void FMCRenderer::Stop()
{
	if (!MC::GExt) return;
	FlushRenderingCommands();       // pooled resources and the readback must be released on the render thread
	ENQUEUE_RENDER_COMMAND(MCStop)([E = MoveTemp(MC::GExt)](FRHICommandListImmediate&) mutable { E.Reset(); });
	MC::GExt.Reset(); FlushRenderingCommands(); MC::GReady = false;
}
void FMCRenderer::SetStatic(TSharedPtr<const FMCStaticData, ESPMode::ThreadSafe> Data)
{
	if (!MC::GExt) return;
	ENQUEUE_RENDER_COMMAND(MCStatic)([E = MC::GExt, Data](FRHICommandListImmediate&) { E->Data = Data; E->bUpload = true; });
}
void FMCRenderer::SetFrame(FMCFrame&& Frame)
{
	if (!MC::GExt) return;
	ENQUEUE_RENDER_COMMAND(MCFrame)([E = MC::GExt, F = MoveTemp(Frame)](FRHICommandListImmediate&) mutable
	{
		if (F.bCut) E->bPendingCut = true;
		E->Frame = MoveTemp(F); E->bHasFrame = true;
	});
}
FMCStats FMCRenderer::GetStats() { FScopeLock L(&MC::GStatLock); return MC::GStats; }
bool FMCRenderer::IsReady() { return MC::GReady; }
