#include "DGUI.h"
#include "DGPlatform.h"
#include "DGHaptics.h"
#include "DGLauncher.h"
#include "DGPublic.h"
#include "DGAssets.h"
#include "Widgets/SWindow.h"
#include "GenericPlatform/GenericApplication.h"
#include "Engine/GameViewportClient.h"
#include "DGMod.h"
#include "DGLua.h"
#include "Widgets/Layout/SDPIScaler.h"
#include "HAL/IConsoleManager.h"
#include "DGTouch.h"
#include "DGMenus.h"
#include "DGMatchUI.h"
#include "DGDirector.h"
#include "DGSearch.h"
#include "Components/AudioComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SConstraintCanvas.h"
#include "Widgets/Text/STextBlock.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "Kismet/GameplayStatics.h"
#include "MediaPlayer.h"
#include "MediaSoundComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Sound/SoundWave.h"
#include "Containers/Ticker.h"

// the test menu's "T" button for touch screens (made in ADGGameMode::StartPlay)
static TWeakPtr<SWidget> GDGTButton;
static FDisplayMetrics Screen();
static bool OnTButton(const FPointerEvent& E) { const TSharedPtr<SWidget> B = GDGTButton.Pin(); return B.IsValid() && !FDGMod::Get().bKilled && B->GetTickSpaceGeometry().IsUnderLocation(E.GetScreenSpacePosition()); }

bool UDGUI::bPad = false;
/** Picture/test runs never read or write the player's own files. */
// -DGSave: a test run that does save, in slots of its own ("Test_...") so that the player's progress is never touched.
static const FString& Slot(const TCHAR* N) { static const bool b = FParse::Param(FCommandLine::Get(), TEXT("DGSave")); static FString S; S = (b ? TEXT("Test_") : TEXT("")) + FString(N); return S; }
static bool Testing() { static const bool b = FCString::Stristr(FCommandLine::Get(), TEXT("DGShot=")) != nullptr && !FParse::Param(FCommandLine::Get(), TEXT("DGSave")); return b; }

/** Sees keys before anything else, so menus work whatever has the focus. */
class FDGKeys : public IInputProcessor
{
public:
	TWeakObjectPtr<UDGUI> UI;
	virtual void Tick(const float, FSlateApplication&, TSharedRef<ICursor>) override {}
	virtual const TCHAR* GetDebugName() const override { return TEXT("DGKeys"); }
	virtual bool HandleKeyDownEvent(FSlateApplication& App, const FKeyEvent& E) override
	{
		UDGUI* U = UI.Get(); if (!U || !App.IsActive()) return false;
		{ const TSharedPtr<SWidget> Fw = App.GetKeyboardFocusedWidget(); if (Fw && Fw->GetType().ToString().Contains(TEXT("EditableText"))) return false; } // typing in a text box (the test menu's scripts): the keys are the box's
		UGameViewportClient* VC = U->GetGameInstance()->GetGameViewportClient();
		if (!VC || !VC->GetGameViewportWidget() || (GIsEditor && !VC->GetGameViewportWidget()->HasFocusedDescendants() && !VC->GetGameViewportWidget()->HasAnyUserFocus())) return false;
		U->Held.Add(E.GetKey()); return U->HandleKey(E.GetKey(), E.IsRepeat());
	}
	virtual bool HandleKeyUpEvent(FSlateApplication&, const FKeyEvent& E) override { if (UI.IsValid()) UI->Held.Remove(E.GetKey()); return false; }
	virtual bool HandleAnalogInputEvent(FSlateApplication&, const FAnalogInputEvent& E) override { if (UI.IsValid()) UI->Sticks.Add(E.GetKey(), E.GetAnalogValue()); return false; }
	virtual bool HandleMouseButtonUpEvent(FSlateApplication&, const FPointerEvent& E) override { if (OnTButton(E)) return false; return UI.IsValid() && FDGTouch::Get().Up(UI.Get(), E); }
	virtual bool HandleMouseButtonDownEvent(FSlateApplication& App, const FPointerEvent& E) override { if (OnTButton(E)) return false; if (E.IsTouchEvent()) UDGUI::bPad = false; FDGTouch::Get().Seen(E); if (UI.IsValid() && FDGTouch::On() && !FDGMod::Get().Busy() && FDGTouch::Get().Down(UI.Get(), E)) return true; if (UI.IsValid() && App.IsActive() && !UI->InputLocked() && !FDGMod::Get().Busy() && E.GetEffectingButton() == EKeys::LeftMouseButton) { if (UDGScreen* S = UI->Front(); S && S->Name == TEXT("WB_Boot")) S->OnKey(EKeys::LeftMouseButton); else UI->Director()->Key(EKeys::LeftMouseButton); } return false; }
	virtual bool HandleMouseWheelOrGestureEvent(FSlateApplication& App, const FPointerEvent& E, const FPointerEvent*) override { return App.IsActive() && FDGMod::Get().Wheel(E.GetWheelDelta()); }
	virtual bool HandleMouseMoveEvent(FSlateApplication& App, const FPointerEvent& E) override 
	{
		if (UI.IsValid() && FDGTouch::On()) return FDGTouch::Get().Move(UI.Get(), E);
		if (E.GetCursorDelta().IsNearlyZero() || !UI.IsValid()) return false;
		UDGUI::bPad = false; if (App.IsActive()) UI->Moved += FVector2D(E.GetCursorDelta());
		static const bool bTrace = FParse::Param(FCommandLine::Get(), TEXT("DGTrace")); if (bTrace) UE_LOG(LogTemp, Display, TEXT("DG: mouse %s, captured %d, capture held %d, precise %d"), *E.GetCursorDelta().ToString(), UI->Captured(), App.HasAnyMouseCaptor(), App.IsUsingHighPrecisionMouseMovment());
		return false;
	}
};

// ---------------------------------------------------------------- start
void UDGUI::Initialize(FSubsystemCollectionBase& C)
{
	Super::Initialize(C);
	DGRegisterMenus(); DGRegisterMatchUI(); DGRegisterSearch();
	if (!Testing()) Settings = Cast<UDGSettings>(UGameplayStatics::LoadGameFromSlot(Slot(TEXT("Settings")), 0));
	const bool bNew = !Settings;
	if (!Settings) Settings = NewObject<UDGSettings>(this);
	const TArray<int32> D = UDGSettings::Defaults();
	for (int32 I = Settings->V.Num(); I < D.Num(); ++I) Settings->V.Add(D[I]);
	// Phones: Unreal's phone profiles draw everything on a 720-line surface (r.MobileContentScaleFactor=1, "x 1280x720") and stretch it to the screen,
	// so a 1280-line screen got blurred menus, text and Femme and the Resolution list stopped at 720p (issue #8). 0 = the screen's own size; the
	// Resolution setting still decides how large the room itself is drawn (SetResolutionScaleValueEx below). Set "by console" so Android resizes the surface now.
	if (DG_PHONE) if (IConsoleVariable* Csf = IConsoleManager::Get().FindConsoleVariable(TEXT("r.MobileContentScaleFactor"))) if (Csf->GetFloat() != 0.f) { UE_LOG(LogTemp, Display, TEXT("DG: phone surface from scale %.2f to the screen's own size"), Csf->GetFloat()); Csf->Set(0.f, ECVF_SetByConsole); }
	// The room's size is a share of the surface, so it is worked out again when that changes: the first start had taken it from the 720 lines before the
	// change above and drew 864 instead of 576 lines (6 instead of 11 pictures a second on a Mali-G57). Folding phones change it too.
	if (DG_PHONE) FViewport::ViewportResizedEvent.AddWeakLambda(this, [this](FViewport*, uint32) { After(.1f, [this] { const int32 H = Screen().PrimaryDisplayHeight; if (Settings && H > 0 && H != SizedFor) { const TArray<int32> V = Settings->V; ApplySettings(V, Settings->Language); } }); });
	if (DG_PHONE && Settings->PhoneTune < 1) { Settings->PhoneTune = 1; Settings->V[(int32)EDGSet::Resolution] = D[(int32)EDGSet::Resolution]; Settings->V[(int32)EDGSet::FrameRate] = D[(int32)EDGSet::FrameRate]; } // phones set up before: once to the lighter resolution and 30 a second
	FDGAssets::LowChoice = Settings->LowMemory;
#if PLATFORM_IOS
	if (Settings->IosTune < 2) { Settings->IosTune = 2; Settings->LowTune = 0; for (EDGSet W : { EDGSet::Quality, EDGSet::Resolution, EDGSet::FrameRate }) Settings->V[(int32)W] = D[(int32)W]; } // once: the iOS defaults over the Android ones
#endif
	if (DG_PHONE && Settings->LowTune < 1 && FDGAssets::Low()) { Settings->LowTune = 1; Settings->V[(int32)EDGSet::Resolution] = 0; Settings->V[(int32)EDGSet::Quality] = 0; } // once; the player can still choose more
	if (!Testing()) Progress = Cast<UDGProgress>(UGameplayStatics::LoadGameFromSlot(Slot(TEXT("Progress")), 0));
	if (!Progress) Progress = NewObject<UDGProgress>(this);
	FString L = Settings->Language; FParse::Value(FCommandLine::Get(), TEXT("DGLang="), L);
	FDGData::SetLanguage(L.IsEmpty() ? TEXT("en") : L);
	if (!bNew && !GIsEditor) ApplySettings(Settings->V, Settings->Language);
	if (FSlateApplication::IsInitialized()) { Keys = MakeShared<FDGKeys>(); Keys->UI = this; FSlateApplication::Get().RegisterInputPreProcessor(Keys); }
	FDGMod::Get().Init(this); FDGLua::Get().Init(this);
}
void UDGUI::Deinitialize()
{
	FDGMod::Get().Exit();
	if (Keys && FSlateApplication::IsInitialized()) FSlateApplication::Get().UnregisterInputPreProcessor(Keys);
	Super::Deinitialize();
}
// Touch screens have no M key: a "T" button on the right edge opens and closes the test menu (-DGTButton shows it elsewhere, for testing)
static void AddTButton(UGameInstance* GI)
{
#if !DG_PHONE
	if (!FParse::Param(FCommandLine::Get(), TEXT("DGTButton"))) return;
#endif
	if (PLATFORM_IOS && !DGLauncher::Int("TestMenu", 0)) { FDGMod::Get().bKilled = true; return; } // iOS: only when the launcher's Test menu is on
	UGameViewportClient* V = GI ? GI->GetGameViewportClient() : nullptr; if (!V) return;
	TSharedRef<SWidget> Button = SNew(SBox).WidthOverride(72).HeightOverride(72)
		[
			SNew(SButton).ButtonColorAndOpacity(FLinearColor(0, 0, 0, .55f)).HAlign(HAlign_Center).VAlign(VAlign_Center)
			.OnClicked_Lambda([] { FDGMod::Get().Key(EKeys::M, false); return FReply::Handled(); })
			[ SNew(STextBlock).Text(FText::FromString(TEXT("T"))).Font(FCoreStyle::GetDefaultFontStyle("Bold", 28)).ColorAndOpacity(FLinearColor(1, .85f, .55f)) ]
		];
	GDGTButton = Button;
	V->AddViewportWidgetContent(SNew(SBox).Visibility_Lambda([] { return FDGMod::Get().bKilled ? EVisibility::Collapsed : EVisibility::SelfHitTestInvisible; }).HAlign(HAlign_Right).VAlign(VAlign_Center).Padding(FMargin(0, 0, 16, 0))[ SNew(SDPIScaler).DPIScale_Lambda([] { return FDGMod::Scale(); })[ Button ] ], 1000);
}

// iOS has no back button or gesture for apps (Android's becomes Escape in HandleKey): a "<" at the top left does what Escape does, wherever a screen
// is in front that is not the bar itself, the title, the start or the language choice. Only with fingers: a game pad has its own button.
static void AddBackButton(UDGUI* UI)
{
#if PLATFORM_IOS
	UGameViewportClient* V = UI && UI->GetGameInstance() ? UI->GetGameInstance()->GetGameViewportClient() : nullptr; if (!V || !DGLauncher::Int("BackButton", 1)) return; TWeakObjectPtr<UDGUI> W(UI);
	auto Shown = [W] {
		UDGUI* U = W.Get(); UDGScreen* S = U ? U->Front() : nullptr; if (!S || !FDGTouch::On() || FDGMod::Get().Open() || (U->Director() && U->Director()->Walking())) return EVisibility::Collapsed;
		static const TSet<FString> None = { TEXT("WB_MainGame"), TEXT("WB_SearchMode"), TEXT("WB_Boot"), TEXT("WB_Title"), TEXT("WB_LanguageSelect"), TEXT("WB_MainGame_BeforeStart_V2"), TEXT("DG_Pick") };
		return None.Contains(S->Name) ? EVisibility::Collapsed : EVisibility::SelfHitTestInvisible;
	};
	// where the launcher's layout editor put it, as large as chosen there, in the touch controls' look (DGTouch.cpp)
	const float Rad = 42 * DGLauncher::Int("BackSize", 100) / 100.f;
	TSharedRef<SWidget> Button = SNew(SButton).ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder")).ContentPadding(0)
		.OnClicked_Lambda([W] { if (UDGUI* U = W.Get()) { DGHaptics::Tap(); U->HandleKey(EKeys::Escape, false); } return FReply::Handled(); })
		[ FDGTouch::BackIcon(Rad) ];
	V->AddViewportWidgetContent(SNew(SConstraintCanvas).Visibility_Lambda(Shown).RenderOpacity(DGLauncher::Int("Opacity", 80) / 100.f)
		+ SConstraintCanvas::Slot().Anchors(FAnchors(DGLauncher::Num("BackX", DGLauncher::BackX), DGLauncher::Num("BackY", DGLauncher::BackY))).Alignment(FVector2D(.5, .5)).AutoSize(true)[Button], 20);
#endif
}

ADGGameMode::ADGGameMode() { DefaultPawnClass = APawn::StaticClass(); } // the usual one shows a grey ball
void ADGGameMode::StartPlay()
{
	if (FDGAssets::Public() && !FDGAssets::On())
	{
		// the public app without a usable pack: the engine's empty map with the import screen, before any of the bar starts
		if (!GetWorld()->GetMapName().EndsWith(TEXT("Entry"))) { UGameplayStatics::OpenLevel(this, TEXT("/Engine/Maps/Entry")); return; }
		Super::StartPlay(); TWeakObjectPtr<UWorld> W = GetWorld();
		// a free, visible pointer for the screen's buttons (the game's own set-up, which does this, hasn't run)
		if (APlayerController* PC = GetGameInstance()->GetFirstLocalPlayerController())
		{
			PC->bShowMouseCursor = true;
			FInputModeUIOnly M; M.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock); PC->SetInputMode(M);
		}
		FDGPublic::ShowImport(GetGameInstance(), [W] { if (W.IsValid()) UGameplayStatics::OpenLevel(W.Get(), TEXT("/Game/Maps/Bar")); });
		FDGPublic::CheckUpdate(GetGameInstance());
		return;
	}
	Super::StartPlay(); if (FDGAssets::Public()) FDGPublic::CheckUpdate(GetGameInstance());
	// iOS: the launcher is still open over the engine; the game begins once Play is pressed, with its choices
	TWeakObjectPtr<UGameInstance> GI(GetGameInstance());
	auto Go = [GI]
	{
		if (!GI.IsValid()) return; UDGUI* U = GI->GetSubsystem<UDGUI>();
		if (U) { if (PLATFORM_IOS) U->FromLauncher(); U->Begin(); }
		AddTButton(GI.Get()); AddBackButton(U);
	};
	if (!DGLauncher::Open()) Go();
	else FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Go](float) { if (DGLauncher::Open()) return true; Go(); return false; }), .05f);
}

void UDGUI::Begin()
{
	Stack.Reset(); bLocked = false;
	if (APlayerController* PC = GetGameInstance()->GetFirstLocalPlayerController())
	{
		PC->bShowMouseCursor = true;
		FInputModeGameAndUI M; M.SetHideCursorDuringCapture(false); PC->SetInputMode(M);
	}
	FString S; if (!FParse::Value(FCommandLine::Get(), TEXT("DGScreen="), S)) FParse::Value(FCommandLine::Get(), TEXT("DGFlow="), S);
	FString Sc; if (FParse::Value(FCommandLine::Get(), TEXT("DGScript="), Sc) || S == TEXT("Play") || S == TEXT("Challenge"))
	{
		// straight into the game, or one scene of it
		ShowWorld(true); UDGDirector* D = Director(); int32 X; FParse::Value(FCommandLine::Get(), TEXT("DGXP="), Progress->TotalXP); if (S == TEXT("Challenge")) D->NewChallenge(); else D->NewGame(0); D->TestState();
		if (!Sc.IsEmpty()) D->BeginScript(Sc); else D->Begin(!FParse::Value(FCommandLine::Get(), TEXT("DGLevel="), X) || S == TEXT("Challenge"));
	}
	else if (S.StartsWith(TEXT("WB_")))
	{
		UE_LOG(LogTemp, Display, TEXT("DG: showing %s"), *S);
		if (FParse::Param(FCommandLine::Get(), TEXT("DGNoWorld"))) ShowWorld(false);
		TArray<FString> L; S.ParseIntoArray(L, TEXT("+"));
		for (int32 I = 0; I < L.Num(); ++I) Open(L[I], I * 10);
		int32 Tab; if (FParse::Value(FCommandLine::Get(), TEXT("DGTab="), Tab)) if (UDGSettingMenu* M = Cast<UDGSettingMenu>(Front())) M->SetTab(Tab);
	}
	else if (S == TEXT("Bar") || bBegun) { GoBar(); FString D; if (FParse::Value(FCommandLine::Get(), TEXT("DGDemo="), D)) Demo(D); }
	else if (S == TEXT("None")) ShowWorld(true);
	else if (S == TEXT("Title")) GoTitle();
	else if (S == TEXT("Boot")) GoBoot();
	else if (S == TEXT("Language") || Settings->Language.IsEmpty()) GoLanguage();
	else GoBoot();
	// Tests: -DGLuaRun=a.lua+b.lua runs scripts of the Scripts folder after 4 s (their output goes to the log, "DG lua:")
	{ FString Ls; if (FParse::Value(FCommandLine::Get(), TEXT("DGLuaRun="), Ls)) { TArray<FString> LL; Ls.ParseIntoArray(LL, TEXT("+")); float At = 4; for (const FString& F : LL) { After(At, [F] { FDGLua::Get().Files(); FDGLua::Get().RunFile(F); }); At += 1; } } }
	// Tests: press keys one after the other; "_2.5" in the list waits that long.
	FString Ks;
	if (FParse::Value(FCommandLine::Get(), TEXT("DGKeys="), Ks))
	{
		TArray<FString> KL; Ks.ParseIntoArray(KL, TEXT("+")); float At = 1.5f;
		// "Enter*20" presses 20 times, "W~1.5" holds the key down that long.
		for (const FString& K0 : KL)
		{
			if (K0.StartsWith(TEXT("_"))) { At += FCString::Atof(*K0 + 1); continue; }
			if (K0.StartsWith(TEXT("@"))) { TArray<FString> V; K0.Mid(1).ParseIntoArray(V, TEXT(":")); After(At, [this, V] { if (V.Num() > 4) Director()->Stand(FVector(FCString::Atof(*V[0]), FCString::Atof(*V[1]), FCString::Atof(*V[2])), FRotator(FCString::Atof(*V[4]), FCString::Atof(*V[3]), 0)); }); At += .2f; continue; } // "@x:y:z:yaw:pitch"
			FString K = K0, X; int32 Times = 1;
			if (K0.Split(TEXT("~"), &K, &X)) { const float L = FCString::Atof(*X); After(At, [this, K] { Held.Add(FKey(*K)); }); After(At + L, [this, K] { Held.Remove(FKey(*K)); }); At += L + .1f; continue; }
			if (K0.Split(TEXT("*"), &K, &X)) Times = FCString::Atoi(*X);
			if (K == TEXT("Click")) { for (; Times > 0; --Times) { After(At, [this] { UE_LOG(LogTemp, Display, TEXT("DG: click on %s"), Front() ? *Front()->Name : TEXT("-")); if (!bLocked) Director()->Key(EKeys::LeftMouseButton); }); At += .4f; } continue; } // "Click": a click as the mouse handler sends it
			for (; Times > 0; --Times) { After(At, [this, K] { UE_LOG(LogTemp, Display, TEXT("DG: key %s on %s%s"), *K, Front() ? *Front()->Name : TEXT("-"), bLocked ? TEXT(" (locked)") : TEXT("")); HandleKey(FKey(*K), false); }); At += .4f; }
		}
	}
}

// ---------------------------------------------------------------- screens
UDGScreen* UDGUI::Open(const FString& Name, int32 Z, const FJObj& Vars)
{
	UDGScreen* S = UDGScreen::Make(GetGameInstance(), Name, Vars);
	if (!S) return nullptr;
	UE_LOG(LogTemp, Display, TEXT("DG: open %s"), *Name);
	S->AddToViewport(Z);
	Stack.Add(S); Mouse();
	return S;
}
void UDGUI::Close(UDGScreen* S) { if (!S) return; S->StopMovies(); Stack.Remove(S); S->RemoveFromParent(); Mouse(); }
UDGDirector* UDGUI::Director() const { return GetGameInstance()->GetSubsystem<UDGDirector>(); }
#if PLATFORM_MAC
extern "C" int CGAssociateMouseAndMouseCursorPosition(int Connected);
#endif
void UDGUI::Mouse()
{
	// the window's own close button goes the same way as Quit in the menu: the engine would destroy the window while it is still being drawn, and that crashes
	static TWeakPtr<SWindow> Closer; if (!GIsEditor && GEngine && GEngine->GameViewport) if (TSharedPtr<SWindow> W = GEngine->GameViewport->GetWindow(); W && Closer.Pin() != W) { Closer = W; W->SetRequestDestroyWindowOverride(FRequestDestroyWindowOverride::CreateLambda([](const TSharedRef<SWindow>&) { FPlatformMisc::RequestExit(false); })); }
	UDGDirector* D = Director(); const bool b = D && (D->Walking() || (FDGMod::Get().FreeCam() && !FDGMod::Get().Open()));
	FDGTouch::Get().Draw(this); if (FDGTouch::On()) { if (b != bCaptured) { bCaptured = b; CaptureT = FPlatformTime::Seconds(); Moved = FVector2D::ZeroVector; } return; } // nothing to hold on to
	// The window can lose its hold on the mouse while walking (dialogue, another app in front): take it back.
	// The engine itself lets go whenever the pointer's picture changes, and sometimes only believes it still holds it, until another application has been in front.
	const double T = FPlatformTime::Seconds(); FSlateApplication& A = FSlateApplication::Get(); const bool bLost = b && bCaptured && T > RetakeT + .1 && A.IsActive() && (!A.HasAnyMouseCaptor() || !A.IsUsingHighPrecisionMouseMovment());
#if PLATFORM_MAC
	if (b && bCaptured && A.IsActive()) CGAssociateMouseAndMouseCursorPosition(false); else if (bHeld) CGAssociateMouseAndMouseCursorPosition(true); bHeld = b && bCaptured && A.IsActive();
#endif
	if (bLost) { RetakeT = T; if (APlayerController* P = GetGameInstance()->GetFirstLocalPlayerController()) { P->bShowMouseCursor = false; P->SetInputMode(FInputModeGameOnly()); } return; }
	if (b == bCaptured) return;
	bCaptured = b; CaptureT = RetakeT = T; Moved = FVector2D::ZeroVector;
	APlayerController* PC = GetGameInstance()->GetFirstLocalPlayerController(); if (!PC) return; PC->bShowMouseCursor = !b;
	if (b) PC->SetInputMode(FInputModeGameOnly()); else { FInputModeGameAndUI M; M.SetHideCursorDuringCapture(false); PC->SetInputMode(M); }
}
void UDGUI::CloseAll() { while (Stack.Num()) Close(Stack.Last()); }
void UDGUI::After(float Sec, TFunction<void()> Fn)
{
	// Not a world timer: those stand still while the pause menu is open.
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [F = MoveTemp(Fn)](float) { F(); return false; }), FMath::Max(Sec, .001f));
}
void UDGUI::ShowWorld(bool b) { if (UGameViewportClient* V = GetGameInstance()->GetGameViewportClient()) V->bDisableWorldRendering = !b; }

void UDGUI::Confirm(const FString& T, const FString& K, TFunction<void(bool)> Fn)
{
	if (UDGConfirm* C = Cast<UDGConfirm>(Open(TEXT("WB_Setting_Confirm"), 120))) { C->SetLoc(TEXT("MessageText"), T, K); C->Answer = MoveTemp(Fn); }
}
void UDGUI::Tutorial(const FText& Title, const FText& Body, TFunction<void()> Done)
{
	if (UDGTutorial* C = Cast<UDGTutorial>(Open(TEXT("WB_TutorialDialog"), 130))) { C->SetText(TEXT("Text_Title"), Title); C->SetText(TEXT("Text_Body"), Body); C->Done = MoveTemp(Done); }
}

bool UDGUI::HandleKey(const FKey& K0, bool bRepeat)
{
	const FKey K = K0 == EKeys::Android_Back ? EKeys::Escape : K0; // the phone's back button or gesture
	if (K.IsMouseButton()) return false;
	if (FDGMod::Get().Key(K, bRepeat)) return true;
	const bool bWas = bPad; bPad = K.IsGamepadKey();
	UDGScreen* S = Front(); if (!S) return !bLocked && !bRepeat && Director()->Key(K); // no screen in front (a scene with the HUD put away): the scene still takes its keys
	if (bWas != bPad) S->RefreshTexts();
	if (bLocked) return true;
	if (S->OnKey(K)) return true;
	if (!bRepeat && Director()->Key(K)) return true;
	if (Director()->Walking() && K != EKeys::Escape && K != EKeys::Gamepad_Special_Right && K != EKeys::Tab) return false;
	if (K == EKeys::Tab || K == EKeys::Gamepad_Special_Right) { if (!bRepeat && (S->Name == TEXT("WB_MainGame") || S->Name == TEXT("WB_SearchMode") || S->Name == TEXT("DG_Pick") || S->Name == TEXT("WB_MainGame_BeforeStart_V2"))) Open(TEXT("WB_GameMenu"), 50); return true; }
	auto Is = [&](std::initializer_list<FKey> L) { for (const FKey& X : L) if (X == K) return true; return false; };
	// Nothing to choose on the bare match and search screens: without this, Enter during an animation ends up on the menu button.
	if ((S->Name == TEXT("WB_MainGame") || S->Name == TEXT("WB_SearchMode")) && K != EKeys::Escape && K != EKeys::BackSpace && K != EKeys::Gamepad_FaceButton_Right) return true;
	if (Is({ EKeys::Up, EKeys::W, EKeys::Gamepad_DPad_Up, EKeys::Gamepad_LeftStick_Up })) { S->Navigate(0, -1); return true; }
	if (Is({ EKeys::Down, EKeys::S, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_LeftStick_Down })) { S->Navigate(0, 1); return true; }
	if (Is({ EKeys::Left, EKeys::A, EKeys::Gamepad_DPad_Left, EKeys::Gamepad_LeftStick_Left })) { S->Navigate(-1, 0); return true; }
	if (Is({ EKeys::Right, EKeys::D, EKeys::Gamepad_DPad_Right, EKeys::Gamepad_LeftStick_Right })) { S->Navigate(1, 0); return true; }
	if (bRepeat) return false;
	if (Is({ EKeys::Enter, EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom })) { if (UDGButton* B = S->Focused()) B->Press(); else S->Navigate(0, 1); return true; }
	if (Is({ EKeys::Escape, EKeys::BackSpace, EKeys::Gamepad_FaceButton_Right })) { S->OnBack(); return true; }
	return false;
}

FString UDGUI::Glyph(int32 A)
{
	static const TCHAR* Key[] = { TEXT("␯"), TEXT("␮"), TEXT("⟵"), TEXT("Ｅ"), TEXT("ＷＡＳＤ"), TEXT("␯") };
	static const TCHAR* Pad[] = { TEXT("⇸"), TEXT("⇓"), TEXT("⇓"), TEXT("⇓"), TEXT("⇋"), TEXT("⇒") };
	if (FDGTouch::On()) return FString(); // no keys to name
	A = FMath::Clamp(A, 0, 5); return bPad ? Pad[A] : Key[A];
}

// ---------------------------------------------------------------- flow
void UDGUI::GoLanguage() { CloseAll(); ShowWorld(false); Open(TEXT("WB_LanguageSelect")); }
void UDGUI::GoBoot() { CloseAll(); ShowWorld(false); Open(TEXT("WB_Boot")); }
/** From the title into the game itself. */
void UDGUI::Play(bool bNew)
{
	CloseAll(); bLocked = false; ShowWorld(true); UDGDirector* D = Director(); D->Stop();
	if (!bNew && !D->LoadRun(bChallenge)) { if (bChallenge) D->NewChallenge(); else D->NewGame(Progress->Difficulty); bNew = true; }
	D->Begin(bNew);
}
void UDGUI::GoTitle() { if (UDGDirector* D = Director()) D->Stop(); CloseAll(); bLocked = false; ShowWorld(false); Open(TEXT("WB_Title")); }
void UDGUI::GoBar()
{
	CloseAll(); bLocked = false; ShowWorld(true);
	Open(TEXT("WB_MainGame")); Board()->Set(0, 50, 0, Progress->Stat(TEXT("AlcoholMax")));
	BGM(TEXT("bgm020_1"));
}

ADGBoard* UDGUI::Board()
{
	if (!IsValid(BoardActor)) BoardActor = GetWorld()->SpawnActor<ADGBoard>(FVector(68.769, -167.607, 175), FRotator(0, 125, 0));
	BoardActor->SetActorScale3D(FVector(.075)); return BoardActor;
}
/** Fills the match screens with the situation seen in the reference video, for side-by-side pictures. */
void UDGUI::Demo(const FString& D)
{
	Progress->Coins = 999; UDGScreen* M = Front(); Board()->Set(11, 78, 7, 53);
	if (UDGRound* R = M->W<UDGRound>(TEXT("RoundTurnCount"))) R->Set(3, 4, 4);
	if (D == TEXT("bonus"))
	{
		if (UDGRule* R = M->W<UDGRule>(TEXT("CurrentFamRule"))) R->Set(FText::FromString(TEXT("Demon's Decree"))), R->Slide(true);
		M->Show(TEXT("WB_Coin"), true); if (UDGCoin* C = M->W<UDGCoin>(TEXT("WB_Coin"))) C->Set(999);
		if (UDGBonus* B = Cast<UDGBonus>(Open(TEXT("WB_MainGame_DrinkDeckBonus"), 10))) B->Set(7, 1, 2, 18);
		if (UDGChoice* C = Cast<UDGChoice>(Open(TEXT("WB_Choise"), 20))) { C->bLeftKeeps = true; C->Set(FDGData::Text(TEXT("UI"), TEXT("SYS_05BTN_ING_000")), FDGData::Text(TEXT("UI"), TEXT("SYS_05BTN_ING_001")), 0); C->Show(TEXT("HandCheckButton"), true); M->Show(TEXT("StatusCheckButton"), false); }
	}
	else if (D.StartsWith(TEXT("hand")))
	{
		M->Show(TEXT("StatusCheckButton"), false); M->Show(TEXT("RoundTurnCount"), false); M->Show(TEXT("GameMenuOpenButton"), false);
		if (UDGHand* H = Cast<UDGHand>(Open(TEXT("WB_MainGame_BeforeStart_V2"), 20)))
		{
			TArray<FDGCard> C; for (int32 N : { 8, 2, 6, 3, 1, 5, 7, 9, 10, 4 }) if (C.Num() < (D == TEXT("hand") ? 5 : 10)) C.Add({ N, 0 });
			H->SetCards(C); H->Navigate(1, 0); H->Navigate(1, 0); H->Navigate(1, 0);
			if (UDGRule* R = H->W<UDGRule>(TEXT("CurrentFamRule"))) R->Set(FText::FromString(TEXT("Demon's Decree"))), R->Slide(true);
		}
	}
}

// ---------------------------------------------------------------- sound
float UDGUI::Vol(EDGSet W) const { return Get(EDGSet::VolMaster) / 100.f * Get(W) / 100.f; }
void UDGUI::SE(const TCHAR* N, float V)
{
	if (USoundBase* S = Cast<USoundBase>(FDGData::Asset(FString(TEXT("/Game/Bacchus/Audio/SE/")) + N))) UGameplayStatics::PlaySound2D(GetWorld(), S, V * Vol(EDGSet::VolSE), 1, 0, nullptr, nullptr, true);
}
/** Plays the event tune, or else the base tune (Out: how long the old one fades, -1: what the new one says). */
void UDGUI::Tune(float Out)
{
	const FTune& E = Event.N.IsEmpty() ? Base : Event; if (E.N == MusicName && Music && Music->IsPlaying()) return;
	if (Out < 0) Out = E.Out; const double Was = FPlatformTime::Seconds() - MusicT0; const bool bOn = Music && Music->IsPlaying();
	if (Music) { Music->bAutoDestroy = true; if (Out > 0) Music->FadeOut(Out, 0); else Music->Stop(); } Music = nullptr; MusicName = E.N; if (E.N.IsEmpty()) return;
	UE_LOG(LogTemp, Display, TEXT("DG: music %s, %.2f s in, %.2f s out%s"), *E.N, E.In, Out, &E == &Event ? TEXT(", for a scene") : TEXT(""));
	USoundBase* S = Cast<USoundBase>(FDGData::Asset(TEXT("/Game/Bacchus/Audio/BGM/") + E.N)); if (!S) { UE_LOG(LogTemp, Warning, TEXT("DG: no music %s"), *E.N); return; }
	if (USoundWave* Wv = Cast<USoundWave>(S)) Wv->bLooping = E.bLoop;
	const float Len = S->GetDuration(), From = E.bKeep && bOn && Len > 0 && Len < 10000 ? (float)FMath::Fmod(FMath::Max(Was, 0.), (double)Len) : 0; MusicT0 = FPlatformTime::Seconds() - From;
	Music = UGameplayStatics::CreateSound2D(GetWorld(), S, 1, 1, 0, nullptr, true, false);
	if (Music) { Music->bIsUISound = true; Music->FadeIn(E.In, FMath::Max(Vol(EDGSet::VolBGM) * Level, .0001f), From); }
}
void UDGUI::BGM(const TCHAR* N, float Fade) { Event = FTune(); EventOwner = LevelOwner = 0; Level = 1; BaseBGM(N, Fade, Fade, false); }
void UDGUI::BaseBGM(const FString& N, float In, float Out, bool bKeep) { Base = { N, In, Out, bKeep, true }; if (Event.N.IsEmpty()) Tune(-1); Base.bKeep = false; }
void UDGUI::EventBGM(const FString& N, float In, float Out, bool bLoop, uint32 Owner) { Event = { N, In, Out, false, bLoop }; EventOwner = Owner; Tune(-1); }
void UDGUI::EventBGMEnd(float Out, uint32 Owner) { if (Event.N.IsEmpty() || (Owner && Owner != EventOwner)) return; Out = Out < 0 ? Event.Out : Out; Event = FTune(); EventOwner = 0; Tune(Out); }
void UDGUI::StopBGM(float Fade) { Base = Event = FTune(); EventOwner = 0; Tune(Fade); }
void UDGUI::MusicLevel(float V, float Dur, uint32 Owner) { Level = V; LevelDur = Dur; LevelOwner = Owner; if (Music) Music->AdjustVolume(FMath::Max(Dur, .01f), FMath::Max(Vol(EDGSet::VolBGM) * V, .0001f)); }
void UDGUI::ScriptEnds(uint32 Owner) { if (!Owner) return; EventBGMEnd(-1, Owner); if (LevelOwner == Owner) MusicLevel(1, LevelDur); }
void UDGUI::ApplyVolumes()
{
	if (Music) Music->AdjustVolume(.1f, FMath::Max(Vol(EDGSet::VolBGM) * Level, .0001f));
	if (MovieSnd) MovieSnd->SetVolumeMultiplier(Vol(EDGSet::VolSE));
}
void UDGUI::MovieSound(UMediaPlayer* P, bool bOn)
{
	if (!bOn) return;
	if (IsValid(MovieSnd)) { MovieSnd->SetMediaPlayer(nullptr); MovieSnd->Stop(); MovieSnd->DestroyComponent(); } MovieSnd = nullptr; // one that has played a film before holds up the next film: it stays black
	if (GetWorld())
	{
		MovieSnd = NewObject<UMediaSoundComponent>(GetWorld()->GetWorldSettings());
		MovieSnd->bIsUISound = true; MovieSnd->bAllowSpatialization = false; MovieSnd->RegisterComponent(); MovieSnd->Start();
	}
	if (MovieSnd) { MovieSnd->SetMediaPlayer(P); MovieSnd->SetVolumeMultiplier(Vol(EDGSet::VolSE)); }
}

// ---------------------------------------------------------------- settings
TArray<int32> UDGSettings::Defaults()
{
	TArray<int32> D; D.SetNumZeroed((int32)EDGSet::Num);
	auto S = [&](EDGSet K, int32 X) { D[(int32)K] = X; };
	S(EDGSet::Quality, 2); S(EDGSet::WindowMode, 0); S(EDGSet::Resolution, 4); S(EDGSet::FrameRate, 1); S(EDGSet::TextSpeed, 1);
	S(EDGSet::VolMaster, 100); S(EDGSet::VolBGM, 100); S(EDGSet::VolSE, 100); S(EDGSet::VolVoice, 100);
	if (DG_PHONE) { S(EDGSet::Quality, 0); S(EDGSet::Resolution, 1); S(EDGSet::FrameRate, 0); }
#if PLATFORM_IOS
	if (!FDGAssets::Low()) { S(EDGSet::Quality, 2); S(EDGSet::Resolution, 4); S(EDGSet::FrameRate, 1); } else S(EDGSet::FrameRate, 1); // Apple chips: 60 a second, and the strong ones high quality at 1080 lines; the frame budget lowers the resolution if needed
#endif // phones: the bar at 1024x576 (text stays sharp) and 30 pictures a second: the Adreno 618 took 130 ms a picture at 900 lines
	S(EDGSet::LookSensitivity, 30); S(EDGSet::SpecialEffect, 1); S(EDGSet::SearchFOV, 80); S(EDGSet::SearchSpeed, 100);
	return D;
}
/** Only what the screen can show; the list is in order of size, so a saved number keeps its meaning. */
static FDisplayMetrics Screen() { FDisplayMetrics M; if (FSlateApplication::IsInitialized()) FSlateApplication::Get().GetInitialDisplayMetrics(M); FDisplayMetrics N; FDisplayMetrics::RebuildDisplayMetrics(N); return N.PrimaryDisplayWidth > 0 ? N : M; }
TArray<FIntPoint> UDGUI::Resolutions()
{
	TArray<FIntPoint> L = { {854,480},{1024,576},{1280,720},{1600,900},{1920,1080},{2560,1440},{3840,2160} }; const FDisplayMetrics M = Screen();
	if (M.PrimaryDisplayWidth > 0) while (L.Num() > 1 && (L.Last().X > M.PrimaryDisplayWidth || L.Last().Y > M.PrimaryDisplayHeight)) L.Pop();
	return L;
}
void UDGUI::ApplyWindow(int32 Try)
{
	if (!FPlatformProperties::SupportsWindowedMode()) return; // a phone has no windows
	UGameUserSettings* G = GEngine ? GEngine->GetGameUserSettings() : nullptr; if (!G || GIsEditor || Testing()) return; const FDisplayMetrics M = Screen();
	const TArray<FIntPoint> L = Resolutions(); FIntPoint R = L[FMath::Clamp(Get(EDGSet::Resolution), 0, L.Num() - 1)]; const bool bWindow = Get(EDGSet::WindowMode) == 0; const FIntPoint Full(M.PrimaryDisplayWidth, M.PrimaryDisplayHeight);
	TSharedPtr<SWindow> W = GEngine->GameViewport ? GEngine->GameViewport->GetWindow() : nullptr;
	if (bWindow)
	{
		// never larger than the room between menu bar and dock, in the same shape
		const FPlatformRect& A = M.PrimaryDisplayWorkAreaRect; const FVector2D Room(A.Right - A.Left, A.Bottom - A.Top - 64); if (Room.X > 100 && Room.Y > 100) { const double K = FMath::Min3(1., Room.X / R.X, Room.Y / R.Y); R = FIntPoint(FMath::FloorToInt(R.X * K), FMath::FloorToInt(R.Y * K)); }
		const bool bRight = Try > 0 && W && W->GetWindowMode() == EWindowMode::Windowed && FMath::Abs(W->GetClientSizeInScreen().X - R.X) < 3 && FMath::Abs(W->GetClientSizeInScreen().Y - R.Y) < 3;
		if (!bRight) { G->SetScreenResolution(R); G->SetFullscreenMode(EWindowMode::Windowed); G->ApplyResolutionSettings(false); }
		if (Try > 0 && W && Room.X > 100) W->MoveWindowTo(FVector2D(A.Left + FMath::Max(0., (Room.X - R.X) / 2), A.Top + FMath::Max(0., (Room.Y - R.Y) / 2)));
	}
	else if (Full.X > 0 && (Try == 0 || (W && W->GetWindowMode() == EWindowMode::Windowed))) { G->SetScreenResolution(Full); G->SetFullscreenMode(EWindowMode::WindowedFullscreen); G->ApplyResolutionSettings(false); }
	G->ConfirmVideoMode(); G->SaveSettings();
	const int32 No = WindowNo; if (Try < 2) After(Try ? 1.5f : .4f, [this, Try, No] { if (No == WindowNo) ApplyWindow(Try + 1); });
}
const TArray<TPair<FString, FString>>& UDGUI::Languages()
{
	static const TArray<TPair<FString, FString>> L = { {"en","000"},{"ja","010"},{"zh-hans","020"},{"zh-hant","030"},{"ko","040"},{"ru","050"},{"fr","060"},{"de","070"},{"es","080"},{"es-419","090"},{"it","100"},{"pt-br","110"},{"pl","120"},{"tr","130"},{"th","140"} };
	return L;
}
void UDGUI::SaveSettings()
{
	if (!Testing()) UGameplayStatics::SaveGameToSlot(Settings, Slot(TEXT("Settings")), 0);
	// iOS: what was chosen in the game's Options shows in the launcher next time (not while it is open: Play writes its own then)
	if (PLATFORM_IOS && Settings && !DGLauncher::Open()) { DGLauncher::SetInt("Quality", Get(EDGSet::Quality)); DGLauncher::SetInt("Resolution", Get(EDGSet::Resolution)); DGLauncher::SetInt("FrameRate", Get(EDGSet::FrameRate)); DGLauncher::SetInt("LowMemory", Settings->LowMemory); }
}
void UDGUI::FromLauncher()
{
	if (!Settings) return; TArray<int32> V = Settings->V; bool bChanged = false;
	for (const TPair<const char*, EDGSet>& K : { TPair<const char*, EDGSet>("Quality", EDGSet::Quality), TPair<const char*, EDGSet>("Resolution", EDGSet::Resolution), TPair<const char*, EDGSet>("FrameRate", EDGSet::FrameRate) })
	{ const int32 X = DGLauncher::Int(K.Key, V[(int32)K.Value]); if (X != V[(int32)K.Value]) { V[(int32)K.Value] = X; bChanged = true; } }
	const int32 Low = DGLauncher::Int("LowMemory", Settings->LowMemory); if (Low != Settings->LowMemory) { Settings->LowMemory = Low; FDGAssets::LowChoice = Low; bChanged = true; }
	UE_LOG(LogTemp, Display, TEXT("DG: launcher: quality %d, resolution %d, frame rate %d, low memory %d%s"), V[(int32)EDGSet::Quality], V[(int32)EDGSet::Resolution], V[(int32)EDGSet::FrameRate], Low, bChanged ? TEXT(" (changed)") : TEXT(""));
	ApplySettings(V, FString()); SaveSettings();
}
void UDGUI::ApplySettings(const TArray<int32>& N, const FString& Lang)
{
	Settings->V = N;
	if (!Lang.IsEmpty() && Lang != FDGData::Language()) { Settings->Language = Lang; FDGData::SetLanguage(Lang); for (auto& S : Stack) S->RefreshTexts(); }
	ApplyVolumes();
	if (!GIsEditor && GEngine) if (UGameUserSettings* G = GEngine->GetGameUserSettings())
	{
		// A full screen always has the screen's own size and shape, the chosen resolution is what the bar is drawn at; the writing stays sharp.
		const TArray<FIntPoint> L = Resolutions(); const FIntPoint R = L[FMath::Clamp(Get(EDGSet::Resolution), 0, L.Num() - 1)]; const FDisplayMetrics M = Screen(); SizedFor = M.PrimaryDisplayHeight; const bool bWindow = Get(EDGSet::WindowMode) == 0 && FPlatformProperties::SupportsWindowedMode();
		G->SetOverallScalabilityLevel(FMath::Clamp(Get(EDGSet::Quality) + 1, 1, 3));
		UDGDirector::PhoneShadows(GetWorld(), Get(EDGSet::Quality));
		const float Pct = bWindow || M.PrimaryDisplayHeight <= 0 || R == L.Last() ? 100.f : FMath::Clamp(100.f * FMath::Max(float(R.X) / M.PrimaryDisplayWidth, float(R.Y) / M.PrimaryDisplayHeight), 25.f, 100.f); G->SetResolutionScaleValueEx(Pct);
		G->SetVSyncEnabled(Get(EDGSet::FrameRate) == 2); G->SetFrameRateLimit(Get(EDGSet::FrameRate) == 0 ? 30 : Get(EDGSet::FrameRate) == 1 ? 60 : 0);
		if (!Testing())
		{
			G->ApplyNonResolutionSettings();
			if (DG_PHONE)
			{
				// phones: after the quality level, which sets these too. Low: shadow maps of 512 (the shading only asks "in shadow or not")
				const int32 Q = Get(EDGSet::Quality); auto CV = [](const TCHAR* N, int32 V) { if (IConsoleVariable* C = IConsoleManager::Get().FindConsoleVariable(N)) C->Set(V, ECVF_SetByCode); };
				const int32 Shadow = Q <= 0 ? 512 : Q == 1 || !PLATFORM_IOS ? 1024 : 2048; CV(TEXT("r.Shadow.MaxResolution"), Shadow); CV(TEXT("r.Shadow.MaxCSMResolution"), Shadow);
				// unlimited: the screen's own rate (120 on ProMotion iPhones, iOS's FrameRateLock is None)
				UE_LOG(LogTemp, Display, TEXT("DG: phone settings: quality %d, resolution %d = %dx%d of %d choices, screen %dx%d, room at %.0f%%, frame rate %d"), Q, Get(EDGSet::Resolution), R.X, R.Y, L.Num(), M.PrimaryDisplayWidth, M.PrimaryDisplayHeight, Pct, Get(EDGSet::FrameRate));
				const int32 Fr = Get(EDGSet::FrameRate); UDGDirector::PhoneRes(Pct, Fr == 0 ? 30 : Fr == 1 ? 60 : FMath::Max(60, FPlatformMisc::GetMaxRefreshRate()));
			}
			// other settings must not touch the window
			const FIntVector3 Want(Get(EDGSet::WindowMode), bWindow ? R.X : 0, bWindow ? R.Y : 0); if (Want != Shown) { Shown = Want; ++WindowNo; ApplyWindow(0); }
		}
	}
}

// ---------------------------------------------------------------- progress
static const FJObj& LevelRow(int32 L) { static FJObj E = MakeShared<FJsonObject>(); FJObj T = FDGData::LoadJson(TEXT("Game/Gameplay/MainGame/DT_PlayerLevelStatus.json")); const FJObj* R; return T && T->TryGetObjectField(FString::FromInt(L), R) ? *R : E; }
int32 UDGProgress::MaxLevel() { static int32 N = [] { int32 I = 1; while (LevelRow(I + 1)->Values.Num()) ++I; return I; }(); return N; }
int32 UDGProgress::Stat(const TCHAR* C, int32 At) const { int32 V = 0; LevelRow(At ? At : Level)->TryGetNumberField(C, V); return V; }
int32 UDGProgress::XPFor(int32 L, int32 Diff) { int32 S = 0; for (int32 I = 1; I <= L; ++I) { int32 V = 0; LevelRow(I)->TryGetNumberField(Diff ? TEXT("XPToThisLevelHard") : TEXT("XPToThisLevel"), V); S += V; } return S; }
int32 UDGProgress::LevelAt(int32 XP, int32 Diff) { int32 L = 1; while (L < MaxLevel() && XP >= XPFor(L + 1, Diff)) ++L; return L; }
bool UDGUI::SaveForced() { return !Testing() && UGameplayStatics::SaveGameToSlot(Progress, Slot(TEXT("Progress")), 0); }
void UDGUI::Save() { if (!Testing() && !FDGMod::Get().bSafe) UGameplayStatics::SaveGameToSlot(Progress, Slot(TEXT("Progress")), 0); }
// ---------------------------------------------------------------- the test menu's saves
static FString SaveSlot(const FString& N) { return Slot(*(TEXT("Progress_") + N.Replace(TEXT(" "), TEXT("_")))); }
static UDGProgress* LoadSave(const FString& S) { return UGameplayStatics::DoesSaveGameExist(S, 0) ? Cast<UDGProgress>(UGameplayStatics::LoadGameFromSlot(S, 0)) : nullptr; }
TArray<FString> UDGUI::SaveNames() { ActiveSave(); return Settings->Saves; }
FString UDGUI::ActiveSave() { if (Settings->ActiveSave.IsEmpty()) Settings->ActiveSave = TEXT("Save 1"); if (!Settings->Saves.Contains(Settings->ActiveSave)) Settings->Saves.Insert(Settings->ActiveSave, 0); return Settings->ActiveSave; }
FString UDGUI::SaveInfo(const FString& N)
{
	const UDGProgress* P = LoadSave(N == ActiveSave() ? FString(Slot(TEXT("Progress"))) : SaveSlot(N)); if (!P) return TEXT("empty");
	const FDateTime T = IFileManager::Get().GetTimeStamp(*(FPaths::ProjectSavedDir() / TEXT("SaveGames") / (N == ActiveSave() ? FString(Slot(TEXT("Progress"))) : SaveSlot(N)) + TEXT(".sav")));
	return FString::Printf(TEXT("player level %d%s, %d coins, %d of 8 endings%s%s"), P->Level, P->Difficulty ? TEXT(" (hard)") : TEXT(""), P->Coins, P->Endings.Num(), P->bStarted ? *FString::Printf(TEXT(", story level %d round %d"), P->GameLevel, P->Round) : TEXT(", no game yet"),
		T > FDateTime(2000, 1, 1) ? *(TEXT("\nsaved ") + (T + (FDateTime::Now() - FDateTime::UtcNow())).ToString(TEXT("%Y-%m-%d %H:%M"))) : TEXT(""));
}
bool UDGUI::SaveSwitch(const FString& N)
{
	const FString Cur = ActiveSave(); if (Testing() || N == Cur || !Settings->Saves.Contains(N)) return false;
	// the save being played is put away as it is on the disk: what the test menu changed was never saved
	if (UDGProgress* P = LoadSave(Slot(TEXT("Progress")))) if (!UGameplayStatics::SaveGameToSlot(P, SaveSlot(Cur), 0)) return false;
	UDGProgress* Q = LoadSave(SaveSlot(N)); if (!Q) Q = NewObject<UDGProgress>(this);
	if (!UGameplayStatics::SaveGameToSlot(Q, Slot(TEXT("Progress")), 0)) return false;
	Settings->ActiveSave = N; SaveSettings(); return true;
}
FString UDGUI::SaveAdd(bool bCopy)
{
	if (Testing()) return FString(); ActiveSave(); int32 I = 1; FString N; do N = FString::Printf(TEXT("Save %d"), I++); while (Settings->Saves.Contains(N));
	UDGProgress* P = bCopy ? LoadSave(Slot(TEXT("Progress"))) : nullptr; if (!P) P = NewObject<UDGProgress>(this);
	if (!UGameplayStatics::SaveGameToSlot(P, SaveSlot(N), 0)) return FString(); Settings->Saves.Add(N); SaveSettings(); return N;
}
bool UDGUI::SaveRemove(const FString& N)
{
	if (Testing() || N == ActiveSave() || !Settings->Saves.Contains(N)) return false;
	UGameplayStatics::DeleteGameInSlot(SaveSlot(N), 0); Settings->Saves.Remove(N); SaveSettings(); return true;
}
/** Forget what the test menu did: back to what is on the disk. */
void UDGUI::ReloadProgress() { UDGProgress* P = Testing() ? nullptr : Cast<UDGProgress>(UGameplayStatics::LoadGameFromSlot(Slot(TEXT("Progress")), 0)); Progress = P ? P : NewObject<UDGProgress>(this); bChallenge = false; }
void UDGUI::NewGame(int32 Diff)
{
	// Level, XP, coins and what has been found stay; the run starts over.
	Progress->bStarted = true; Progress->Difficulty = Diff; Progress->GameLevel = 1; Progress->Round = 1;
	Progress->Level = UDGProgress::LevelAt(Progress->TotalXP, Diff);
	bChallenge = false; Director()->NewGame(Diff); Save();
}
