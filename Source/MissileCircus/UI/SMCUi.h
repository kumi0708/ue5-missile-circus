#pragma once
#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
class AMCController; class SOverlay; class SVerticalBox;

/** The whole interface. Built from code with vector shapes and the engine's own fonts. */
class SMCUi : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SMCUi) {} SLATE_ARGUMENT(AMCController*, Owner) SLATE_END_ARGS()
	void Construct(const FArguments& A);
	void Refresh(double Now);
private:
	TSharedRef<SWidget> Build(); TSharedRef<SWidget> FpsBox(); TSharedRef<SWidget> TitleCard(); TSharedRef<SWidget> Transport(); TSharedRef<SWidget> CameraDock(); TSharedRef<SWidget> ExplorePanel(); TSharedRef<SWidget> StudioPanel(); TSharedRef<SWidget> PhotoPanel(); TSharedRef<SWidget> Menu(); TSharedRef<SWidget> About(); TSharedRef<SWidget> Title(); TSharedRef<SWidget> ToastBox();
	void FillTargets(); void FillBookmarks(); bool Hud() const; float Scale() const;
	TWeakObjectPtr<AMCController> C; double Time = 0, NextFps = 0, NextSlow = 0; float Alpha = 1; FText Fps, FpsSub, Detail, StatsText; bool bSlow = false; int32 MenuTab = 0, AboutTab = 0; bool bLang = false; TSharedPtr<SVerticalBox> Targets, Marks; uint32 TargetKey = ~0u; int32 MarkCount = -1; TSharedPtr<SWidget> Chrome, Card, ToastW; TFunction<float()> CardAlpha;
};
