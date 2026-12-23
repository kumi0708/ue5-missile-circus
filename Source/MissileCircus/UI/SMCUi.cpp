#include "UI/SMCUi.h"
#include "Atmosphere/MCLook.h"
#include "Audio/MCMusic.h"
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Core/MCController.h"
#include "Core/MCStage.h"
#include "Diagnostics/MCBuildInfo.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Engine/UserInterfaceSettings.h"
#include "Widgets/Layout/SDPIScaler.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
const FLinearColor Ink(.010f, .016f, .030f), Line(.55f, .68f, .85f, .16f), White(.93f, .95f, .98f), Dim(.58f, .66f, .76f), Amber(1.f, .56f, .16f), Cyan(.35f, .78f, 1.f), Red(1.f, .30f, .22f);
FSlateFontInfo Font(const char* W, float S, int32 Spacing = 0) { FSlateFontInfo F = FCoreStyle::GetDefaultFontStyle(W, S); F.LetterSpacing = Spacing; return F; }
FSlateFontInfo Mono(float S) { return FCoreStyle::GetDefaultFontStyle("Mono", S); }
const FSlateBrush* Panel() { static const FSlateRoundedBoxBrush B(FLinearColor(Ink.R, Ink.G, Ink.B, .74f), 10.f, Line, 1.f); return &B; }
const FSlateBrush* PanelSolid() { static const FSlateRoundedBoxBrush B(FLinearColor(Ink.R, Ink.G, Ink.B, .93f), 14.f, Line, 1.f); return &B; }
const FSlateBrush* Chip() { static const FSlateRoundedBoxBrush B(FLinearColor(Ink.R, Ink.G, Ink.B, .58f), 7.f); return &B; }
const FSlateBrush* Fill() { static const FSlateColorBrush B(FLinearColor::White); return &B; }
const FButtonStyle* Btn(bool bAccent = false)
{
	static const FButtonStyle A = FButtonStyle().SetNormal(FSlateRoundedBoxBrush(FLinearColor(1, 1, 1, .045f), 6.f)).SetHovered(FSlateRoundedBoxBrush(FLinearColor(1, 1, 1, .15f), 6.f)).SetPressed(FSlateRoundedBoxBrush(FLinearColor(1, 1, 1, .25f), 6.f)).SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0, 1, 0, -1));
	static const FButtonStyle B = FButtonStyle().SetNormal(FSlateRoundedBoxBrush(FLinearColor(1.f, .50f, .10f, .92f), 6.f)).SetHovered(FSlateRoundedBoxBrush(FLinearColor(1.f, .62f, .22f, 1.f), 6.f)).SetPressed(FSlateRoundedBoxBrush(FLinearColor(.85f, .38f, .05f, 1.f), 6.f)).SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0, 1, 0, -1)); return bAccent ? &B : &A;
}
const FSliderStyle* Sld() { static const FSliderStyle S = FSliderStyle().SetNormalBarImage(FSlateRoundedBoxBrush(FLinearColor(1, 1, 1, .20f), 2.f)).SetHoveredBarImage(FSlateRoundedBoxBrush(FLinearColor(1, 1, 1, .32f), 2.f)).SetNormalThumbImage(FSlateRoundedBoxBrush(White, 6.f, FVector2f(12, 12))).SetHoveredThumbImage(FSlateRoundedBoxBrush(Amber, 6.f, FVector2f(12, 12))).SetBarThickness(3.f); return &S; }
TSharedRef<STextBlock> Txt(TAttribute<FText> T, const FSlateFontInfo& F, TAttribute<FSlateColor> Col = FSlateColor(White)) { return SNew(STextBlock).Text(T).Font(F).ColorAndOpacity(Col).ShadowOffset(FVector2D(0, 1)).ShadowColorAndOpacity(FLinearColor(0, 0, 0, .45f)); }
FText T(const FString& S) { return FText::FromString(S); }
FText T(const TCHAR* S) { return FText::FromString(FString(S)); }
FString Clock(double S) { return FString::Printf(TEXT("%d:%05.2f"), int32(S) / 60, FMath::Fmod(S, 60.0)); }

TSharedRef<SWidget> Button(TAttribute<FText> L, TFunction<void()> Do, TFunction<bool()> On = nullptr, FText Tip = FText(), float Pad = 9, float Size = 10, bool bAccent = false)
{
	return SNew(SButton).ButtonStyle(Btn(bAccent)).IsFocusable(false).ToolTipText(Tip).HAlign(HAlign_Center).VAlign(VAlign_Center).ContentPadding(FMargin(Pad, 6)).OnClicked_Lambda([Do] { Do(); return FReply::Handled(); })
		[ Txt(L, Font("Bold", Size), TAttribute<FSlateColor>::CreateLambda([On, bAccent] { return FSlateColor(bAccent ? FLinearColor(.02f, .02f, .03f) : On && On() ? Amber : White); })) ];
}

/** Icons drawn with vertices so that no font or image has to provide them. */
class SMCIcon : public SLeafWidget
{
public:
	enum EKind { Play, Pause, Prev, Next, StepBack, StepForward, Reverse, Loop, Camera };
	SLATE_BEGIN_ARGS(SMCIcon) {} SLATE_ATTRIBUTE(int32, Kind) SLATE_ATTRIBUTE(FLinearColor, Color) SLATE_ARGUMENT_DEFAULT(float, Size) { 14 }; SLATE_END_ARGS()
	void Construct(const FArguments& A) { Kind = A._Kind; Color = A._Color; Size = A._Size; }
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(Size, Size); }
	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& O, int32 L, const FWidgetStyle& W, bool) const override
	{
		const FColor Cl = (Color.Get() * W.GetColorAndOpacityTint()).ToFColorSRGB(); const FSlateRenderTransform X = G.GetAccumulatedRenderTransform(); TArray<FSlateVertex> V; TArray<SlateIndex> I; const FVector2f S(G.GetLocalSize());
		auto P = [&](float x, float y) { V.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(X, FVector2f(x * S.X, y * S.Y), FVector2f(0, 0), Cl)); }; auto Tri = [&](float a, float b, float c, float d, float e, float f) { const int32 n = V.Num(); P(a, b); P(c, d); P(e, f); I.Append({ SlateIndex(n), SlateIndex(n + 1), SlateIndex(n + 2) }); }; auto Rect = [&](float x0, float y0, float x1, float y1) { Tri(x0, y0, x1, y0, x1, y1); Tri(x0, y0, x1, y1, x0, y1); };
		switch (Kind.Get())
		{
		case Play: Tri(.18f, .05f, .95f, .5f, .18f, .95f); break; case Pause: Rect(.18f, .08f, .40f, .92f); Rect(.60f, .08f, .82f, .92f); break;
		case Next: Tri(.05f, .1f, .65f, .5f, .05f, .9f); Rect(.72f, .1f, .88f, .9f); break; case Prev: Tri(.95f, .1f, .35f, .5f, .95f, .9f); Rect(.12f, .1f, .28f, .9f); break;
		case StepForward: Rect(.12f, .15f, .26f, .85f); Tri(.38f, .15f, .9f, .5f, .38f, .85f); break; case StepBack: Rect(.74f, .15f, .88f, .85f); Tri(.62f, .15f, .1f, .5f, .62f, .85f); break; case Reverse: Tri(.82f, .05f, .05f, .5f, .82f, .95f); break;
		case Loop: { for (int32 k = 0; k < 20; k++) { const float a = -1.1f + k * .27f, b = a + .28f; const FVector2f A0(.5f + .42f * FMath::Cos(a), .5f + .42f * FMath::Sin(a)), A1(.5f + .27f * FMath::Cos(a), .5f + .27f * FMath::Sin(a)), B0(.5f + .42f * FMath::Cos(b), .5f + .42f * FMath::Sin(b)), B1(.5f + .27f * FMath::Cos(b), .5f + .27f * FMath::Sin(b)); Tri(A0.X, A0.Y, B0.X, B0.Y, B1.X, B1.Y); Tri(A0.X, A0.Y, B1.X, B1.Y, A1.X, A1.Y); } Tri(.55f, -.05f, .95f, .12f, .58f, .38f); break; }
		default: Rect(.04f, .28f, .96f, .86f); Rect(.30f, .14f, .62f, .30f);
		}
		const FSlateResourceHandle R = FSlateApplication::Get().GetRenderer()->GetResourceHandle(*Fill()); FSlateDrawElement::MakeCustomVerts(O, L, R, V, I, nullptr, 0, 0); return L;
	}
private: TAttribute<int32> Kind; TAttribute<FLinearColor> Color; float Size = 14;
};
TSharedRef<SWidget> IconButton(TAttribute<int32> K, TFunction<void()> Do, FText Tip, TFunction<bool()> On = nullptr, float Size = 13, float Pad = 9)
{
	return SNew(SButton).ButtonStyle(Btn()).IsFocusable(false).ToolTipText(Tip).HAlign(HAlign_Center).VAlign(VAlign_Center).ContentPadding(FMargin(Pad, 8)).OnClicked_Lambda([Do] { Do(); return FReply::Handled(); })[ SNew(SMCIcon).Kind(K).Size(Size).Color_Lambda([On] { return On && On() ? Amber : White; }) ];
}

/** Chapters, activity graph, bursts, bookmarks and the playhead. Hovering shows a line preview computed from the choreography itself. */
class SMCTimeline : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SMCTimeline) {} SLATE_ARGUMENT(AMCController*, Owner) SLATE_END_ARGS()
	void Construct(const FArguments& A) { C = A._Owner; SetCursor(EMouseCursor::Hand); }
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(600, 58); }
	virtual FReply OnMouseButtonDown(const FGeometry& G, const FPointerEvent& E) override { if (E.GetEffectingButton() != EKeys::LeftMouseButton) return FReply::Unhandled(); bWas = C->Clock.bPlaying; C->Clock.bPlaying = false; Go(G, E); return FReply::Handled().CaptureMouse(SharedThis(this)); }
	virtual FReply OnMouseMove(const FGeometry& G, const FPointerEvent& E) override { Hover = At(G, E); C->Shake(); if (HasMouseCapture()) Go(G, E); return FReply::Unhandled(); }
	virtual FReply OnMouseButtonUp(const FGeometry& G, const FPointerEvent& E) override { if (!HasMouseCapture()) return FReply::Unhandled(); C->Clock.bPlaying = bWas; return FReply::Handled().ReleaseMouseCapture(); }
	virtual void OnMouseLeave(const FPointerEvent& E) override { SLeafWidget::OnMouseLeave(E); Hover = -1; }
	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& O, int32 L, const FWidgetStyle& W, bool) const override
	{
		if (!C.IsValid() || !C->Stage) return L; const FMCShow& S = C->Stage->GetShow(); const FVector2f Z(G.GetLocalSize()); const float Y0 = 14, H = Z.Y - Y0 - 16; const float Al = W.GetColorAndOpacityTint().A; auto X = [&](double t) { return float(t / 180) * Z.X; };
		auto Box = [&](float x, float y, float w, float h, FLinearColor Cl, int32 Ly) { Cl.A *= Al; FSlateDrawElement::MakeBox(O, L + Ly, G.ToPaintGeometry(FVector2f(w, h), FSlateLayoutTransform(FVector2f(x, y))), Fill(), ESlateDrawEffect::None, Cl); };
		auto Text = [&](const FString& s, float x, float y, const FSlateFontInfo& F, FLinearColor Cl, int32 Ly) { Cl.A *= Al; FSlateDrawElement::MakeText(O, L + Ly, G.ToPaintGeometry(FVector2f(300, 20), FSlateLayoutTransform(FVector2f(x, y))), s, F, ESlateDrawEffect::None, Cl); };
		if (Key != S.Tracks().Num()) { Key = S.Tracks().Num(); Graph.SetNum(181); int32 M = 1; for (int32 i = 0; i <= 180; i++) { Graph[i] = S.CountAlive(FDemoClock::World(i)); M = FMath::Max(M, int32(Graph[i])); } for (float& V : Graph) V = FMath::Sqrt(V / M); }
		const auto& Ch = FMCShow::Chapters(); const double Now = C->Clock.Time; const int32 Cur = FMCShow::ChapterAt(Now);
		for (int32 i = 0; i < Ch.Num(); i++) { const float a = X(Ch[i].Start) + (i ? 1.5f : 0), b = X(Ch[i].End); Box(a, Y0, b - a, H, i == Cur ? FLinearColor(1, 1, 1, .14f) : FLinearColor(1, 1, 1, .065f), 0); if (b - a > 40) Text(C->En() ? FString(Ch[i].En) : FString(Ch[i].Ja), a + 2, Z.Y - 14, Font("Regular", 9), i == Cur ? White : Dim, 2); }
		for (int32 i = 0; i < 180; i++) { const float h = Graph[i] * (H - 3); if (h > .5f) Box(X(i), Y0 + H - h, X(1) + .5f, h, i < Now ? FLinearColor(1.f, .52f, .15f, .55f) : FLinearColor(.45f, .70f, 1.f, .26f), 1); }
		for (const FMCBlast& B : S.Blasts()) if (B.Kind > 0) Box(X(FDemoClock::FilmFromWorld(B.T)) - .5f, Y0, 1, 4, FLinearColor(1, .82f, .45f, .85f), 2);
		for (const FMCBookmark& B : C->Bookmarks) { Box(X(B.Time) - 1.5f, Y0 - 6, 3, 6, Cyan, 3); }
		Box(X(Now) - 1, Y0 - 4, 2, H + 8, White, 4); Box(X(Now) - 4, Y0 - 7, 8, 4, Amber, 4);
		if (Hover >= 0) { Box(X(Hover), Y0, 1, H, FLinearColor(1, 1, 1, .6f), 4); Preview(G, O, L + 6, FMath::Clamp(X(Hover) - 128.f, 0.f, Z.X - 256.f), S, Al); }
		return L + 12;
	}
private:
	double At(const FGeometry& G, const FPointerEvent& E) const { return FMath::Clamp(G.AbsoluteToLocal(E.GetScreenSpacePosition()).X / G.GetLocalSize().X, 0., 1.) * 180; }
	void Go(const FGeometry& G, const FPointerEvent& E) { C->Clock.Seek(At(G, E)); }
	/** Projects the real trails through the director camera at the hovered time. */
	void Preview(const FGeometry& G, FSlateWindowElementList& O, int32 L, float X0, const FMCShow& S, float Al) const
	{
		const float W = 256, H = 144, Y0 = -H - 26; const double W0 = FDemoClock::World(Hover); const FMCCamera Cm = C->Stage->GetDirector().Eval(Hover, false); FMCFrame F; FMCLook::Apply(Hover, F); const float K = W / 2 / FMath::Tan(FMath::DegreesToRadians(Cm.Fov / 2)); const FTransform Inv = FTransform(Cm.Q, Cm.P).Inverse();
		const FPaintGeometry PG = G.ToPaintGeometry(FVector2f(W, H), FSlateLayoutTransform(FVector2f(X0, Y0))); const float Pitch = float(Cm.Q.GetForwardVector().Z), Hz = FMath::Clamp(.5f + Pitch * K / H, .02f, .98f); auto Cl = [&](FVector3f V, float M = 1) { FLinearColor R(V.X * M, V.Y * M, V.Z * M, Al); return R; };
		TArray<FSlateGradientStop> St; St.Add(FSlateGradientStop(FVector2f(0, 0), Cl(F.CelTop, .8f))); St.Add(FSlateGradientStop(FVector2f(0, H * Hz * .8f), Cl(F.CelMid, .8f))); St.Add(FSlateGradientStop(FVector2f(0, H * Hz), Cl(F.CelHaze, .7f))); St.Add(FSlateGradientStop(FVector2f(0, H), Cl(F.CelSea, .5f))); FSlateDrawElement::MakeGradient(O, L, PG, St, Orient_Horizontal, ESlateDrawEffect::None, FVector4f(6, 6, 6, 6));
		TArray<int32> A; S.AliveTracks(W0, A); const int32 Skip = FMath::Max(1, A.Num() / 170); auto Pr = [&](const FVector& P, FVector2f& Q) { const FVector V = Inv.TransformPosition(P); if (V.X < 3) return false; Q = FVector2f(W / 2 + V.Y / V.X * K, H / 2 - V.Z / V.X * K); return Q.X > 0 && Q.Y > 0 && Q.X < W && Q.Y < H; };
		for (int32 i = 0; i < A.Num(); i += Skip) { const FMCTrack& T = S.Tracks()[A[i]]; TArray<FVector2f> P; for (int32 k = 0; k <= 9; k++) { const double t = FMath::Max(T.T0, W0 - 3 + k / 3.0); FVector2f Q; if (Pr(S.TrackPos(T, t), Q)) P.Add(Q); else P.Reset(); } if (P.Num() > 1) FSlateDrawElement::MakeLines(O, L + 1, PG, P, ESlateDrawEffect::None, FLinearColor(1, 1, 1, .55f * Al), true, 1); }
		for (const FMCActorDef& D : S.Actors()) if (S.ActorAlive(D, W0)) { FVector2f Q; if (Pr(S.Actor(D, W0).P, Q)) FSlateDrawElement::MakeBox(O, L + 2, G.ToPaintGeometry(FVector2f(4, 4), FSlateLayoutTransform(FVector2f(X0 + Q.X - 2, Y0 + Q.Y - 2))), Fill(), ESlateDrawEffect::None, FLinearColor(1, .62f, .2f, Al)); }
		if (Hover > 151) { TArray<FVector2f> P; for (int32 k = 0; k <= 48; k++) { const double a = k * 2 * PI / 48, d = 1 + FMath::Square(FMath::Sin(a)); FVector2f Q; if (Pr(FMCShow::InfinityCenter() + FVector(0, 640 * FMath::Cos(a) / d, 640 * FMath::Sin(a) * FMath::Cos(a) / d), Q)) P.Add(Q); } if (P.Num() > 2) FSlateDrawElement::MakeLines(O, L + 2, PG, P, ESlateDrawEffect::None, FLinearColor(.6f, .85f, 1, Al), true, 2); }
		FSlateDrawElement::MakeText(O, L + 3, G.ToPaintGeometry(FVector2f(W, 20), FSlateLayoutTransform(FVector2f(X0 + 8, Y0 + H - 21))), Clock(Hover), Mono(9), ESlateDrawEffect::None, FLinearColor(1, 1, 1, Al));
	}
	TWeakObjectPtr<AMCController> C; double Hover = -1; bool bWas = false; mutable TArray<float> Graph; mutable int32 Key = -1;
};

/** Frame time graph for Studio. */
class SMCGraph : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SMCGraph) {} SLATE_ARGUMENT(AMCController*, Owner) SLATE_END_ARGS()
	void Construct(const FArguments& A) { C = A._Owner; } virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(280, 64); }
	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& O, int32 L, const FWidgetStyle& W, bool) const override
	{
		const FVector2f Z(G.GetLocalSize()); const float A = W.GetColorAndOpacityTint().A; FSlateDrawElement::MakeBox(O, L, G.ToPaintGeometry(), Fill(), ESlateDrawEffect::None, FLinearColor(1, 1, 1, .05f * A)); auto Y = [&](float Ms) { return Z.Y - FMath::Min(Ms / 50.f, 1.f) * Z.Y; };
		for (float Ms : { 16.67f, 33.33f }) FSlateDrawElement::MakeLines(O, L + 1, G.ToPaintGeometry(), TArray<FVector2f>{ FVector2f(0, Y(Ms)), FVector2f(Z.X, Y(Ms)) }, ESlateDrawEffect::None, FLinearColor(1, 1, 1, .18f * A), false, 1);
		const TArray<float>& H = C->Frames.GetHistory(); TArray<FVector2f> P; const int32 N = FMath::Min(H.Num(), 280); for (int32 i = 0; i < N; i++) P.Add(FVector2f(Z.X * i / 279.f, Y(H[H.Num() - N + i]))); if (P.Num() > 1) FSlateDrawElement::MakeLines(O, L + 2, G.ToPaintGeometry(), P, ESlateDrawEffect::None, FLinearColor(Amber.R, Amber.G, Amber.B, A), true, 1.4f); return L + 2;
	}
private: TWeakObjectPtr<AMCController> C;
};
}

#define TR(J, E) (C->En() ? T(TEXT(E)) : T(TEXT(J)))

void SMCUi::Construct(const FArguments& A) { C = A._Owner; bLang = C->Settings.bEnglish; SetVisibility(EVisibility::SelfHitTestInvisible); ChildSlot[ Build() ]; }
float SMCUi::Scale() const { FVector2D V(1920, 1080); if (GEngine && GEngine->GameViewport) GEngine->GameViewport->GetViewportSize(V); 
	// The engine already scales viewport widgets by its own DPI curve; undo that so the size is decided in one place.
	const float Engine = FMath::Max(GetDefault<UUserInterfaceSettings>()->GetDPIScaleBasedOnSize(FIntPoint(int32(V.X), int32(V.Y))), .1f);
	return FMath::Clamp(FMath::Min(float(V.Y) / 1080.f, float(V.X) / 1700.f) * 1.12f, .84f, 3.f) / Engine;
}
bool SMCUi::Hud() const { return C.IsValid() && C->bHud && !C->bPhoto && !C->bTitle && !C->bMenu && !C->bAbout; }

TSharedRef<SWidget> SMCUi::Build()
{
	TargetKey = ~0u; MarkCount = -1; auto Vis = [this](TFunction<bool()> F) { return TAttribute<EVisibility>::CreateLambda([this, F] { return Hud() && Alpha > .01f && F() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; }); };
	return SNew(SDPIScaler).DPIScale_Lambda([this] { return Scale(); }).Visibility(EVisibility::SelfHitTestInvisible)
	[
		SNew(SOverlay).Visibility(EVisibility::SelfHitTestInvisible)
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(54, 0, 0, 178)[ TitleCard() ]
		+ SOverlay::Slot()
		[
			SAssignNew(Chrome, SOverlay).Visibility(EVisibility::SelfHitTestInvisible)
			+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(18, 0)[ SNew(SBox).Visibility(Vis([this] { return C->Ui != EMCUi::Film; }))[ CameraDock() ] ]
			+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Fill).Padding(0, 18, 18, 128)[ SNew(SBox).WidthOverride(312).VAlign(VAlign_Top).Visibility(Vis([this] { return C->Ui == EMCUi::Explore; }))[ ExplorePanel() ] ]
			+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Fill).Padding(0, 18, 18, 128)[ SNew(SBox).WidthOverride(332).VAlign(VAlign_Top).Visibility(Vis([this] { return C->Ui == EMCUi::Studio; }))[ StudioPanel() ] ]
			+ SOverlay::Slot().HAlign(HAlign_Fill).VAlign(VAlign_Bottom).Padding(18)[ SNew(SBox).Visibility(Vis([] { return true; }))[ Transport() ] ]
		]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Center).Padding(18)[ PhotoPanel() ]
		+ SOverlay::Slot()[ Title() ]
		+ SOverlay::Slot()[ Menu() ]
		+ SOverlay::Slot()[ About() ]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0, 0, 0, 150)[ ToastBox() ]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(16, 14)[ FpsBox() ]
	];
}

TSharedRef<SWidget> SMCUi::FpsBox()
{
	return SNew(SBorder).BorderImage(Chip()).Padding(FMargin(11, 7, 12, 8)).Visibility_Lambda([this] { return C.IsValid() && !C->bPhotoClean ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[ Txt(TAttribute<FText>::CreateLambda([this] { return Fps; }), Font("Bold", 13), TAttribute<FSlateColor>::CreateLambda([this] { return FSlateColor(bSlow ? Amber : White); })) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 3, 0, 0)[ Txt(T(MCBuildInfo::Short()), Font("Regular", 7.5f), FSlateColor(Dim)) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 1, 0, 0)[ Txt(TAttribute<FText>::CreateLambda([this] { return FpsSub; }), Font("Regular", 7.5f), FSlateColor(Dim)) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 0)[ SNew(STextBlock).Text_Lambda([this] { return Detail; }).Font(Mono(7.5f)).ColorAndOpacity(FLinearColor(.72f, .80f, .90f)).Visibility_Lambda([this] { return C.IsValid() && C->Ui == EMCUi::Studio && C->bHud && !C->bTitle ? EVisibility::HitTestInvisible : EVisibility::Collapsed; }) ]
	];
}

TSharedRef<SWidget> SMCUi::TitleCard()
{
	CardAlpha = [this] { if (!C.IsValid() || C->bTitle || !C->bHud || C->bPhoto || C->bMenu || C->bAbout || C->Ui != EMCUi::Film || !C->Clock.bPlaying) return 0.f; const int32 k = FMCShow::ChapterAt(C->Clock.Time); const double t = C->Clock.Time - FMCShow::Chapters()[k].Start - .5; return float(MCMath::Smooth(0, .8, t) * (1 - MCMath::Smooth(3.6, 4.6, t))); };
	return SAssignNew(Card, SVerticalBox).Visibility(EVisibility::HitTestInvisible)
		+ SVerticalBox::Slot().AutoHeight()[ Txt(TAttribute<FText>::CreateLambda([this] { return C.IsValid() ? T(FString::Printf(TEXT("%d"), FMCShow::ChapterAt(C->Clock.Time) + 1)) : FText(); }), Font("Light", 15), FSlateColor(Amber)) ]
		+ SVerticalBox::Slot().AutoHeight()[ Txt(TAttribute<FText>::CreateLambda([this] { if (!C.IsValid()) return FText(); const FMCChapter& X = FMCShow::Chapters()[FMCShow::ChapterAt(C->Clock.Time)]; return T(FString(C->En() ? X.En : X.Ja)); }), Font("Light", 38, 60)) ];
}

TSharedRef<SWidget> SMCUi::Transport()
{
	AMCController* P = C.Get(); auto Gap = [](TSharedRef<SWidget> W, float R = 4) { return MoveTemp(SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, R, 0)[ W ]); };
	auto Modes = SNew(SHorizontalBox); const TCHAR* Mj[] = { TEXT("FILM"), TEXT("EXPLORE"), TEXT("STUDIO") }; for (int32 i = 0; i < 3; i++) Modes->AddSlot().AutoWidth().Padding(0, 0, 3, 0)[ Button(T(Mj[i]), [P, i] { P->SetUi(EMCUi(i)); }, [P, i] { return int32(P->Ui) == i; }, i == 0 ? TR("演出カメラで鑑賞", "Watch with the director camera") : i == 1 ? TR("自由に見て回る", "Look around freely") : TR("内部を調べる", "Look inside"), 10, 9) ];
	return SNew(SBorder).BorderImage(Panel()).Padding(FMargin(14, 8, 14, 10))
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[ SNew(SMCTimeline).Owner(P) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6, 0, 0)
		[
			SNew(SHorizontalBox)
			+ Gap(IconButton(int32(SMCIcon::Prev), [P] { const auto& Ch = FMCShow::Chapters(); int32 k = FMCShow::ChapterAt(P->Clock.Time); if (P->Clock.Time - Ch[k].Start < 2) k--; P->Jump(Ch[FMath::Max(k, 0)].Start); }, TR("前の章 (PageUp)", "Previous chapter (PageUp)")))
			+ Gap(IconButton(int32(SMCIcon::StepBack), [P] { P->StepTime(-FDemoClock::FrameStep); }, TR("1フレーム戻る (←)", "One frame back (Left)")))
			+ Gap(IconButton(TAttribute<int32>::CreateLambda([P] { return int32(P->Clock.bPlaying ? SMCIcon::Pause : SMCIcon::Play); }), [P] { P->TogglePlay(); }, TR("再生 / 一時停止 (Space)", "Play / pause (Space)"), nullptr, 17, 16))
			+ Gap(IconButton(int32(SMCIcon::StepForward), [P] { P->StepTime(FDemoClock::FrameStep); }, TR("1フレーム進む (→)", "One frame forward (Right)")))
			+ Gap(IconButton(int32(SMCIcon::Next), [P] { const auto& Ch = FMCShow::Chapters(); P->Jump(Ch[FMath::Min(FMCShow::ChapterAt(P->Clock.Time) + 1, Ch.Num() - 1)].Start); }, TR("次の章 (PageDown)", "Next chapter (PageDown)")), 14)
			+ Gap(SNew(SBox).WidthOverride(150)[ Txt(TAttribute<FText>::CreateLambda([P] { return T(Clock(P->Clock.Time) + TEXT(" / 3:00")); }), Mono(12)) ], 10)
			+ Gap(IconButton(int32(SMCIcon::Reverse), [P] { P->Clock.bReverse = !P->Clock.bReverse; }, TR("逆再生 (Backspace)", "Reverse (Backspace)"), [P] { return P->Clock.bReverse; }))
			+ Gap(IconButton(int32(SMCIcon::Loop), [P] { P->Clock.bLoop = P->Settings.bLoop = !P->Clock.bLoop; }, TR("ループ (L)", "Loop (L)"), [P] { return P->Clock.bLoop; }), 14)
			+ Gap([&] { auto R = SNew(SHorizontalBox); for (double V : FDemoClock::Rates()) R->AddSlot().AutoWidth().Padding(0, 0, 2, 0)[ Button(T(FString::Printf(TEXT("%gx"), V)), [P, V] { P->SetRate(V); }, [P, V] { return P->Clock.Rate == V; }, TR("再生速度 ( , / . )", "Speed ( , / . )"), 7, 9) ]; return TSharedRef<SWidget>(R); }())
			+ SHorizontalBox::Slot().FillWidth(1)[ SNew(SBox) ]
			+ Gap(Button(TAttribute<FText>::CreateLambda([this] { return C->Settings.bCel ? TR("セル画調", "Cel") : TR("実写調", "Cinematic"); }), [P] { P->SetCel(!P->Settings.bCel); }, nullptr, TR("画風を切り替え (C)", "Switch style (C)")), 6)
			+ Gap(IconButton(int32(SMCIcon::Camera), [P] { P->SetPhoto(true); }, TR("フォトモード (F)", "Photo mode (F)")), 6)
			+ Gap(Modes, 6) + Gap(Button(TR("設定", "Settings"), [P] { P->bMenu = true; }, nullptr, T(TEXT("F1 / Esc"))), 4) + Gap(Button(TR("情報", "About"), [P] { P->bAbout = true; }, nullptr, FText()), 0)
		]
	];
}

TSharedRef<SWidget> SMCUi::CameraDock()
{
	AMCController* P = C.Get(); auto B = SNew(SVerticalBox); struct FC { const TCHAR* J; const TCHAR* E; }; static const FC N[] = { { TEXT("演出"), TEXT("Director") }, { TEXT("自由"), TEXT("Free") }, { TEXT("追尾"), TEXT("Follow") }, { TEXT("周回"), TEXT("Orbit") }, { TEXT("軌跡"), TEXT("Trail ride") }, { TEXT("俯瞰"), TEXT("Overview") } };
	B->AddSlot().AutoHeight().Padding(4, 0, 0, 6)[ Txt(TR("カメラ", "Camera"), Font("Regular", 9), FSlateColor(Dim)) ];
	for (int32 i = 0; i < 6; i++) B->AddSlot().AutoHeight().Padding(0, 0, 0, 3)[ SNew(SButton).ButtonStyle(Btn()).IsFocusable(false).ContentPadding(FMargin(10, 7)).OnClicked_Lambda([P, i] { P->SetView(EMCView(i)); return FReply::Handled(); })[ SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 10, 0).VAlign(VAlign_Center)[ Txt(T(FString::FromInt(i + 1)), Mono(8), FSlateColor(Dim)) ] + SHorizontalBox::Slot().FillWidth(1)[ Txt(T(P->En() ? N[i].E : N[i].J), Font("Bold", 10), TAttribute<FSlateColor>::CreateLambda([P, i] { return FSlateColor(int32(P->Rig.View) == i ? Amber : White); })) ] ] ];
	B->AddSlot().AutoHeight().Padding(4, 8, 4, 0)[ SNew(STextBlock).Font(Font("Regular", 8)).ColorAndOpacity(Dim).AutoWrapText(true).Text_Lambda([this, P] { switch (P->Rig.View) { case EMCView::Free: return T(FString::Printf(TEXT("%.0f m/s"), P->Rig.Speed)); case EMCView::Director: return TR("ドラッグで自由カメラ", "Drag for free camera"); default: return T(FString::Printf(TEXT("%.0f m"), P->Rig.Now.Focus)); } }) ];
	return SNew(SBorder).BorderImage(Panel()).Padding(10)[ SNew(SBox).WidthOverride(126)[ B ] ];
}

static TSharedRef<SWidget> Head(const FText& X) { return SNew(SBox).Padding(FMargin(2, 10, 0, 5))[ Txt(X, Font("Regular", 9), FSlateColor(Dim)) ]; }
static TSharedRef<SWidget> Row(const FText& L, TSharedRef<SWidget> W) { return SNew(SHorizontalBox) + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(2, 0, 8, 0)[ Txt(L, Font("Regular", 10)) ] + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ W ]; }

TSharedRef<SWidget> SMCUi::ExplorePanel()
{
	AMCController* P = C.Get(); return SNew(SBorder).BorderImage(Panel()).Padding(FMargin(12, 4, 12, 12))
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[ Head(TR("被写体", "Subjects")) ]
		+ SVerticalBox::Slot().AutoHeight()[ SNew(SBox).MaxDesiredHeight(330)[ SNew(SScrollBox) + SScrollBox::Slot()[ SAssignNew(Targets, SVerticalBox) ] ] ]
		+ SVerticalBox::Slot().AutoHeight()[ SNew(SHorizontalBox) + SHorizontalBox::Slot().FillWidth(1)[ Head(TR("ブックマーク", "Bookmarks")) ] + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 8, 0, 2)[ Button(TR("追加", "Add"), [P] { P->AddBookmark(); }, nullptr, T(TEXT("B")), 10, 9) ] ]
		+ SVerticalBox::Slot().AutoHeight()[ SNew(SBox).MaxDesiredHeight(150)[ SNew(SScrollBox) + SScrollBox::Slot()[ SAssignNew(Marks, SVerticalBox) ] ] ]
	];
}
void SMCUi::FillTargets()
{
	AMCController* P = C.Get(); if (!Targets || !P->Stage) return; const FMCShow& S = P->Stage->GetShow(); const double W = FDemoClock::World(P->Clock.Time); TArray<FMCTarget> L; for (int32 i = 0; i < S.Actors().Num(); i++) if (S.ActorAlive(S.Actors()[i], W)) L.Add({ false, i }); TArray<int32> A; S.AliveTracks(W, A); int32 n = 0; for (int32 k = 0; k < A.Num() && n < 6; k += FMath::Max(1, A.Num() / 6), n++) L.Add({ true, A[k] });
	uint32 K = P->En(); for (const FMCTarget& X : L) if (!X.bTrack) K = HashCombine(K, uint32(X.Index)); K = HashCombine(K, uint32(A.Num() > 0)); K = HashCombine(K, uint32(P->Clock.Time / 3)); if (K == TargetKey) return; TargetKey = K; Targets->ClearChildren();
	TMap<FString, int32> Count; for (const FMCTarget& X : L) { FString N = X.bTrack ? (P->En() ? TEXT("Trail") : TEXT("軌跡")) : FString(P->En() ? S.Actors()[X.Index].En : S.Actors()[X.Index].Ja); if (X.bTrack) N += FString::Printf(TEXT(" #%d"), X.Index); else { const int32 q = ++Count.FindOrAdd(N); if (S.Actors()[X.Index].Kind == EMCCraft::Drone) N += FString::Printf(TEXT(" %d"), q); }
		Targets->AddSlot().AutoHeight().Padding(0, 0, 0, 2)[ SNew(SButton).ButtonStyle(Btn()).IsFocusable(false).ContentPadding(FMargin(10, 5)).OnClicked_Lambda([P, X] { P->SetTarget(X); return FReply::Handled(); })[ SNew(SHorizontalBox) + SHorizontalBox::Slot().FillWidth(1)[ Txt(T(N), Font("Regular", 10), TAttribute<FSlateColor>::CreateLambda([P, X] { return FSlateColor(P->Rig.Target == X && P->Rig.View >= EMCView::Follow && P->Rig.View <= EMCView::Trail ? Amber : White); })) ] + SHorizontalBox::Slot().AutoWidth()[ Txt(TAttribute<FText>::CreateLambda([P, X] { FMCPose Q; return P->Stage && FMCRig::Resolve(P->Stage->GetShow(), X, FDemoClock::World(P->Clock.Time), Q) ? T(FString::Printf(TEXT("%.0f m"), FVector::Dist(Q.P, P->Rig.Now.P))) : T(TEXT("-")); }), Mono(8), FSlateColor(Dim)) ] ] ]; }
	if (!L.Num()) Targets->AddSlot()[ Txt(TR("この時刻には何も飛んでいません", "Nothing is flying at this time"), Font("Regular", 9), FSlateColor(Dim)) ];
}
void SMCUi::FillBookmarks()
{
	AMCController* P = C.Get(); if (!Marks || MarkCount == P->Bookmarks.Num()) return; MarkCount = P->Bookmarks.Num(); Marks->ClearChildren(); for (int32 i = 0; i < MarkCount; i++) Marks->AddSlot().AutoHeight().Padding(0, 0, 0, 2)[ SNew(SHorizontalBox) + SHorizontalBox::Slot().FillWidth(1)[ Button(T(P->Bookmarks[i].Name), [P, i] { P->GotoBookmark(i); }, nullptr, FText(), 10, 9) ] + SHorizontalBox::Slot().AutoWidth().Padding(2, 0, 0, 0)[ Button(TR("削除", "Delete"), [this, P, i] { if (P->Bookmarks.IsValidIndex(i)) { P->Bookmarks.RemoveAt(i); MarkCount = -1; } }, nullptr, FText(), 8, 8) ] ];
	if (!MarkCount) Marks->AddSlot().Padding(2, 0)[ Txt(TR("B キーで今の時刻と視点を保存", "Press B to keep this time and view"), Font("Regular", 9), FSlateColor(Dim)) ];
}

TSharedRef<SWidget> SMCUi::StudioPanel()
{
	AMCController* P = C.Get(); auto Tog = [&](const FText& L, TFunction<bool*()> V) { return Button(L, [V] { bool* B = V(); *B = !*B; }, [V] { return *V(); }, FText(), 6, 9); }; auto Gr = SNew(SUniformGridPanel).SlotPadding(FMargin(1.5f));
	int32 n = 0; auto Put = [&](TSharedRef<SWidget> W) { Gr->AddSlot(n % 3, n / 3)[ W ]; n++; }; Put(Tog(TR("煙", "Smoke"), [P] { return &P->Stage->bSmoke; })); Put(Tog(TR("雲", "Clouds"), [P] { return &P->Stage->bClouds; })); Put(Tog(TR("光跡", "Light"), [P] { return &P->Stage->bGlow; })); Put(Tog(TR("海", "Sea"), [P] { return &P->Stage->bSea; })); Put(Tog(TR("機体", "Craft"), [P] { return &P->Stage->bCraft; })); Put(Tog(TR("輪郭線", "Outline"), [P] { return &P->Stage->bOutline; })); Put(Tog(TR("骨格線", "Wire"), [P] { return &P->Stage->bWire; })); Put(Tog(TR("軌道曲線", "Curves"), [P] { return &P->Stage->bPaths; })); Put(Tog(TR("手ぶれ", "Shake"), [P] { return &P->Settings.bShake; }));
	auto Db = SNew(SUniformGridPanel).SlotPadding(FMargin(1.5f)); const FText Dn[] = { TR("完成画", "Final"), TR("法線", "Normal"), TR("基本色", "Base"), TR("粗さ/金属", "Rough/Metal"), TR("深度", "Depth"), TR("ノイズ", "Noise"), TR("煙の年齢", "Smoke age"), TR("煙の分類", "Category") }; for (int32 i = 0; i < 8; i++) Db->AddSlot(i % 3, i / 3)[ Button(Dn[i], [P, i] { P->Stage->DebugMode = i; }, [P, i] { return P->Stage->DebugMode == i; }, FText(), 6, 9) ];
	auto Q = SNew(SUniformGridPanel).SlotPadding(FMargin(1.5f)); const TCHAR* Qn[] = { TEXT("Low"), TEXT("Medium"), TEXT("High"), TEXT("Ultra") }; for (int32 i = 0; i < 4; i++) Q->AddSlot(i, 0)[ Button(T(Qn[i]), [P, i] { P->SetQuality(i); }, [P, i] { return P->Settings.Quality == i; }, FText(), 6, 9) ];
	return SNew(SBorder).BorderImage(Panel()).Padding(FMargin(12, 4, 12, 12))[ SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight()[ Head(TR("レイヤー", "Layers")) ] + SVerticalBox::Slot().AutoHeight()[ Gr ] + SVerticalBox::Slot().AutoHeight()[ Head(TR("表示", "View")) ] + SVerticalBox::Slot().AutoHeight()[ Db ] + SVerticalBox::Slot().AutoHeight()[ Head(TR("品質", "Quality")) ] + SVerticalBox::Slot().AutoHeight()[ Q ]
		+ SVerticalBox::Slot().AutoHeight()[ Head(TR("フレーム時間 (線: 16.7 / 33.3 ms)", "Frame time (lines: 16.7 / 33.3 ms)")) ] + SVerticalBox::Slot().AutoHeight()[ SNew(SMCGraph).Owner(P) ] + SVerticalBox::Slot().AutoHeight().Padding(2, 9, 0, 0)[ SNew(STextBlock).Text_Lambda([this] { return StatsText; }).Font(Mono(8)).ColorAndOpacity(FLinearColor(.74f, .82f, .92f)).LineHeightPercentage(1.15f) ] ];
}

TSharedRef<SWidget> SMCUi::PhotoPanel()
{
	AMCController* P = C.Get(); auto Sl = [&](const FText& L, TFunction<float()> G, TFunction<void(float)> S, float A, float B, const TCHAR* Fm) { return SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight()[ SNew(SHorizontalBox) + SHorizontalBox::Slot().FillWidth(1)[ Txt(L, Font("Regular", 10)) ] + SHorizontalBox::Slot().AutoWidth()[ Txt(TAttribute<FText>::CreateLambda([G, F = FString(Fm)] { return T(FString::Printf(TEXT("%.1f%s"), G(), *F)); }), Mono(8), FSlateColor(Dim)) ] ] + SVerticalBox::Slot().AutoHeight().Padding(0, 3, 0, 9)[ SNew(SSlider).Style(Sld()).IsFocusable(false).Value_Lambda([=] { return (G() - A) / (B - A); }).OnValueChanged_Lambda([=](float V) { S(A + V * (B - A)); }) ]; };
	return SNew(SBorder).BorderImage(Panel()).Padding(16).Visibility_Lambda([this] { return C.IsValid() && C->bPhoto && !C->bPhotoClean && C->bHud && !C->bMenu ? EVisibility::Visible : EVisibility::Collapsed; })[ SNew(SBox).WidthOverride(250)[ SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 12)[ Txt(TR("フォトモード", "Photo mode"), Font("Bold", 13)) ]
		+ SVerticalBox::Slot().AutoHeight()[ Sl(TR("画角", "Field of view"), [P] { return float(P->Rig.Now.Fov); }, [P](float V) { P->Rig.FovOffset = V - (P->Rig.View == EMCView::Trail ? 74 : 60); }, 12, 110, TEXT("°")) ]
		+ SVerticalBox::Slot().AutoHeight()[ Sl(TR("傾き", "Roll"), [P] { return P->PhotoRoll; }, [P](float V) { P->PhotoRoll = FMath::Abs(V) < 1 ? 0 : V; }, -45, 45, TEXT("°")) ]
		+ SVerticalBox::Slot().AutoHeight()[ Sl(TR("露出", "Exposure"), [P] { return P->PhotoExposure; }, [P](float V) { P->PhotoExposure = V; }, -3, 3, TEXT(" EV")) ]
		+ SVerticalBox::Slot().AutoHeight()[ Sl(TR("ピント距離 (0 = 自動)", "Focus (0 = auto)"), [P] { return P->PhotoFocus; }, [P](float V) { P->PhotoFocus = V < 2 ? 0 : V; }, 0, 400, TEXT(" m")) ]
		+ SVerticalBox::Slot().AutoHeight()[ Sl(TR("ボケ", "Blur"), [P] { return P->Settings.Dof; }, [P](float V) { P->Settings.Dof = V; }, 0, 1, TEXT("")) ]
		+ SVerticalBox::Slot().AutoHeight()[ Sl(TR("魚眼", "Fisheye"), [P] { return P->Settings.Fisheye; }, [P](float V) { P->Settings.Fisheye = V; }, 0, .5f, TEXT("")) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 5)[ Button(TR("撮影 (P)", "Take picture (P)"), [P] { P->Screenshot(); }, nullptr, FText(), 10, 11, true) ]
		+ SVerticalBox::Slot().AutoHeight()[ Button(TR("終了 (F)", "Leave (F)"), [P] { P->Settings.Fisheye = 0; P->SetPhoto(false); }) ] ] ];
}

TSharedRef<SWidget> SMCUi::Menu()
{
	AMCController* P = C.Get(); auto Bool = [&](const FText& L, bool* V, TFunction<void()> Then = nullptr) { return Row(L, SNew(SBox).WidthOverride(76)[ Button(TAttribute<FText>::CreateLambda([this, V] { return *V ? TR("オン", "On") : TR("オフ", "Off"); }), [P, V, Then] { *V = !*V; if (Then) Then(); P->SaveSettings(); }, [V] { return *V; }) ]); };
	auto Sl = [&](const FText& L, float* V, float A, float B) { return Row(L, SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ SNew(SBox).WidthOverride(170)[ SNew(SSlider).Style(Sld()).IsFocusable(false).Value_Lambda([=] { return (*V - A) / (B - A); }).OnValueChanged_Lambda([=](float X) { *V = A + X * (B - A); }).OnMouseCaptureEnd_Lambda([P] { P->SaveSettings(); }) ] ] + SHorizontalBox::Slot().AutoWidth().Padding(8, 0, 0, 0)[ SNew(SBox).WidthOverride(38)[ Txt(TAttribute<FText>::CreateLambda([V] { return T(FString::Printf(TEXT("%.2f"), *V)); }), Mono(8), FSlateColor(Dim)) ] ]); };
	auto Col = [](std::initializer_list<TSharedRef<SWidget>> W) { auto B = SNew(SVerticalBox); for (const auto& X : W) B->AddSlot().AutoHeight().Padding(0, 4)[ X ]; return B; }; FMCSettings& S = P->Settings;
	auto Qual = SNew(SHorizontalBox); const TCHAR* Qn[] = { TEXT("Low"), TEXT("Medium"), TEXT("High"), TEXT("Ultra") }; for (int32 i = 0; i < 4; i++) Qual->AddSlot().AutoWidth().Padding(2, 0, 0, 0)[ Button(T(Qn[i]), [P, i] { P->SetQuality(i); P->SaveSettings(); }, [P, i] { return P->Settings.Quality == i; }) ];
	auto Lim = SNew(SHorizontalBox); for (int32 V : { 0, 30, 60, 120 }) Lim->AddSlot().AutoWidth().Padding(2, 0, 0, 0)[ Button(V ? T(FString::FromInt(V)) : TR("なし", "None"), [P, V] { P->Settings.FpsLimit = V; P->SaveSettings(); }, [P, V] { return P->Settings.FpsLimit == V; }) ];
	auto Keys = SNew(SVerticalBox); auto Key = [&](const TCHAR* K, const FText& D) { Keys->AddSlot().AutoHeight().Padding(0, 3)[ SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth()[ SNew(SBox).WidthOverride(190)[ Txt(T(K), Mono(9), FSlateColor(Amber)) ] ] + SHorizontalBox::Slot().FillWidth(1)[ Txt(D, Font("Regular", 10)) ] ]; };
	Key(TEXT("Space"), TR("再生 / 一時停止", "Play / pause")); Key(TEXT("Left / Right"), TR("1フレーム移動（Shift: 1秒、Ctrl: 5秒）", "One frame (Shift: 1 s, Ctrl: 5 s)")); Key(TEXT("PageUp / PageDown"), TR("前 / 次の章", "Previous / next chapter")); Key(TEXT(", / .   Backspace"), TR("再生速度、逆再生", "Speed, reverse")); Key(TEXT("1 - 6   R"), TR("カメラ選択、演出カメラに戻る", "Choose camera, back to the film")); Key(TEXT("W A S D  Q E"), TR("移動、下降 / 上昇（Shift: 速く、Ctrl: ゆっくり）", "Move, down / up (Shift: fast, Ctrl: slow)")); Key(TEXT("Drag / Wheel"), TR("見回す / 速度・距離（Alt+ホイール: 画角）", "Look / speed or distance (Alt+wheel: zoom)")); Key(TEXT("Z / X"), TR("傾ける（水平維持オフのとき）", "Roll (with level horizon off)")); Key(TEXT("H   F2"), TR("UI表示、モード切り替え", "Show interface, switch mode")); Key(TEXT("P   F   B"), TR("撮影、フォトモード、ブックマーク", "Picture, photo mode, bookmark")); Key(TEXT("C   L   F11"), TR("画風、ループ、全画面", "Style, loop, full screen")); Key(TEXT("Gamepad"), TR("左: 移動、右: 視点、LT/RT: 上下、A: 再生、B: カメラ、LB/RB: 章", "Left: move, right: look, LT/RT: down/up, A: play, B: camera, LB/RB: chapter"));
	const FText Tabs[] = { TR("画質", "Picture"), TR("カメラ", "Camera"), TR("音", "Sound"), TR("操作", "Controls") }; auto Tab = SNew(SHorizontalBox); for (int32 i = 0; i < 4; i++) Tab->AddSlot().AutoWidth().Padding(0, 0, 4, 0)[ Button(Tabs[i], [this, i] { MenuTab = i; }, [this, i] { return MenuTab == i; }, FText(), 16, 11) ];
	return SNew(SBorder).BorderImage(Fill()).BorderBackgroundColor(FLinearColor(0, 0, 0, .35f)).HAlign(HAlign_Center).VAlign(VAlign_Center).Visibility_Lambda([this] { return C.IsValid() && C->bMenu ? EVisibility::Visible : EVisibility::Collapsed; })
	[ SNew(SBorder).BorderImage(PanelSolid()).Padding(26)[ SNew(SBox).WidthOverride(620)[ SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 14)[ Tab ]
		+ SVerticalBox::Slot().AutoHeight()[ SNew(SBox).HeightOverride(430)[ SNew(SWidgetSwitcher).WidgetIndex_Lambda([this] { return MenuTab; })
			+ SWidgetSwitcher::Slot()[ Col({ Row(TR("品質", "Quality"), Qual), Bool(TR("重いときに自動で下げる", "Lower automatically when slow"), &S.bAutoQuality), Row(TR("上限FPS", "Frame limit"), Lim), Bool(TR("垂直同期", "Vertical sync"), &S.bVSync), Bool(TR("モーションブラー", "Motion blur"), &S.bMotionBlur), Bool(TR("光の点滅を抑える", "Reduce flashes"), &S.bReduceFlash), Sl(TR("光のにじみ", "Bloom"), &S.Bloom, 0, 2), Sl(TR("フィルム粒子", "Film grain"), &S.Grain, 0, 1), Sl(TR("周辺減光", "Vignette"), &S.Vignette, 0, 2), Sl(TR("色収差", "Colour fringe"), &S.Chromatic, 0, 2) }) ]
			+ SWidgetSwitcher::Slot()[ Col({ Bool(TR("画面の揺れ", "Camera shake"), &S.bShake), Bool(TR("自由カメラを水平に保つ", "Keep the free camera level"), &S.bHorizonLock), Bool(TR("上下を反転", "Invert vertical look"), &S.bInvertY), Sl(TR("視点の感度", "Look speed"), &S.MouseSpeed, .1f, 4), Sl(TR("移動の速さ", "Move speed"), &S.MoveSpeed, .1f, 8), Sl(TR("被写界深度", "Depth of field"), &S.Dof, 0, 1), Bool(TR("章に移動したら再生する", "Play after a chapter jump"), &S.bKeepPlayingOnJump), Bool(TR("鑑賞中にUIを自動で隠す", "Hide controls while watching"), &S.bAutoHide) }) ]
			+ SWidgetSwitcher::Slot()[ Col({ Sl(TR("全体", "Master"), &S.Master, 0, 1), Sl(TR("音楽", "Music"), &S.Music, 0, 1), Sl(TR("効果音", "Effects"), &S.Sfx, 0, 1), Sl(TR("風", "Wind"), &S.Ambient, 0, 1), Bool(TR("左右の定位", "Positional sound"), &S.bSpatial) }) ]
			+ SWidgetSwitcher::Slot()[ Keys ] ] ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 14, 0, 0)[ SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 6, 0)[ Button(T(P->En() ? TEXT("日本語") : TEXT("English")), [P] { P->Settings.bEnglish = !P->Settings.bEnglish; P->SaveSettings(); }, nullptr, FText(), 14) ] + SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 6, 0)[ Button(TR("全画面 (F11)", "Full screen (F11)"), [P] { P->ToggleFullscreen(); }, nullptr, FText(), 14) ] + SHorizontalBox::Slot().AutoWidth()[ Button(TR("このアプリについて", "About"), [P] { P->bMenu = false; P->bAbout = true; }, nullptr, FText(), 14) ]
			+ SHorizontalBox::Slot().FillWidth(1)[ SNew(SBox) ] + SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 6, 0)[ Button(TR("アプリを終了", "Quit"), [P] { P->Quit(); }, nullptr, FText(), 14) ] + SHorizontalBox::Slot().AutoWidth()[ Button(TR("閉じる", "Close"), [P] { P->bMenu = false; }, nullptr, T(TEXT("Esc")), 20, 10, true) ] ] ] ] ];
}

TSharedRef<SWidget> SMCUi::About()
{
	AMCController* P = C.Get(); const bool E = P->En(); auto Rows = [](const TArray<MCBuildInfo::FRow>& R) { auto B = SNew(SVerticalBox); for (const auto& X : R) B->AddSlot().AutoHeight().Padding(0, 4)[ SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth()[ SNew(SBox).WidthOverride(170)[ Txt(T(X.Key), Font("Regular", 10), FSlateColor(Dim)) ] ] + SHorizontalBox::Slot().FillWidth(1)[ Txt(T(X.Value), Font("Regular", 10)) ] ]; return B; };
	auto Live = SNew(SVerticalBox); { const TArray<MCBuildInfo::FRow> R0 = MCBuildInfo::Runtime(E, FIntPoint(0, 0)); for (int32 i = 0; i < R0.Num(); i++) Live->AddSlot().AutoHeight().Padding(0, 4)[ SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth()[ SNew(SBox).WidthOverride(170)[ Txt(T(R0[i].Key), Font("Regular", 10), FSlateColor(Dim)) ] ] + SHorizontalBox::Slot().FillWidth(1)[ Txt(TAttribute<FText>::CreateLambda([E, i] { static TArray<MCBuildInfo::FRow> K; static double Tm = 0; const double N = FPlatformTime::Seconds(); if (N - Tm > .5) { K = MCBuildInfo::Runtime(E, FMCRenderer::GetStats().Internal); Tm = N; } return K.IsValidIndex(i) ? T(K[i].Value) : FText(); }), Font("Regular", 10)) ] ]; }
	auto Content = [this, P, E]() -> FText { if (!P->Stage) return FText(); const auto& S = P->Stage->Stats(); const FMCStats R = FMCRenderer::GetStats(); return T(E ? FString::Printf(TEXT("Trails in the film        %d\nSmoke puffs in the film   %d\nLight segments            %d\nSparks                    %d\nBursts                    %d\nChoreography bake         %.2f s\n\nTrails at this moment     %d\nCraft at this moment      %d\nSmoke puffs alive         %u\nSmoke puffs drawn         %u\nSeed                      %u"), S.TotalTracks, S.TotalPuffs, S.TotalSegments, S.TotalSparks, S.Blasts, S.BakeSeconds, S.AliveTracks, S.Craft, R.Alive, R.Drawn, FMCShow::Seed) : FString::Printf(TEXT("全編の軌跡数       %d\n全編の煙粒数       %d\n光跡セグメント数   %d\n火花数             %d\n爆発数             %d\n振付の生成時間     %.2f s\n\n現在の軌跡数       %d\n現在の機体数       %d\n生存中の煙粒       %u\n描画中の煙粒       %u\nシード             %u"), S.TotalTracks, S.TotalPuffs, S.TotalSegments, S.TotalSparks, S.Blasts, S.BakeSeconds, S.AliveTracks, S.Craft, R.Alive, R.Drawn, FMCShow::Seed)); };
	const FText Tabs[] = { TR("ビルド", "Build"), TR("実行環境", "Runtime"), TR("構造", "Architecture"), TR("内容", "Content") }; auto Tab = SNew(SHorizontalBox); for (int32 i = 0; i < 4; i++) Tab->AddSlot().AutoWidth().Padding(0, 0, 4, 0)[ Button(Tabs[i], [this, i] { AboutTab = i; }, [this, i] { return AboutTab == i; }, FText(), 14, 11) ];
	return SNew(SBorder).BorderImage(Fill()).BorderBackgroundColor(FLinearColor(0, 0, 0, .35f)).HAlign(HAlign_Center).VAlign(VAlign_Center).Visibility_Lambda([this] { return C.IsValid() && C->bAbout ? EVisibility::Visible : EVisibility::Collapsed; })
	[ SNew(SBorder).BorderImage(PanelSolid()).Padding(26)[ SNew(SBox).WidthOverride(700)[ SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[ Txt(T(TEXT("MISSILE CIRCUS")), Font("Bold", 20, 120)) ] + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 16)[ Txt(T(TEXT("BEYOND THE SKY")), Font("Light", 11, 320), FSlateColor(Amber)) ] + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 12)[ Tab ]
		+ SVerticalBox::Slot().AutoHeight()[ SNew(SBox).HeightOverride(300)[ SNew(SWidgetSwitcher).WidgetIndex_Lambda([this] { return AboutTab; }) + SWidgetSwitcher::Slot()[ Rows(MCBuildInfo::Build(E)) ] + SWidgetSwitcher::Slot()[ Live ] + SWidgetSwitcher::Slot()[ Rows(MCBuildInfo::Architecture(E)) ] + SWidgetSwitcher::Slot()[ SNew(STextBlock).Text_Lambda(Content).Font(Mono(10)).ColorAndOpacity(White).LineHeightPercentage(1.35f) ] ] ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 12, 0, 0)[ SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 6, 0)[ Button(TR("診断情報をコピー", "Copy diagnostics"), [P] { P->ExportDiagnostics(true); }, nullptr, FText(), 14) ] + SHorizontalBox::Slot().AutoWidth()[ Button(TR("JSONで保存", "Save as JSON"), [P] { P->ExportDiagnostics(false); }, nullptr, FText(), 14) ] + SHorizontalBox::Slot().FillWidth(1)[ SNew(SBox) ] + SHorizontalBox::Slot().AutoWidth()[ Button(TR("閉じる", "Close"), [P] { P->bAbout = false; }, nullptr, T(TEXT("Esc")), 20, 10, true) ] ] ] ] ];
}

TSharedRef<SWidget> SMCUi::Title()
{
	AMCController* P = C.Get(); auto Chs = SNew(SHorizontalBox); const auto& Ch = FMCShow::Chapters(); for (int32 i = 0; i < Ch.Num(); i++) Chs->AddSlot().AutoWidth().Padding(0, 0, 4, 0)[ Button(T(FString(P->En() ? Ch[i].En : Ch[i].Ja)), [P, i] { P->StartFilm(FMCShow::Chapters()[i].Start); }, nullptr, FText(), 11, 10) ];
	return SNew(SOverlay).Visibility_Lambda([this] { return C.IsValid() && C->bTitle && !C->bMenu && !C->bAbout ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(84, 0, 0, 84)[ SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[ Txt(T(TEXT("MISSILE CIRCUS")), Font("Black", 58, 40)) ] + SVerticalBox::Slot().AutoHeight().Padding(4, 0, 0, 30)[ Txt(T(TEXT("BEYOND THE SKY")), Font("Light", 19, 460), FSlateColor(FLinearColor(1.f, .74f, .42f))) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0, 0, 0, 14)[ SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 8, 0)[ SNew(SBox).HeightOverride(46).MinDesiredWidth(190)[ Button(TAttribute<FText>::CreateLambda([this] { return C->bReady ? TR("上映する", "Play the film") : TR("準備中", "Preparing"); }), [P] { P->StartFilm(0); }, nullptr, T(TEXT("Space")), 28, 14, true) ] ] + SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 8, 0)[ SNew(SBox).HeightOverride(46)[ Button(TR("自由に見て回る", "Explore"), [P] { P->StartFilm(20); P->SetUi(EMCUi::Explore); P->SetView(EMCView::Orbit); }, nullptr, FText(), 20, 12) ] ] + SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 8, 0)[ SNew(SBox).HeightOverride(46)[ Button(TR("設定", "Settings"), [P] { P->bMenu = true; }, nullptr, FText(), 20, 12) ] ] + SHorizontalBox::Slot().AutoWidth()[ SNew(SBox).HeightOverride(46)[ Button(T(P->En() ? TEXT("日本語") : TEXT("English")), [P] { P->Settings.bEnglish = !P->Settings.bEnglish; P->SaveSettings(); }, nullptr, FText(), 16, 12) ] ] ]
			+ SVerticalBox::Slot().AutoHeight()[ Chs ] ];
}
TSharedRef<SWidget> SMCUi::ToastBox() { return SAssignNew(ToastW, SBorder).BorderImage(Chip()).Padding(FMargin(16, 9)).Visibility(EVisibility::HitTestInvisible)[ Txt(TAttribute<FText>::CreateLambda([this] { return C.IsValid() ? T(C->Toast) : FText(); }), Font("Bold", 11)) ]; }

void SMCUi::Refresh(double Now)
{
	const float Dt = FMath::Min(float(Now - Time), .1f); Time = Now; if (bLang != C->Settings.bEnglish) { bLang = C->Settings.bEnglish; ChildSlot[ Build() ]; }
	const bool bShow = !(C->Ui == EMCUi::Film && C->Settings.bAutoHide && C->Clock.bPlaying && Now - C->LastInput > 2.6); Alpha = FMath::FInterpConstantTo(Alpha, bShow ? 1.f : 0.f, Dt, bShow ? 7.f : 2.5f); Chrome->SetRenderOpacity(Alpha); Card->SetRenderOpacity(CardAlpha()); ToastW->SetRenderOpacity(!C->bPhotoClean ? FMath::Clamp(float((C->ToastUntil - Now) * 4), 0.f, 1.f) : 0.f); C->bShowMouseCursor = bShow || C->bMenu || C->bAbout || C->bTitle;
	if (Now >= NextFps)
	{
		NextFps = Now + .3; const FMCFrameStats& F = C->Frames; Fps = F.HasValue() ? T(FString::Printf(TEXT("%.1f FPS  |  %.1f ms"), F.GetFps(), F.GetMs())) : T(TEXT("-- FPS  |  -- ms")); bSlow = F.HasValue() && F.GetFps() < 30; FpsSub = T(MCBuildInfo::Overlay2(C->En(), C->Settings.Quality)); const auto R = F.Recent(); const FMCStats S = FMCRenderer::GetStats();
		Detail = T(FString::Printf(TEXT("GPU %.1f  Render %.1f  Game %.1f ms\n1%% low %.1f FPS  p95 %.1f ms\nInternal %dx%d"), F.GpuMs, F.RenderMs, F.GameMs, R.Low1Fps, R.P95, S.Internal.X, S.Internal.Y));
		if (C->Stage) { const auto& K = C->Stage->Stats(); const FVector P = C->Rig.Now.P; StatsText = T(C->En() ? FString::Printf(TEXT("Trails       %d / %d\nSmoke alive  %u\nSmoke drawn  %u (limit cut %u)\nSmoke buffer %dx%d\nCloud buffer %dx%d\nAltitude     %.0f m\nShot         %d\nSound drift  %.0f ms"), K.ShownTracks, K.TotalTracks, S.Alive, S.Drawn, S.Dropped, S.Smoke.X, S.Smoke.Y, S.Cloud.X, S.Cloud.Y, P.Z, C->Rig.Now.Shot + 1, C->Clock.bPlaying ? C->Music->DriftMs() : 0.f) : FString::Printf(TEXT("軌跡         %d / %d\n煙粒 生存    %u\n煙粒 描画    %u（上限超過 %u）\n煙バッファ   %dx%d\n雲バッファ   %dx%d\n高度         %.0f m\nショット     %d\n音のずれ     %.0f ms"), K.ShownTracks, K.TotalTracks, S.Alive, S.Drawn, S.Dropped, S.Smoke.X, S.Smoke.Y, S.Cloud.X, S.Cloud.Y, P.Z, C->Rig.Now.Shot + 1, C->Clock.bPlaying ? C->Music->DriftMs() : 0.f)); }
	}
	if (Now >= NextSlow && C->Ui == EMCUi::Explore) { NextSlow = Now + .25; FillTargets(); FillBookmarks(); }
}
