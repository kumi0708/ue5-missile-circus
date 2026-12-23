#include "Commandlets/MissileCircusGenerateCommandlet.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Factories/WorldFactory.h"
#include "Geometry/MCCraft.h"
#include "MaterialDomain.h"
#include "MaterialEditingLibrary.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionCameraVectorWS.h"
#include "Materials/MaterialExpressionPixelNormalWS.h"
#include "Materials/MaterialExpressionLocalPosition.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionTransform.h"
#include "Materials/MaterialExpressionVertexColor.h"
#include "Materials/MaterialExpressionVertexNormalWS.h"
#include "Misc/PackageName.h"
#include "ShaderCompiler.h"
#include "StaticMeshAttributes.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"

DEFINE_LOG_CATEGORY_STATIC(LogMCGenerate, Log, All);
#define MC_ROOT TEXT("/Game/MissileCircus/Generated/")

namespace
{
int32 GErrors = 0;
void Fail(const FString& Text) { GErrors++; UE_LOG(LogMCGenerate, Error, TEXT("%s"), *Text); }

template <typename T> T* Asset(const FString& Path)
{
	const FString Name = FPackageName::GetShortName(Path); UPackage* P = CreatePackage(*(MC_ROOT + Path)); P->FullyLoad();
	T* A = FindObject<T>(P, *Name); if (!A) { A = NewObject<T>(P, *Name, RF_Public | RF_Standalone); FAssetRegistryModule::AssetCreated(A); }
	return A;
}
void Save(UObject* A, bool bMap = false)
{
	UPackage* P = A->GetOutermost(); P->MarkPackageDirty(); FSavePackageArgs Args; Args.TopLevelFlags = RF_Public | RF_Standalone;
	const FString File = FPackageName::LongPackageNameToFilename(P->GetName(), bMap ? FPackageName::GetMapPackageExtension() : FPackageName::GetAssetPackageExtension());
	if (UPackage::SavePackage(P, A, *File, Args)) { UE_LOG(LogMCGenerate, Display, TEXT("saved %s"), *P->GetName()); } else Fail(TEXT("cannot save ") + P->GetName());
}

/** Lets a material be read as a few HLSL snippets with named inputs. */
struct FMat
{
	UMaterial* M;
	explicit FMat(const TCHAR* Name) : M(Asset<UMaterial>(FString(TEXT("Materials/")) + Name)) { UMaterialEditingLibrary::DeleteAllMaterialExpressions(M); }
	template <typename T> T* E() { return CastChecked<T>(UMaterialEditingLibrary::CreateMaterialExpression(M, T::StaticClass())); }
	UMaterialExpression* Scalar(const TCHAR* N, float V) { auto* P = E<UMaterialExpressionScalarParameter>(); P->ParameterName = N; P->DefaultValue = V; return P; }
	UMaterialExpression* UV(int32 I) { auto* P = E<UMaterialExpressionTextureCoordinate>(); P->CoordinateIndex = I; return P; }
	UMaterialExpression* NormalLocal() { auto* T = E<UMaterialExpressionTransform>(); T->Input.Connect(0, E<UMaterialExpressionVertexNormalWS>()); T->TransformSourceType = TRANSFORMSOURCE_World; T->TransformType = TRANSFORM_Local; return T; }
	struct FIn { const TCHAR* N; UMaterialExpression* X; };
	struct FOut { const TCHAR* N; ECustomMaterialOutputType T; EMaterialProperty P; };
	/** Main return value goes to Main, extra outputs to their own properties. */
	void Code(const TCHAR* Hlsl, ECustomMaterialOutputType Type, EMaterialProperty Main, std::initializer_list<FIn> In, std::initializer_list<FOut> Out = {})
	{
		auto* C = E<UMaterialExpressionCustom>(); C->Code = Hlsl; C->OutputType = Type; C->IncludeFilePaths = { TEXT("/MissileCircus/MCHull.ush") }; C->Inputs.Reset();
		for (const FIn& I : In) { FCustomInput& S = C->Inputs.AddDefaulted_GetRef(); S.InputName = I.N; S.Input.Connect(0, I.X); }
		for (const FOut& O : Out) { FCustomOutput& S = C->AdditionalOutputs.AddDefaulted_GetRef(); S.OutputName = O.N; S.OutputType = O.T; }
		C->RebuildOutputs(); Link(C, TEXT(""), Main); for (const FOut& O : Out) Link(C, O.N, O.P);
	}
	void Link(UMaterialExpression* X, const FString& Out, EMaterialProperty P) { if (!UMaterialEditingLibrary::ConnectMaterialProperty(X, Out, P)) Fail(FString::Printf(TEXT("%s: cannot connect property %d"), *M->GetName(), int32(P))); }
	void Const(float V, EMaterialProperty P) { Link(Scalar(*FString::Printf(TEXT("Const%d"), int32(P)), V), TEXT(""), P); }
	void Finish() { for (const FString& T : UMaterialEditingLibrary::RecompileMaterial(M)) Fail(M->GetName() + TEXT(": ") + T); Save(M); }
};

void BuildMaterials()
{
	{
		FMat A(TEXT("M_Hull")); A.M->SetShadingModel(MSM_ClearCoat); A.M->bUsedWithInstancedStaticMeshes = true;
		A.Code(TEXT("float3 B, N; float Me, Ro, Co; MCHull(P * 0.01, UV0, UV1, C.rgb, Livery, NL, length(fwidth(P)) * 0.01, B, Me, Ro, N, Co); M = Me; R = Ro; Nrm = normalize(N + float3(0, 0, 1)); AO = C.g; Coat = Co; CoatR = 0.06 + Ro * 0.25; return B * lerp(0.55, 1.0, C.g);"), CMOT_Float3, MP_BaseColor,
			{ { TEXT("P"), A.E<UMaterialExpressionLocalPosition>() }, { TEXT("UV0"), A.UV(0) }, { TEXT("UV1"), A.UV(1) }, { TEXT("C"), A.E<UMaterialExpressionVertexColor>() }, { TEXT("Livery"), A.Scalar(TEXT("Livery"), 0) }, { TEXT("NL"), A.NormalLocal() } },
			{ { TEXT("M"), CMOT_Float1, MP_Metallic }, { TEXT("R"), CMOT_Float1, MP_Roughness }, { TEXT("Nrm"), CMOT_Float3, MP_Normal }, { TEXT("AO"), CMOT_Float1, MP_AmbientOcclusion }, { TEXT("Coat"), CMOT_Float1, MP_CustomData0 }, { TEXT("CoatR"), CMOT_Float1, MP_CustomData1 } });
		A.Finish();
	}
	{
		FMat A(TEXT("M_Mech")); A.M->bUsedWithInstancedStaticMeshes = true; A.M->TwoSided = true;
		A.Code(TEXT("float3 B; float Me, Ro; MCMech(P * 0.01, UV0, UV1, C.rgb, Livery, B, Me, Ro); M = Me; R = Ro; AO = C.g; int part = int(C.r * 8 + 0.5); float h = part == 4 ? saturate(1.2 - UV1.x * 0.6) * (1 - C.g) : 0; Em = float3(1, 0.30, 0.07) * h * h * Thrust * Thrust * 5; return B * lerp(0.35, 1.0, C.g);"), CMOT_Float3, MP_BaseColor,
			{ { TEXT("P"), A.E<UMaterialExpressionLocalPosition>() }, { TEXT("UV0"), A.UV(0) }, { TEXT("UV1"), A.UV(1) }, { TEXT("C"), A.E<UMaterialExpressionVertexColor>() }, { TEXT("Livery"), A.Scalar(TEXT("Livery"), 0) }, { TEXT("Thrust"), A.Scalar(TEXT("Thrust"), .6f) } },
			{ { TEXT("M"), CMOT_Float1, MP_Metallic }, { TEXT("R"), CMOT_Float1, MP_Roughness }, { TEXT("AO"), CMOT_Float1, MP_AmbientOcclusion }, { TEXT("Em"), CMOT_Float3, MP_EmissiveColor } });
		A.Finish();
	}
	{
		FMat A(TEXT("M_Glow")); A.M->SetShadingModel(MSM_Unlit); A.M->bUsedWithInstancedStaticMeshes = true; A.M->TwoSided = true;
		A.Code(TEXT("return MCGlowColor(P * 0.01, UV1, Thrust, T);"), CMOT_Float3, MP_EmissiveColor, { { TEXT("P"), A.E<UMaterialExpressionLocalPosition>() }, { TEXT("UV1"), A.UV(1) }, { TEXT("Thrust"), A.Scalar(TEXT("Thrust"), .6f) }, { TEXT("T"), A.Scalar(TEXT("DemoTime"), 0) } });
		A.Finish();
	}
	{
		// Drawn after the sky, sea and smoke composite, so the view through the canopy is complete.
		FMat A(TEXT("M_Glass")); A.M->BlendMode = BLEND_Translucent; A.M->TranslucencyLightingMode = TLM_SurfacePerPixelLighting; A.M->TranslucencyPass = MTP_AfterDOF; A.M->bUsedWithInstancedStaticMeshes = true; A.M->TwoSided = false;
		A.Code(TEXT("float ndv = saturate(abs(dot(N, V))); float F = 0.04 + 0.96 * pow(1 - ndv, 5); float3 r = reflect(-V, N); float n = MCVal(P.xz * 0.02) * 0.02; R = 0.035 + n;"
			" float3 sky = lerp(float3(1.9, 1.7, 1.5), float3(0.30, 0.62, 1.25), sqrt(saturate(r.z))); sky = lerp(float3(0.35, 0.50, 0.60), sky, smoothstep(-0.12, 0.06, r.z)); O = saturate(0.20 + F * 0.9); Em = sky * saturate(F * 1.6 + 0.035) / max(O, 0.2); return float3(0.030, 0.022, 0.012);"),
			CMOT_Float3, MP_BaseColor, { { TEXT("P"), A.E<UMaterialExpressionLocalPosition>() }, { TEXT("N"), A.E<UMaterialExpressionPixelNormalWS>() }, { TEXT("V"), A.E<UMaterialExpressionCameraVectorWS>() } },
			{ { TEXT("R"), CMOT_Float1, MP_Roughness }, { TEXT("O"), CMOT_Float1, MP_Opacity }, { TEXT("Em"), CMOT_Float3, MP_EmissiveColor } });
		A.Const(1, MP_Specular); A.Const(.35f, MP_Metallic); A.Finish();
	}
}

void ToDescription(const FMCMesh& M, FMeshDescription& D)
{
	FStaticMeshAttributes A(D); A.Register(); auto Pos = A.GetVertexPositions(); auto N = A.GetVertexInstanceNormals(), T = A.GetVertexInstanceTangents(); auto Sg = A.GetVertexInstanceBinormalSigns(); auto Col = A.GetVertexInstanceColors(); auto UV = A.GetVertexInstanceUVs(); UV.SetNumChannels(2);
	D.ReserveNewVertices(M.V.Num()); D.ReserveNewVertexInstances(M.V.Num()); D.ReserveNewTriangles(M.Triangles());
	FPolygonGroupID G[int32(EMCSlot::Num)]; static const TCHAR* Slots[] = { TEXT("Hull"), TEXT("Mech"), TEXT("Glass"), TEXT("Glow") };
	for (int32 i = 0; i < int32(EMCSlot::Num); i++) { G[i] = D.CreatePolygonGroup(); A.GetPolygonGroupMaterialSlotNames()[G[i]] = Slots[i]; }
	TArray<FVertexInstanceID> Inst; Inst.Reserve(M.V.Num());
	for (const FMCMesh::FVert& X : M.V)
	{
		const FVertexID V = D.CreateVertex(); Pos[V] = X.P * 100.f; const FVertexInstanceID I = D.CreateVertexInstance(V); Inst.Add(I);
		N[I] = X.N; T[I] = X.T; Sg[I] = 1.f; Col[I] = FVector4f(X.Mask, 1); UV.Set(I, 0, X.UV0); UV.Set(I, 1, X.UV1);
	}
	for (int32 t = 0; t < M.Triangles(); t++) D.CreateTriangle(G[M.Slot[t]], { Inst[M.I[t * 3]], Inst[M.I[t * 3 + 1]], Inst[M.I[t * 3 + 2]] });
}

void BuildMeshes()
{
	auto Mat = [](const TCHAR* N) { UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("%sMaterials/%s.%s"), MC_ROOT, N, N)); if (!M) Fail(FString(TEXT("missing material ")) + N); return M; };
	const TArray<FStaticMaterial> Mats = { { Mat(TEXT("M_Hull")), TEXT("Hull") }, { Mat(TEXT("M_Mech")), TEXT("Mech") }, { Mat(TEXT("M_Glass")), TEXT("Glass") }, { Mat(TEXT("M_Glow")), TEXT("Glow") } };
	for (const MCCraft::FEntry& Entry : MCCraft::All())
	{
		UStaticMesh* S = Asset<UStaticMesh>(FString(TEXT("Meshes/SM_")) + Entry.Name); S->SetNumSourceModels(0); S->GetSectionInfoMap().Clear(); S->GetOriginalSectionInfoMap().Clear(); S->SetStaticMaterials(Mats); S->bAutoComputeLODScreenSize = false;
		for (int32 L = 0; L < Entry.Lods; L++)
		{
			const FMCMesh M = Entry.Make(L); FString Why; if (!M.Validate(Why)) { Fail(FString::Printf(TEXT("%s LOD%d: %s"), Entry.Name, L, *Why)); continue; }
			FStaticMeshSourceModel& Src = S->AddSourceModel(); FMeshBuildSettings& B = Src.BuildSettings; B.bRecomputeNormals = B.bRecomputeTangents = false; B.bRemoveDegenerates = false; B.bGenerateLightmapUVs = false; B.bUseFullPrecisionUVs = true; B.bUseHighPrecisionTangentBasis = true;
			Src.ScreenSize.Default = L == 0 ? 1.f : L == 1 ? .16f : .045f; Src.ReductionSettings.PercentTriangles = 1.f; Src.ReductionSettings.MaxDeviation = 0;
			FMeshDescription* D = S->CreateMeshDescription(L); ToDescription(M, *D); S->CommitMeshDescription(L);
			const FBox Box = M.Bounds(); UE_LOG(LogMCGenerate, Display, TEXT("%s LOD%d: %d triangles, %d vertices, %s m"), Entry.Name, L, M.Triangles(), M.V.Num(), *Box.GetSize().ToCompactString());
		}
		S->SetLightingGuid(FGuid::NewDeterministicGuid(FString(Entry.Name))); S->NeverStream = true; S->Build(true); Save(S);
	}
}

void BuildMap()
{
	const FString Path = FString(MC_ROOT) + TEXT("Maps/CircusWorld"); UPackage* P = CreatePackage(*Path); P->FullyLoad();
	if (UWorld* Old = UWorld::FindWorldInPackage(P)) { Save(Old, true); return; }
	UWorldFactory* F = NewObject<UWorldFactory>(); F->WorldType = EWorldType::Inactive; F->bInformEngineOfWorld = false; F->bCreateWorldPartition = false; P->ThisContainsMap();
	UWorld* W = CastChecked<UWorld>(F->FactoryCreateNew(UWorld::StaticClass(), P, TEXT("CircusWorld"), RF_Public | RF_Standalone, nullptr, GWarn)); FAssetRegistryModule::AssetCreated(W); Save(W, true);
}
}

int32 UMissileCircusGenerateCommandlet::Main(const FString& Params)
{
	FString Only; FParse::Value(*Params, TEXT("Only="), Only); auto Want = [&](const TCHAR* N) { return Only.IsEmpty() || Only == N; };
	if (Want(TEXT("Materials"))) BuildMaterials();
	if (Want(TEXT("Meshes"))) BuildMeshes();
	if (Want(TEXT("Map"))) BuildMap();
	if (GShaderCompilingManager) GShaderCompilingManager->FinishAllCompilation();
	UE_LOG(LogMCGenerate, Display, TEXT("Generation finished with %d problems"), GErrors); return GErrors;
}

int32 UMissileCircusValidateCommandlet::Main(const FString& Params)
{
	auto Need = [](const FString& P) { UObject* O = LoadObject<UObject>(nullptr, *(FString(MC_ROOT) + P + TEXT(".") + FPackageName::GetShortName(P))); if (!O) Fail(TEXT("missing ") + P); return O; };
	for (const MCCraft::FEntry& E : MCCraft::All()) if (const UStaticMesh* S = Cast<UStaticMesh>(Need(FString(TEXT("Meshes/SM_")) + E.Name)))
	{ if (S->GetNumLODs() != E.Lods) Fail(FString::Printf(TEXT("%s has %d LODs"), E.Name, S->GetNumLODs())); for (const FStaticMaterial& M : S->GetStaticMaterials()) if (!M.MaterialInterface) Fail(FString(E.Name) + TEXT(" has an empty slot")); }
	for (const TCHAR* M : { TEXT("Materials/M_Hull"), TEXT("Materials/M_Mech"), TEXT("Materials/M_Glow"), TEXT("Materials/M_Glass") }) Need(M);
	Need(TEXT("Maps/CircusWorld"));
	// Nothing except generated asset types may live in Content: no textures, sounds or imported files.
	TArray<FAssetData> All; IAssetRegistry::GetChecked().SearchAllAssets(true); IAssetRegistry::GetChecked().GetAssetsByPath(TEXT("/Game"), All, true);
	for (const FAssetData& A : All) { const FName C = A.AssetClassPath.GetAssetName(); if (C != TEXT("StaticMesh") && C != TEXT("Material") && C != TEXT("World")) Fail(TEXT("unexpected asset ") + A.GetObjectPathString()); if (!A.PackageName.ToString().StartsWith(MC_ROOT)) Fail(TEXT("asset outside Generated: ") + A.GetObjectPathString()); }
	UE_LOG(LogMCGenerate, Display, TEXT("Validation: %d assets, %d problems"), All.Num(), GErrors); return GErrors;
}
