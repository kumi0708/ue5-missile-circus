#include "Diagnostics/MCCapture.h"
#include "Dom/JsonObject.h"
#include "Engine/GameViewportClient.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "ImageCore.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "UnrealClient.h"

bool FMCShotRequest::LoadPlan(const FString& File, const FString& OutDir, TArray<FMCShotRequest>& Out)
{
	FString Text; TSharedPtr<FJsonObject> J; if (!FFileHelper::LoadFileToString(Text, *File) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), J) || !J) return false;
	for (const TSharedPtr<FJsonValue>& V : J->GetArrayField(TEXT("shots")))
	{
		const TSharedPtr<FJsonObject> O = V->AsObject(); FMCShotRequest R; R.Name = O->GetStringField(TEXT("name")); R.Time = O->GetNumberField(TEXT("time")); O->TryGetStringField(TEXT("camera"), R.Camera); O->TryGetNumberField(TEXT("fov"), R.Fov); O->TryGetBoolField(TEXT("cel"), R.bCel); O->TryGetBoolField(TEXT("ui"), R.bUI); O->TryGetNumberField(TEXT("quality"), R.Quality); O->TryGetNumberField(TEXT("debug"), R.Debug); O->TryGetNumberField(TEXT("warm"), R.Warm); O->TryGetStringField(TEXT("hide"), R.Layers); O->TryGetStringField(TEXT("mode"), R.Mode); O->TryGetStringField(TEXT("panel"), R.Panel); O->TryGetBoolField(TEXT("wire"), R.bWire); O->TryGetBoolField(TEXT("paths"), R.bPaths);
		auto Vec = [&](const TCHAR* N, FVector& Q) { const TArray<TSharedPtr<FJsonValue>>* A; if (O->TryGetArrayField(N, A) && A->Num() == 3) Q = FVector((*A)[0]->AsNumber(), (*A)[1]->AsNumber(), (*A)[2]->AsNumber()); }; Vec(TEXT("pos"), R.Rel); Vec(TEXT("aim"), R.Aim); R.File = OutDir / R.Name + TEXT(".png"); Out.Add(R);
	}
	return Out.Num() > 0;
}
FMCCapture::~FMCCapture() { if (Handle.IsValid()) UGameViewportClient::OnScreenshotCaptured().Remove(Handle); }
bool FMCCapture::Request(const FString& File, bool bUI, const FString& Json, FDone Done)
{
	if (bBusy) return false; bBusy = true; Path = FPaths::ConvertRelativePathToFull(File); Meta = Json; Callback = MoveTemp(Done);
	if (!Handle.IsValid()) Handle = UGameViewportClient::OnScreenshotCaptured().AddRaw(this, &FMCCapture::OnShot); FScreenshotRequest::RequestScreenshot(Path, bUI, false); return true;
}
void FMCCapture::OnShot(int32 W, int32 H, const TArray<FColor>& Px)
{
	if (!bBusy) return; TArray<FColor> A = Px; double S = 0, S2 = 0, M = 0; int32 N = 0;
	for (int32 i = 0; i < A.Num(); i++) { A[i].A = 255; if (i % 37 == 0) { const double L = (A[i].R * .3 + A[i].G * .59 + A[i].B * .11) / 255; S += L; S2 += L * L; N++; M += A[i].R > 240 && A[i].G < 20 && A[i].B > 240; } }
	Mean = N ? S / N : 0; Spread = N ? FMath::Sqrt(FMath::Max(0.0, S2 / N - Mean * Mean)) : 0; Magenta = N ? M / N : 0; Size = FIntPoint(W, H);
	bool bOk = false; IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path), true); IImageWrapperModule& Mod = FModuleManager::LoadModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper"));
	const TSharedPtr<IImageWrapper> Png = Mod.CreateImageWrapper(EImageFormat::PNG); if (A.Num() == W * H && Png && Png->SetRaw(A.GetData(), int64(A.Num()) * 4, W, H, ERGBFormat::BGRA, 8)) { const TArray64<uint8>& Bytes = Png->GetCompressed(); bOk = Bytes.Num() > 0 && FFileHelper::SaveArrayToFile(Bytes, *Path); }
	if (bOk && !Meta.IsEmpty()) FFileHelper::SaveStringToFile(Meta, *FPaths::ChangeExtension(Path, TEXT("json")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	bOk = bOk && IFileManager::Get().FileSize(*Path) > 0; bBusy = false; if (Callback) { FDone C = MoveTemp(Callback); Callback = nullptr; C(bOk, Path); }
}
