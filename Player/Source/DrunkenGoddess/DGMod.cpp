// The test menu. Everything here goes through the game's own rules and scenes, so what it starts behaves as it does in play.
#include "DGMod.h"
#include "DGPlatform.h"
#include "DGDirector.h"
#include "DGFemme.h"
#include "DGSearch.h"
#include "DGStage.h"
#include "DGUI.h"
#include "Camera/CameraActor.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateTypes.h"
#include "Brushes/SlateColorBrush.h"
#include "UObject/UObjectIterator.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SMultiLineEditableTextBox.h"
#include "Widgets/Layout/SDPIScaler.h"
#include "Engine/Engine.h"
#include "DGLua.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"
using namespace dgr;

FDGMod& FDGMod::Get() { static FDGMod M; return M; }
UDGDirector* FDGMod::D() const { return UI.IsValid() ? UI->Director() : nullptr; }
void FDGMod::Init(UDGUI* U) { UI = U; FParse::Value(FCommandLine::Get(), TEXT("DGModTab="), Tab); /* tests: the tab the menu opens on */ bSafe = U && U->Settings && U->Settings->bModSafe; Ticker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FDGMod::Tick)); }
void FDGMod::Safe(bool b) { bSafe = b; if (UI.IsValid() && UI->Settings) { UI->Settings->bModSafe = b; UI->SaveSettings(); } }
void FDGMod::Exit() { FTSTicker::GetCoreTicker().RemoveTicker(Ticker); Panel.Reset(); Info.Reset(); UI.Reset(); const FDGMod Fresh; bFly = bNoclip = bCam = bDirty = bSober = bReveal = bHideHud = bInfo = bScript = false; bLook = bCel = bFog = bDrunk = true; Result = LookLevel = 0; Time = 1; FlySpeed = Fresh.FlySpeed; }

// ---------------------------------------------------------------- keys
FVector FDGMod::Drive(const FRotator& V) const
{
	if (!UI.IsValid() || Open()) return FVector::ZeroVector; const UDGUI* U = UI.Get(); auto Is = [U](FKey A, FKey B) { return U->Held.Contains(A) || U->Held.Contains(B) ? 1.f : 0.f; };
	const float F = Is(EKeys::W, EKeys::Up) - Is(EKeys::S, EKeys::Down) + U->Axis(EKeys::Gamepad_LeftY), R = Is(EKeys::D, EKeys::Right) - Is(EKeys::A, EKeys::Left) + U->Axis(EKeys::Gamepad_LeftX), Z = Is(EKeys::SpaceBar, EKeys::Gamepad_RightTrigger) - Is(EKeys::C, EKeys::Gamepad_LeftTrigger);
	const FRotationMatrix M(V); return (M.GetScaledAxis(EAxis::X) * F + M.GetScaledAxis(EAxis::Y) * R + FVector(0, 0, Z)).GetClampedToMaxSize(1) * Is(EKeys::LeftShift, EKeys::RightShift) * 2 + (M.GetScaledAxis(EAxis::X) * F + M.GetScaledAxis(EAxis::Y) * R + FVector(0, 0, Z)).GetClampedToMaxSize(1);
}
bool FDGMod::Wheel(float X)
{
	const UDGDirector* W = D(); if (!W || Open() || !(bCam || ((bFly || bNoclip) && W->Walking()))) return false;
	FlySpeed = FMath::Clamp(FlySpeed * FMath::Pow(1.2f, X), 40.f, 4000.f); return true;
}
bool FDGMod::Key(const FKey& K, bool bRepeat)
{
	UDGDirector* W = D(); if (!W || bKilled) return false;
	if (K == EKeys::M || K == EKeys::F1) { if (!bRepeat) Show(!Open()); return true; }
	if (Open()) { if (K == EKeys::Escape && !bRepeat) Show(false); return true; }
	if (bCam) { if (!bRepeat && (K == EKeys::B || K == EKeys::Escape)) { bCam = false; UI->Mouse(); } return true; }
	if (!W->Walking()) return false;
	if (K == EKeys::V) { if (!bRepeat) { bFly = !(bFly || bNoclip); bNoclip = false; } return true; }
	if (K == EKeys::N) { if (!bRepeat) bNoclip = !bNoclip; return true; }
	return (bFly || bNoclip) && K == EKeys::SpaceBar; // up, not "take"
}

// ---------------------------------------------------------------- every frame, also while the game stands still
void FDGMod::Frozen(float T) { Time = T; }
bool FDGMod::Tick(float Dt)
{
	UDGDirector* W = D(); if (!W || !W->GetWorld() || !W->GetWorld()->HasBegunPlay()) return true;
	Fps = FMath::Lerp(Fps, 1 / FMath::Max(Dt, .001f), .05f);
	if (!FMath::IsNearlyEqual(UGameplayStatics::GetGlobalTimeDilation(W), FMath::Max(Time, .0001f), .00001f)) UGameplayStatics::SetGlobalTimeDilation(W, FMath::Max(Time, .0001f));
	if (bCam && !W->Running()) { bCam = false; UI->Mouse(); }
	if (bCam && !Open())
	{
		if (UI->Captured()) { CamRot.Yaw += UI->Moved.X * .25f; CamRot.Pitch = FMath::Clamp(CamRot.Pitch - UI->Moved.Y * .25f, -89.f, 89.f); } UI->Moved = FVector2D::ZeroVector;
		CamRot.Yaw += UI->Axis(EKeys::Gamepad_RightX) * 120 * Dt; CamRot.Pitch = FMath::Clamp(CamRot.Pitch + UI->Axis(EKeys::Gamepad_RightY) * 120 * Dt, -89.f, 89.f);
		CamAt += Drive(CamRot) * FlySpeed * Dt;
	}
	UI->Mouse(); // every frame: it also takes the mouse back when it got lost
	const bool bMatch = W->Mode == UDGDirector::EMode::Match;
	if (bSober && bMatch && G.p_alc) { G.p_alc = 0; W->HudNumbers(); }
	if (bReveal && bMatch) for (int32 I = 0; I < 3 && I < W->Glass.Num(); ++I) if (IsValid(W->Glass[I]) && !G.glass[I].known && !G.glass[I].removed) { G.glass[I].known = true; W->GlassLook(I); }
	// the interface stays there and usable, it is only not drawn
	static bool bWas = false; const bool bHide = bHideHud && !Open(); if (bHide || bWas) for (TObjectIterator<UDGScreen> It; It; ++It) if (It->IsInViewport()) It->SetColorAndOpacity(FLinearColor(1, 1, 1, bHide ? 0 : 1)); bWas = bHide;
	if (bInfo != Info.IsValid()) if (UGameViewportClient* V = W->GetWorld()->GetGameViewport())
	{
		if (!bInfo) { V->RemoveViewportWidgetContent(Info.ToSharedRef()); Info.Reset(); }
		else
		{
			Info = SNew(SBox).HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(12).Visibility(EVisibility::HitTestInvisible)[SNew(SDPIScaler).DPIScale_Lambda([] { return Scale(); })[SNew(STextBlock).Justification(ETextJustify::Right).Font(FCoreStyle::GetDefaultFontStyle("Regular", 13)).ShadowOffset(FVector2D(1, 1)).Text_Lambda([this]
			{
				const UDGDirector* Q = D(); const APlayerController* PC = Q ? UGameplayStatics::GetPlayerController(Q, 0) : nullptr; if (!PC || !PC->PlayerCameraManager) return FText(); const FVector P = PC->PlayerCameraManager->GetCameraLocation(); const FRotator R = PC->PlayerCameraManager->GetCameraRotation();
				return FText::FromString(FString::Printf(TEXT("%.0f pictures a second\nplace %.0f  %.0f  %.0f\nturn %.0f  tilt %.0f\nlevel %d, round %d, turn %d\nyou %d of %d, Femme %d of %d\ncoins %d, lives %d, speed x%.2g%s"), Fps, P.X, P.Y, P.Z, R.Yaw, R.Pitch, G.level, G.round, G.turn, G.p_alc, G.p_max, G.f_alc, G.f_max, G.coins, G.lives, Time, bDirty ? TEXT("\nnot saving") : TEXT("")));
			})]];
			V->AddViewportWidgetContent(Info.ToSharedRef(), 9000);
		}
	}
	return true;
}

// ---------------------------------------------------------------- starting parts of the game
void FDGMod::Changed() { bDirty = true; if (UDGDirector* W = D()) if (W->Hud0) W->HudNumbers(); }
void FDGMod::Ready()
{
	bDirty = true; UDGDirector* W = D(); const bool bIn = W->Running() && W->Mode != UDGDirector::EMode::None;
	UGameplayStatics::SetGamePaused(W, false); if (Time <= 0) Time = 1; bCam = false; bScript = false; Result = 0;
	if (!bIn && G.p_level < 1 && !W->LoadRun(false)) W->NewGame(UI->Progress->Difficulty);
	W->Stop(); UI->CloseAll(); UI->LockInput(false); UI->ShowWorld(true);
}
void FDGMod::Start(int32 N) { UDGDirector* W = D(); Show(false); W->bRunning = true; W->Next = (UDGDirector::ENext)N; W->Spawn(W->Main(false), TEXT("main")); }
void FDGMod::Walk(bool bWin)
{
	Ready(); if (G.lives < 1) G.lives = 1; if (!G.p_max) round_start(); G.last_p_alc = FMath::Max(G.last_p_alc, 15); G.in_room = false; search_begin(bWin); G.search_win = bWin; G.where = 1; Start((int32)UDGDirector::ENext::SearchResume);
}
void FDGMod::Script(const FString& N) { Ready(); Show(false); bScript = true; D()->BeginScript(N); }
void FDGMod::Place(const FVector& At, float Yaw, bool bRoom)
{
	UDGDirector* W = D(); if (W->Mode != UDGDirector::EMode::Search || !IsValid(W->Walker)) { Note = TEXT("First choose \"Walk around the bar\"."); return; }
	bDirty = true; G.in_room = bRoom; W->Walker->Put(At, true, FRotator(0, Yaw, 0), true); Show(false);
}
/** The game as it is now becomes the save being played, test menu changes and all; autosaving goes on from here. */
void FDGMod::SaveNow()
{
	UDGDirector* W = D(); if (!W || G.p_level < 1) { Note = TEXT("There is no game to save yet."); Show(false); Show(true); return; }
	W->Sync(); UDGProgress* P = UI->Progress; P->bStarted = true; W->Snap(G.challenge ? P->RunChallenge : P->Run);
	if (!UI->SaveForced()) { Note = TEXT("It could not be saved."); Show(false); Show(true); return; }
	bDirty = false; const bool bMatch = W->Mode == UDGDirector::EMode::Match;
	Note = FString::Printf(TEXT("Saved to %s%s."), *UI->ActiveSave(), bMatch ? TEXT(" (a match starts again from its first turn)") : TEXT("")); Show(false); Show(true);
}
void FDGMod::OwnSave()
{
	UDGDirector* W = D(); W->Stop(); UGameplayStatics::SetGamePaused(W, false); UI->ReloadProgress(); bDirty = bSober = bReveal = bFly = bNoclip = bCam = bScript = false; mod_free = false; Result = LookLevel = 0; Time = 1; G = game_t{}; Show(false); UI->GoTitle();
}

// ---------------------------------------------------------------- the panel
namespace
{
	typedef TFunction<void()> FDo; typedef TFunction<bool()> FOn; typedef TFunction<FString()> FSay;
	const FLinearColor Pink(.78f, .03f, .22f), Dark(.012f, .006f, .012f, .93f), Grey(.075f, .05f, .07f);
	FSlateFontInfo Letter(int32 Size, bool bBold = false) { return FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size); }
	const FButtonStyle& Style(bool bOn)
	{
		static const FButtonStyle S[2] = { FButtonStyle().SetNormal(FSlateColorBrush(Grey)).SetHovered(FSlateColorBrush(FLinearColor(.2f, .08f, .14f))).SetPressed(FSlateColorBrush(Pink)).SetNormalPadding(0).SetPressedPadding(0), FButtonStyle().SetNormal(FSlateColorBrush(Pink)).SetHovered(FSlateColorBrush(FLinearColor(.95f, .12f, .34f))).SetPressed(FSlateColorBrush(Grey)).SetNormalPadding(0).SetPressedPadding(0) };
		return S[bOn];
	}
	TSharedRef<SWidget> Btn(const FString& T, FDo F, FOn On = nullptr, FSay Say = nullptr)
	{
		// two buttons in one place: the pink one is shown while the thing is on
		auto One = [&](bool bOn) { return SNew(SButton).ButtonStyle(&Style(bOn)).IsFocusable(false).ContentPadding(FMargin(11, 6)).Visibility_Lambda([On, bOn] { return (On && On()) == bOn ? EVisibility::Visible : EVisibility::Collapsed; }).OnClicked_Lambda([F] { F(); return FReply::Handled(); })
			[SNew(STextBlock).Font(Letter(12)).ColorAndOpacity(FLinearColor::White).Text_Lambda([T, Say] { return FText::FromString(Say ? Say() : T); })]; };
		return SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth()[One(false)] + SHorizontalBox::Slot().AutoWidth()[One(true)];
	}
	TSharedRef<SWrapBox> Row(TSharedRef<SVerticalBox> B, const FString& Title = FString())
	{
		if (!Title.IsEmpty()) B->AddSlot().AutoHeight().Padding(0, 14, 0, 5)[SNew(STextBlock).Font(Letter(12, true)).ColorAndOpacity(FLinearColor(1, .42f, .6f)).Text(FText::FromString(Title))];
		TSharedRef<SWrapBox> W = SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(6, 6)); B->AddSlot().AutoHeight().Padding(0, 2)[W]; return W;
	}
	void Put(const TSharedRef<SWrapBox>& W, const TSharedRef<SWidget>& X) { W->AddSlot()[X]; }
	/** "-  coins 120  +" */
	void Count(const TSharedRef<SWrapBox>& W, FSay Say, TFunction<void(int32)> Add, const FString& Less = TEXT("−"), const FString& More = TEXT("+"))
	{
		W->AddSlot()[SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth()[Btn(Less, [Add] { Add(-1); })]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(9, 0)[SNew(SBox).MinDesiredWidth(150).HAlign(HAlign_Center)[SNew(STextBlock).Font(Letter(12)).Text_Lambda([Say] { return FText::FromString(Say()); })]]
			+ SHorizontalBox::Slot().AutoWidth()[Btn(More, [Add] { Add(1); })]];
	}
	void Words(TSharedRef<SVerticalBox> B, const FString& T) { B->AddSlot().AutoHeight().Padding(0, 4)[SNew(STextBlock).Font(Letter(11)).AutoWrapText(true).ColorAndOpacity(FLinearColor(.62f, .56f, .6f)).Text(FText::FromString(T))]; }
	FString Nice(FString S, const TCHAR* Cut) { S.RemoveFromStart(Cut); return S.Replace(TEXT("_"), TEXT(" ")); }
}
void FDGMod::Show(bool b)
{
	UDGDirector* W = D(); if (!W) return; UGameViewportClient* V = W->GetWorld() ? W->GetWorld()->GetGameViewport() : nullptr;
	if (b) { Note.Reset(); if (G.p_level < 1) W->LoadRun(false); Build(); if (Panel && V) V->AddViewportWidgetContent(Panel.ToSharedRef(), 10000); }
	// a button of the panel may be what closes it, so it lives on until that click is over
	else if (Panel) { TSharedPtr<SWidget> Old = Panel; if (V) V->RemoveViewportWidgetContent(Old.ToSharedRef()); Panel.Reset(); UI->After(.1f, [Old] {}); }
	UI->Held.Reset(); UI->Moved = FVector2D::ZeroVector; UI->Mouse();
}
/** Phones draw at the screen's own size, so the menu is enlarged to what it was on 720 lines: big enough for fingers. -DGTButton: the same elsewhere, for testing. */
float FDGMod::Scale()
{
	static const bool bOn = DG_PHONE || FParse::Param(FCommandLine::Get(), TEXT("DGTButton")); if (!bOn || !GEngine || !GEngine->GameViewport) return 1;
	FVector2D S(0, 0); GEngine->GameViewport->GetViewportSize(S); return S.Y > 720 ? S.Y / 720 : 1;
}
void FDGMod::Build()
{
	static const FSlateColorBrush Back(Dark), None(FLinearColor::Transparent); static const TCHAR* Names[] = { TEXT("Move"), TEXT("Match"), TEXT("Items"), TEXT("Story"), TEXT("Picture"), TEXT("Saves"), TEXT("Scripts") };
	TSharedRef<SHorizontalBox> Tabs = SNew(SHorizontalBox); TSharedRef<SVerticalBox> Page = SNew(SVerticalBox);
	for (int32 I = 0; I < 7; ++I) Tabs->AddSlot().AutoWidth().Padding(0, 0, 6, 0)[Btn(Names[I], [this, I] { Tab = I; Show(false); Show(true); }, [this, I] { return Tab == I; })];
	if (Tab == 0) PageMove(Page); else if (Tab == 1) PageMatch(Page); else if (Tab == 2) PageItems(Page); else if (Tab == 3) PageStory(Page); else if (Tab == 4) PageLook(Page); else if (Tab == 5) PageSaves(Page); else PageScripts(Page);
	SAssignNew(Panel, SOverlay)
		+ SOverlay::Slot()[SNew(SBorder).BorderImage(&None)] // clicks beside the panel do not reach the game
		+ SOverlay::Slot().HAlign(HAlign_Left)[SNew(SDPIScaler).DPIScale_Lambda([] { return Scale(); })[SNew(SBox).WidthOverride(620)[SNew(SBorder).BorderImage(&Back).Padding(22)[SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[SNew(SHorizontalBox) + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[SNew(STextBlock).Font(Letter(20, true)).Text(FText::FromString(TEXT("Test menu")))] + SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 6, 0)[Btn(TEXT("Remove test menu (until restart)"), [this] { Show(false); bKilled = true; bFly = bNoclip = bCam = false; Frozen(1); if (UI.IsValid()) UI->Mouse(); })] + SHorizontalBox::Slot().AutoWidth()[Btn(TEXT("Close (M)"), [this] { Show(false); })]]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 12)[Tabs]
			+ SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Font(Letter(12)).AutoWrapText(true).ColorAndOpacity(FLinearColor(1, .75f, .3f)).Visibility_Lambda([this] { return bSafe || !Note.IsEmpty() ? EVisibility::Visible : EVisibility::Collapsed; }).Text_Lambda([this] { return FText::FromString(!Note.IsEmpty() ? Note : FString(TEXT("Safe mode is on: nothing is saved. \"Save now\" still saves."))); })]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 6, 0)[Btn(TEXT("Save now"), [this] { SaveNow(); })] + SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 6, 0)[Btn(TEXT("Safe mode: no saving"), [this] { Safe(!bSafe); Note.Reset(); }, [this] { return bSafe; })] + SHorizontalBox::Slot().AutoWidth()[SNew(SBox).Visibility_Lambda([this] { return bSafe && bDirty ? EVisibility::Visible : EVisibility::Collapsed; })[Btn(TEXT("Back to my own save (title screen)"), [this] { OwnSave(); })]]]
			+ SVerticalBox::Slot().FillHeight(1)[SNew(SScrollBox) + SScrollBox::Slot().Padding(0, 0, 10, 0)[Page]]]]]];
}
void FDGMod::PageMove(TSharedRef<SVerticalBox> B)
{
	TSharedRef<SWrapBox> R = Row(B, TEXT("On foot"));
	Put(R, Btn(TEXT("Fly (V)"), [this] { bFly = !bFly; if (!bFly) bNoclip = false; }, [this] { return bFly || bNoclip; }));
	Put(R, Btn(TEXT("Noclip: through walls (N)"), [this] { bNoclip = !bNoclip; }, [this] { return bNoclip; }));
	Put(R, Btn(TEXT("Walk around the bar"), [this] { Walk(true); })); Put(R, Btn(TEXT("Walk around after a loss"), [this] { Walk(false); }));
	R = Row(B, TEXT("Any time")); Put(R, Btn(TEXT("Free camera (B ends it)"), [this]
	{
		UDGDirector* W = D(); if (!W->Running() || W->Mode == UDGDirector::EMode::None) { Note = TEXT("Start a match, a scene or a walk first."); return; }
		bCam = !bCam; if (bCam && IsValid(W->Cam)) { CamAt = W->Cam->GetActorLocation(); CamRot = W->Cam->GetActorRotation(); CamRot.Roll = 0; } Show(false);
	}, [this] { return bCam; }));
	Put(R, Btn(TEXT("Put me where the camera is"), [this] { UDGDirector* W = D(); const bool b = bCam && W->Mode == UDGDirector::EMode::Search && IsValid(W->Walker); if (!b) { Note = TEXT("This needs the free camera, and you on foot."); return; } const FVector At = CamAt - FVector(0, 0, 90); W->Walker->Put(At, true, CamRot, true); bCam = false; Show(false); }));
	R = Row(B); Count(R, [this] { return FString::Printf(TEXT("flying speed %.0f"), FlySpeed); }, [this](int32 S) { FlySpeed = FMath::Clamp(FlySpeed * (S > 0 ? 1.5f : 1 / 1.5f), 40.f, 4000.f); });
	Words(B, TEXT("W A S D to fly where you look, Space up, C down, Shift three times as fast, mouse wheel for the speed."));
	R = Row(B, TEXT("Go to")); Put(R, Btn(TEXT("Counter"), [this] { Place(FVector(0, 0, 95), -90, false); })); Put(R, Btn(TEXT("Gramophone"), [this] { Place(FVector(-200, 0, 95), -150, false); })); Put(R, Btn(TEXT("Femme's door"), [this] { Place(FVector(-156, -289, 96), 180, false); })); Put(R, Btn(TEXT("Femme's room"), [this] { Place(FVector(-320, -355, 95), 180, true); })); Put(R, Btn(TEXT("Restroom"), [this] { Place(FVector(-1380, -590, -460), -45, false); }));
	R = Row(B, TEXT("Speed of the game")); static const float S[] = { 0, .1f, .25f, .5f, 1, 2, 4 }; for (float X : S) Put(R, Btn(X > 0 ? FString::Printf(TEXT("x%g"), X) : FString(TEXT("Stand still")), [this, X] { Frozen(X); }, [this, X] { return Time == X; }));
	Words(B, TEXT("You can still fly while the game stands still. Voices and films keep their own speed."));
}
void FDGMod::PageMatch(TSharedRef<SVerticalBox> B)
{
	const int32 Match = (int32)UDGDirector::ENext::Match; TSharedRef<SWrapBox> R = Row(B, TEXT("Start a match"));
	for (int32 L = 1; L <= 4; ++L) Put(R, Btn(FString::Printf(TEXT("Level %d"), L), [this, L, Match] { Ready(); G.challenge = false; G.level = L; G.level_wins = 0; G.round = 1; G.level_approved = G.level_advanced = false; if (L < 2) G.keys &= ~K_SILVER; if (L < 3) G.keys &= ~K_GOLD; G.hand_n = 0; G.lives = FMath::Max(G.lives, 1); Start(Match); }, [L] { return G.level == L && !G.challenge; }));
	Put(R, Btn(TEXT("99 showdowns"), [this, Match] { Ready(); D()->NewChallenge(); Start(Match); }, [] { return G.challenge; })); Put(R, Btn(TEXT("99 showdowns: 10 rounds on"), [this, Match] { Ready(); if (!G.challenge) D()->NewChallenge(); challenge_skip(10); Start(Match); })); Put(R, Btn(TEXT("Same match again"), [this, Match] { Ready(); Start(Match); }));
	R = Row(B, TEXT("End it now")); static const TCHAR* E[] = { TEXT("I win"), TEXT("I lose"), TEXT("Draw"), TEXT("Overkill") }; for (int32 I = 0; I < 4; ++I) Put(R, Btn(E[I], [this, I, Match] { Ready(); Result = I + 1; Start(Match); }));
	R = Row(B, TEXT("Intoxication")); Count(R, [] { return FString::Printf(TEXT("you %d of %d"), G.p_alc, G.p_max); }, [this](int32 S) { G.p_alc = FMath::Clamp(G.p_alc + S * 5, 0, FMath::Max(G.p_max - 1, 0)); Changed(); }, TEXT("−5"), TEXT("+5")); Count(R, [] { return FString::Printf(TEXT("Femme %d of %d"), G.f_alc, G.f_max); }, [this](int32 S) { G.f_alc = FMath::Clamp(G.f_alc + S * 5, 0, FMath::Max(G.f_max - 1, 0)); Changed(); }, TEXT("−5"), TEXT("+5"));
	Put(R, Btn(TEXT("Me: one sip left"), [this] { G.p_alc = FMath::Max(G.p_max - 1, 0); Changed(); })); Put(R, Btn(TEXT("Femme: one sip left"), [this] { G.f_alc = FMath::Max(G.f_max - 1, 0); Changed(); })); Put(R, Btn(TEXT("I never get drunk"), [this] { bSober = !bSober; bDirty = true; }, [this] { return bSober; }));
	R = Row(B, TEXT("Cards and glasses")); Put(R, Btn(TEXT("Show what is in the glasses"), [this] { bReveal = !bReveal; bDirty = true; }, [this] { return bReveal; })); Put(R, Btn(TEXT("Cards need no intoxication"), [this] { mod_free = !mod_free; bDirty = true; }, [] { return mod_free; })); Put(R, Btn(TEXT("Empty my hand"), [this] { G.hand_n = 0; Changed(); }));
	R = Row(B); for (int32 I = 0; I < 4; ++I) Put(R, Btn(FString::Printf(TEXT("All cards rank %d"), I + 1), [this, I] { CardRank = I; for (int8_t& X : G.rank) X = I; Changed(); }, [this, I] { return CardRank == I; }));
	R = Row(B, TEXT("Put a card in my hand (10 at most; seen when the hand is opened next)")); for (int32 C = 0; C < C_COUNT; ++C) Put(R, Btn(ANSI_TO_TCHAR(cards[C].name), [this, C] { if (G.hand_n >= HAND_MAX) { Note = TEXT("The hand is full."); return; } add_card(C, CardRank, 0); Changed(); }, nullptr, [C] { int32 N = 0; for (int32 I = 0; I < G.hand_n; ++I) N += G.hand[I].type == C; const FString S = ANSI_TO_TCHAR(cards[C].name); return N ? FString::Printf(TEXT("%s  x%d"), *S, N) : S; }));
}
void FDGMod::PageItems(TSharedRef<SVerticalBox> B)
{
	TSharedRef<SWrapBox> R = Row(B, TEXT("Counts"));
	Count(R, [] { return FString::Printf(TEXT("coins %d"), G.coins); }, [this](int32 S) { G.coins = FMath::Clamp(G.coins + S * 100, 0, 99999); Changed(); }, TEXT("−100"), TEXT("+100")); Count(R, [] { return FString::Printf(TEXT("lives %d"), G.lives); }, [this](int32 S) { G.lives = FMath::Clamp(G.lives + S, 0, 3); Changed(); });
	Count(R, [] { return FString::Printf(TEXT("souls I can still take %d"), G.searches); }, [this](int32 S) { G.searches = FMath::Clamp(G.searches + S, 0, 99); G.max_searches = FMath::Max(G.max_searches, G.searches); Changed(); });
	Count(R, [] { return FString::Printf(TEXT("my LEVEL %d"), G.p_level); }, [this](int32 S) { G.p_level = FMath::Clamp(G.p_level + S, 1, UDGProgress::MaxLevel()); G.xp = UDGProgress::XPFor(G.p_level, G.difficulty); Changed(); });
	R = Row(B, TEXT("Keys")); static const struct { const TCHAR* N; uint8 Bit; } K[] = { { TEXT("Silver key"), K_SILVER }, { TEXT("Gold key"), K_GOLD }, { TEXT("Goddess fragment"), K_FRAGMENT } };
	for (const auto& X : K) { const uint8 Bit = X.Bit; Put(R, Btn(X.N, [this, Bit] { G.keys ^= Bit; G.keys_ever |= G.keys; Changed(); }, [Bit] { return (G.keys & Bit) != 0; })); }
	Put(R, Btn(TEXT("Femme lets me into level 4"), [this] { G.level_approved = !G.level_approved; Changed(); }, [] { return G.level_approved; }));
	R = Row(B, TEXT("Found out")); Put(R, Btn(TEXT("All notes"), [this] { G.memos = 0xFFFF; G.tip_lust = true; Changed(); }, [] { return G.memos == 0xFFFF; })); Put(R, Btn(TEXT("All paintings"), [this] { G.paintings = 7; Changed(); }, [] { return G.paintings == 7; })); Put(R, Btn(TEXT("All endings"), [this] { G.endings |= 0x7FE; Changed(); }, [] { return (G.endings & 0x7FE) == 0x7FE; })); Put(R, Btn(TEXT("99 showdowns on the title screen"), [this] { UI->Progress->bChallengeUnlocked = true; bDirty = true; }, [this] { return UI.IsValid() && UI->Progress->bChallengeUnlocked; }));
	R = Row(B, TEXT("Give me a soul (click again for another)")); for (int32 S = 0; S < SOUL_COUNT; ++S) Put(R, Btn(ANSI_TO_TCHAR(souls[S].name), [this, S] { if (G.soul_n[S] < 99) ++G.soul_n[S]; if (souls[S].key) { G.keys |= souls[S].key; G.keys_ever |= G.keys; } G.hand_limit = hand_limit_calc(); Changed(); }, [S] { return G.soul_n[S] > 0; }, [S] { const FString N = UTF8_TO_TCHAR(souls[S].name); return G.soul_n[S] ? FString::Printf(TEXT("%s  x%d"), *N, G.soul_n[S]) : N; }));
	R = Row(B); Put(R, Btn(TEXT("Take all souls away"), [this] { FMemory::Memzero(G.soul_n); G.hand_limit = hand_limit_calc(); Changed(); }));
}
void FDGMod::PageStory(TSharedRef<SVerticalBox> B)
{
	TArray<FString> N[3]; if (const FJObj J = FDGData::LoadJson(TEXT("Scripts.json"))) for (const auto& P : J->Values) { const FString S(*P.Key); if (S.StartsWith(TEXT("CS_EVENT_END"))) N[0].Add(S); else if (S.StartsWith(TEXT("CS_EVENT_"))) N[1].Add(S); } if (const FJObj J = FDGData::LoadJson(TEXT("FamAnim.json"))) { const FJObj* A; if (J->TryGetObjectField(TEXT("anims"), A)) for (const auto& P : (*A)->Values) N[2].Add(FString(*P.Key)); }
	for (auto& L : N) L.Sort(); static const TCHAR* T[] = { TEXT("Endings"), TEXT("Scenes of the story"), TEXT("Femme's animations (start a match first; use Free camera or close this to see them)") };
	Words(B, TEXT("After a scene the game goes on where that scene leads, otherwise with a match."));
	for (int32 I = 0; I < 3; ++I)
	{
		TSharedRef<SWrapBox> R = Row(B, T[I]);
		for (const FString& S : N[I]) if (I < 2) Put(R, Btn(Nice(S, I ? TEXT("CS_EVENT_") : TEXT("CS_EVENT_END")), [this, S] { Script(S); }));
			else Put(R, Btn(Nice(S, TEXT("DA_FamAnim_")), [this, S] { UDGDirector* W = D(); if (W->Mode != UDGDirector::EMode::Match || !IsValid(W->Fem)) { Note = TEXT("Start a match first."); return; } W->Spawn(W->PlayFam(S, false, 0, true), TEXT("mod")); Show(false); }));
	}
}
void FDGMod::PageLook(TSharedRef<SVerticalBox> B)
{
	TSharedRef<SWrapBox> R = Row(B, TEXT("Switch parts of the picture off to compare"));
	auto T = [&R](const TCHAR* N, bool* P) { Put(R, Btn(N, [P] { *P = !*P; }, [P] { return *P; })); };
	T(TEXT("Colours of the level"), &bLook); T(TEXT("Shading and outlines of the bar"), &bCel); T(TEXT("Fog"), &bFog); T(TEXT("Dark edge and drunk waves"), &bDrunk);
	R = Row(B, TEXT("Show the colours of")); for (int32 I = 0; I < 5; ++I) Put(R, Btn(I ? FString::Printf(TEXT("Level %d"), I) : FString(TEXT("The level I am in")), [this, I] { LookLevel = I; }, [this, I] { return LookLevel == I; }));
	R = Row(B, TEXT("Low-memory mode (phones with about 4 GB; restart the app after changing it)")); static const TCHAR* Lw[] = { TEXT("By itself"), TEXT("On"), TEXT("Off") };
	for (int32 I = 0; I < 3; ++I) Put(R, Btn(Lw[I], [this, I] { UDGUI* U = D()->UI(); U->Settings->LowMemory = I; if (I != 1) U->Settings->LowTune = 0; U->SaveSettings(); Note = TEXT("Restart the app to use this."); }, [this, I] { return D()->UI()->Settings->LowMemory == I; }));
	R = Row(B, TEXT("Interface")); T(TEXT("Hide it while this menu is closed"), &bHideHud); T(TEXT("Show place, speed and numbers"), &bInfo);
}

void FDGMod::PageSaves(TSharedRef<SVerticalBox> B)
{
	UDGUI* U = UI.Get(); const FString Now = U->ActiveSave();
	TSharedRef<SWrapBox> R = Row(B, TEXT("New save"));
	Put(R, Btn(TEXT("New empty save"), [this] { const FString N = UI->SaveAdd(false); Note = N.IsEmpty() ? TEXT("It could not be made.") : N + TEXT(" was made: play it below."); Doomed.Reset(); Show(false); Show(true); }));
	Put(R, Btn(TEXT("Copy of the save being played"), [this] { const FString N = UI->SaveAdd(true); Note = N.IsEmpty() ? TEXT("It could not be made.") : N + TEXT(" is a copy of the save being played."); Doomed.Reset(); Show(false); Show(true); }));
	Words(B, TEXT("Playing another save puts the one being played away, as it was last saved, and goes back to the title screen."));
	for (const FString& N : U->SaveNames())
	{
		const bool bNow = N == Now; R = Row(B, bNow ? N + TEXT("  (being played)") : N); Words(B, U->SaveInfo(N)); R = Row(B);
		if (bNow) continue;
		Put(R, Btn(TEXT("Play this save"), [this, N] { if (!UI->SaveSwitch(N)) { Note = TEXT("The saves could not be swapped."); Show(false); Show(true); return; } Doomed.Reset(); OwnSave(); }));
		Put(R, Btn(Doomed == N ? TEXT("Sure? Delete it for good") : TEXT("Delete"), [this, N] { if (Doomed != N) { Doomed = N; Show(false); Show(true); return; } Doomed.Reset(); Note = UI->SaveRemove(N) ? N + TEXT(" was deleted.") : TEXT("It could not be deleted."); Show(false); Show(true); }, [this, N] { return Doomed == N; }));
	}
}

// ---------------------------------------------------------------- Lua scripts (DGLua)
bool FDGMod::LuaOk()
{
	if (!UI.IsValid() || !UI->Settings || UI->Settings->bLuaWarned) return true;
	if (!bLuaWarnShown) { bLuaWarnShown = true; FDGLua::Get().Print(TEXT("Nothing ran yet. If you trust this script, press again to run it.")); return false; }
	UI->Settings->bLuaWarned = true; UI->SaveSettings(); return true;
}
void FDGMod::PageScripts(TSharedRef<SVerticalBox> B)
{
	FDGLua& Lu = FDGLua::Get(); const TArray<FString> Files = Lu.Files();
	Words(B, TEXT("Lua 5.4 inside the running game: objects, properties, functions and assets through \"ue\" (README.txt in the folder lists it all). The .lua files come from ") + Lu.Folder());
	// part of the page from the start: a warning that appears on the first press moved the buttons away from under the finger
	if (UI.IsValid() && UI->Settings && !UI->Settings->bLuaWarned) B->AddSlot().AutoHeight().Padding(0, 4)[SNew(STextBlock).Font(Letter(12)).AutoWrapText(true).ColorAndOpacity(FLinearColor(1, .75f, .3f)).Text(FText::FromString(TEXT("A script can change anything in the running game and your saves. Only run scripts you wrote or trust; never ones a stranger tells you to run. The first time, press twice to run.")))];
	auto After = [this] { if (TSharedPtr<SScrollBox> O = LuaOut.Pin()) O->ScrollToEnd(); };
	TSharedRef<SWrapBox> R = Row(B, TEXT("Scripts in the folder"));
	for (const FString& F : Files) Put(R, Btn(F, [this, F, After] { if (LuaOk()) { FDGLua::Get().RunFile(F); After(); } }));
	Put(R, Btn(TEXT("Look again"), [this] { Show(false); Show(true); }));
	Row(B, TEXT("Type Lua and run it (an expression shows its value)"));
	B->AddSlot().AutoHeight().Padding(0, 2)[SNew(SBox).HeightOverride(150)[SNew(SMultiLineEditableTextBox).Font(FCoreStyle::GetDefaultFontStyle("Mono", 11)).AutoWrapText(true)
		.Text_Lambda([this] { return FText::FromString(Code); }).OnTextChanged_Lambda([this](const FText& T) { Code = T.ToString(); })]];
	R = Row(B); Put(R, Btn(TEXT("Run"), [this, After] { if (Code.TrimStartAndEnd().IsEmpty()) return; if (LuaOk()) { FDGLua::Get().Print(TEXT("> ") + Code.TrimStartAndEnd().Replace(TEXT("\n"), TEXT("\n  "))); FDGLua::Get().Run(Code, TEXT("typed"), true); After(); } }));
	Put(R, Btn(TEXT("Clear the box"), [this] { Code.Reset(); })); Put(R, Btn(TEXT("Clear the output"), [] { FDGLua::Get().Lines.Reset(); ++FDGLua::Get().Rev; }));
	Put(R, Btn(TEXT("Start Lua again"), [] { FDGLua::Get().Reset(); }));
	Row(B, TEXT("Output")); TSharedPtr<SScrollBox> Out;
	B->AddSlot().AutoHeight().Padding(0, 2)[SNew(SBox).HeightOverride(300)[SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox")).BorderBackgroundColor(FLinearColor(0, 0, 0, .55f)).Padding(8)[SAssignNew(Out, SScrollBox)
		+ SScrollBox::Slot()[SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Mono", 10)).AutoWrapText(true).ColorAndOpacity(FLinearColor(.85f, .95f, .85f)).Text_Lambda([] { return FText::FromString(FDGLua::Get().Text()); })]]]];
	LuaOut = Out; Out->ScrollToEnd();
}
