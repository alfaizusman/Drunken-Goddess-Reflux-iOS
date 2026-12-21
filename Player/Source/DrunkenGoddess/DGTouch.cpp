#include "DGTouch.h"
#include "DGHaptics.h"
#include "DGLauncher.h"
#include "DGUI.h"
#include "DGMod.h"
#include "DGDirector.h"
#include "DGSearch.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Widget.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SConstraintCanvas.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SViewport.h"
#include "Widgets/Text/STextBlock.h"

static const float Dead = 14; // points of a 1080 line picture: a tap may wander by Dead
// The look of the controls, as the game's logo (the launcher's layout editor draws the same, IOS/DGLauncher.mm)
static const FLinearColor Pink(1, .33f, .66f), Cream(1, .94f, .97f), Plum(.10f, .03f, .12f);

/** The sizes, places, opacity and look speed chosen in the launcher (defaults elsewhere): read once the game has begun. */
void FDGTouch::Load()
{
	if (bLoaded) return; bLoaded = true;
	R = 130 * DGLauncher::Int("StickSize", 100) / 100.f; MR = 46 * DGLauncher::Int("MenuSize", 100) / 100.f; Alpha = DGLauncher::Int("Opacity", 80) / 100.f; LookMul = DGLauncher::Int("LookSpeed", 100) / 100.f;
	bFixed = DGLauncher::Int("StickFixed", 0) != 0;
	Home = FVector2D(DGLauncher::Num("StickX", DGLauncher::StickX), DGLauncher::Num("StickY", DGLauncher::StickY)); MenuP = FVector2D(DGLauncher::Num("MenuX", DGLauncher::MenuX), DGLauncher::Num("MenuY", DGLauncher::MenuY));
}
static const FSlateBrush* Disc(FLinearColor Fill, float Rad, FLinearColor Line = FLinearColor::Transparent, float W = 0)
{
	static TArray<TUniquePtr<FSlateRoundedBoxBrush>> Keep; Keep.Add(MakeUnique<FSlateRoundedBoxBrush>(Fill, Rad, Line, W)); return Keep.Last().Get();
}
static TSharedRef<SWidget> Circle(const FSlateBrush* B, float Rad) { return SNew(SBox).WidthOverride(Rad * 2).HeightOverride(Rad * 2)[SNew(SImage).Image(B)]; }
static TSharedRef<SWidget> Glyph(const TCHAR* S, float Size, FLinearColor C = Cream) { return SNew(STextBlock).Text(FText::FromString(S)).Font(FCoreStyle::GetDefaultFontStyle("Bold", FMath::RoundToInt(Size))).ColorAndOpacity(C).Justification(ETextJustify::Center); }
TSharedRef<SWidget> FDGTouch::Round(TSharedRef<SWidget> Icon, float Rad)
{
	const float G = Rad * .22f;
	return SNew(SBox).WidthOverride((Rad + G) * 2).HeightOverride((Rad + G) * 2)
		[
			SNew(SOverlay)
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[Circle(Disc(Pink.CopyWithNewOpacity(.10f), Rad + G), Rad + G)]
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[Circle(Disc(Pink.CopyWithNewOpacity(.20f), Rad + G * .5f), Rad + G * .5f)]
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[Circle(Disc(Plum.CopyWithNewOpacity(.5f), Rad, Pink.CopyWithNewOpacity(.95f), 3), Rad)]
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[Icon]
		];
}
TSharedRef<SWidget> FDGTouch::BackIcon(float Rad) { return Round(SNew(SBox).Padding(FMargin(0, 0, Rad * .12f, Rad * .1f))[Glyph(TEXT("\u2039"), Rad * 1.15f)], Rad); }

FDGTouch& FDGTouch::Get() { static FDGTouch T; return T; }
bool FDGTouch::On()
{
#if PLATFORM_ANDROID || PLATFORM_IOS
	return !UDGUI::bPad;
#else
	static const bool b = FParse::Param(FCommandLine::Get(), TEXT("DGTouch")); return b && !UDGUI::bPad;
#endif
}
bool FDGTouch::Area(UDGUI* U, FVector2D& TL, FVector2D& Size, float& Scale)
{
	UGameViewportClient* V = U && U->GetGameInstance() ? U->GetGameInstance()->GetGameViewportClient() : nullptr; TSharedPtr<SViewport> W = V ? V->GetGameViewportWidget() : nullptr; if (!W) return false;
	const FGeometry& G = W->GetTickSpaceGeometry(); TL = FVector2D(G.LocalToAbsolute(FVector2f::ZeroVector)); Size = FVector2D(G.LocalToAbsolute(FVector2f(G.GetLocalSize()))) - TL;
	Scale = FMath::Min(Size.X / 1920, Size.Y / 1080); return Scale > 0;
}
bool FDGTouch::Down(UDGUI* U, const FPointerEvent& E)
{
	UDGDirector* D = U->Director(); FVector2D TL, Sz; float S; if (!D || !D->Walking() || U->InputLocked() || !Area(U, TL, Sz, S)) return false;
	FFinger F; F.From = F.At = FVector2D(E.GetScreenSpacePosition()); F.T = FPlatformTime::Seconds(); const FVector2D P = F.From - TL;
	auto Has = [this](int32 J) { for (auto& X : Fingers) if (X.Value.Job == J) return true; return false; };
	Load(); const FVector2D HomeAt = Home * Sz;
	if (FVector2D::Distance(P, MenuP * Sz) < MR * 1.4f * S) F.Job = Menu;
	else if (bFixed && !Has(Walk) && FVector2D::Distance(P, HomeAt) < R * 1.5f * S) { F.Job = Walk; F.From = TL + HomeAt; } // fixed: pushed from where it stands
	else if (!bFixed && P.X < Sz.X * .42f && !Has(Walk)) F.Job = Walk;
	else if (!Has(Look)) F.Job = Look;
	Fingers.Add(E.GetPointerIndex(), F); return true;
}
bool FDGTouch::Move(UDGUI* U, const FPointerEvent& E)
{
	FFinger* F = Fingers.Find(E.GetPointerIndex()); if (!F) return false;
	FVector2D TL, Sz; float S; if (!Area(U, TL, Sz, S)) return true;
	const FVector2D Now(E.GetScreenSpacePosition()), By = Now - F->At; F->At = Now; const FVector2D Off = (Now - F->From) / S; if (Off.Size() > Dead) F->bMoved = true;
	if (F->Job == Walk) { const FVector2D V = (Off / R).GetClampedToMaxSize(1); Stick = V.Size() < .15 ? FVector2D::ZeroVector : FVector2D(-V.Y, V.X); }
	// a swipe across half the screen turns by about a quarter at the default sensitivity (mouse counts x .07 x 2.25)
	if (F->Job == Look && F->bMoved) U->Moved += By / S * .6 * LookMul;
	return true;
}
bool FDGTouch::Up(UDGUI* U, const FPointerEvent& E)
{
	FFinger F; if (!Fingers.RemoveAndCopyValue(E.GetPointerIndex(), F)) return false;
	if (F.Job == Walk) Stick = FVector2D::ZeroVector;
	if (!F.bMoved && FPlatformTime::Seconds() - F.T < .4 && U->Director() && U->Director()->Walking()) { if (F.Job == Menu) { DGHaptics::Firm(); U->HandleKey(EKeys::Tab, false); } else U->Director()->Key(EKeys::LeftMouseButton); }
	return true;
}
/** Fingers still down when a dialogue or menu comes up belong to nothing any more, but must not press anything in it either. */
void FDGTouch::Reset(UDGUI*) { for (auto& F : Fingers) F.Value.Job = Nothing; Stick = FVector2D::ZeroVector; }

bool FDGTouch::Over(const UWidget* W) { return W && (W->IsHovered() || (On() && W->GetCachedGeometry().IsUnderLocation(Get().Last))); }
bool FDGTouch::Pointer(UDGUI* U, FVector2D& P) const { FVector2D TL, Sz; float S; if (!Area(U, TL, Sz, S) || Last.X < -1e5) return false; P = (Last - TL) / S; return true; }

void FDGTouch::Draw(UDGUI* U)
{
	UGameViewportClient* V = U && U->GetGameInstance() ? U->GetGameInstance()->GetGameViewportClient() : nullptr; TSharedPtr<SViewport> Vp = V ? V->GetGameViewportWidget() : nullptr; if (!Vp) return;
	const bool b = On() && U->Director() && U->Director()->Walking();
	if (!b) { if (View) View->SetVisibility(EVisibility::Collapsed); if (!Stick.IsZero() || Fingers.Num()) Reset(U); return; }
	if (!View || Host.Pin() != Vp)
	{
		Host = Vp; Load(); const float K = R / 130;
		// the ring: a stitched circle with a cross at each side; the knob: pink, with her cross-eyed look in the middle
		TSharedRef<SConstraintCanvas> Marks = SNew(SConstraintCanvas);
		for (const FVector2D& A : { FVector2D(.5, .07), FVector2D(.93, .5), FVector2D(.5, .93), FVector2D(.07, .5) }) Marks->AddSlot().Anchors(FAnchors(A.X, A.Y)).Alignment(FVector2D(.5, .5)).AutoSize(true)[Glyph(TEXT("+"), 20 * K, Cream.CopyWithNewOpacity(.8f))];
		TSharedRef<SWidget> Ring = Round(SNew(SBox).WidthOverride(R * 2).HeightOverride(R * 2)[SNew(SOverlay)
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[Circle(Disc(FLinearColor::Transparent, R * .72f, Cream.CopyWithNewOpacity(.22f), 1), R * .72f)]
			+ SOverlay::Slot()[Marks]], R);
		const float KR = 48 * K;
		TSharedRef<SWidget> Knob = SNew(SBox).WidthOverride(KR * 2.6f).HeightOverride(KR * 2.6f)[SNew(SOverlay)
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[Circle(Disc(Pink.CopyWithNewOpacity(.22f), KR * 1.3f), KR * 1.3f)]
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[Circle(Disc(Pink.CopyWithNewOpacity(.92f), KR, Cream.CopyWithNewOpacity(.95f), 2.5f), KR)]
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[Circle(Disc(Plum.CopyWithNewOpacity(.92f), KR * .62f), KR * .62f)]
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(FMargin(0, 0, 0, KR * .08f))[Glyph(TEXT("+"), 30 * K)]];
		TSharedRef<SVerticalBox> Bars = SNew(SVerticalBox); const FSlateBrush* Bar = Disc(Cream.CopyWithNewOpacity(.95f), MR * .05f);
		for (int32 I = 0; I < 3; ++I) Bars->AddSlot().AutoHeight().Padding(0, MR * .085f)[SNew(SBox).WidthOverride(MR * .8f).HeightOverride(MR * .1f)[SNew(SImage).Image(Bar)]];
		SAssignNew(View, SOverlay).Visibility(EVisibility::HitTestInvisible).RenderOpacity(Alpha)
		+ SOverlay::Slot()[SNew(SConstraintCanvas)
			+ SConstraintCanvas::Slot().Anchors(FAnchors(0, 0)).Alignment(FVector2D(.5, .5)).AutoSize(true).Offset(TAttribute<FMargin>::CreateLambda([this, U] { return Place(U, false); }))[Ring]
			+ SConstraintCanvas::Slot().Anchors(FAnchors(0, 0)).Alignment(FVector2D(.5, .5)).AutoSize(true).Offset(TAttribute<FMargin>::CreateLambda([this, U] { return Place(U, true); }))[Knob]
			+ SConstraintCanvas::Slot().Anchors(FAnchors(MenuP.X, MenuP.Y)).Alignment(FVector2D(.5, .5)).AutoSize(true)[Round(Bars, MR)]];
		V->AddViewportWidgetContent(View.ToSharedRef(), 45);
	}
	View->SetVisibility(EVisibility::HitTestInvisible);
}
/** Where ring and knob are drawn: under the thumb, or waiting where the launcher's layout put them. */
FMargin FDGTouch::Place(UDGUI* U, bool bKnob) const
{
	FVector2D TL, Sz; float S; if (!Area(U, TL, Sz, S)) return FMargin(0); FVector2D P = Home * Sz / S, K = FVector2D::ZeroVector;
	for (auto& F : Fingers) if (F.Value.Job == Walk) { P = (F.Value.From - TL) / S; K = ((F.Value.At - F.Value.From) / S).GetClampedToMaxSize(R); }
	if (bKnob) P += K; return FMargin(P.X, P.Y, 0, 0);
}
