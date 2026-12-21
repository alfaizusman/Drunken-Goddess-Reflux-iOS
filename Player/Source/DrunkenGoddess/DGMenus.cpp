#include "DGMenus.h"
#include "DGUI.h"
#include "DGDirector.h"
#include "DGMatchUI.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/Slider.h"
#include "Components/Spacer.h"
#include "Components/UniformGridPanel.h"
#include "Components/UniformGridSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/WidgetSwitcher.h"
#include "HAL/PlatformProcess.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet/GameplayStatics.h"

void DGRegisterMenus()
{
	static bool bDone = false; if (bDone) return; bDone = true;
	UDGScreen::Register(TEXT("WB_MainGame_DialogueText"), UDGDialogue::StaticClass()); UDGScreen::Register(TEXT("WB_LanguageSelect"), UDGLanguageSelect::StaticClass());
	UDGScreen::Register(TEXT("WB_Boot"), UDGBoot::StaticClass()); UDGScreen::Register(TEXT("WB_Title"), UDGTitle::StaticClass()); UDGScreen::Register(TEXT("WB_Setting_Confirm"), UDGConfirm::StaticClass());
	UDGScreen::Register(TEXT("WB_TutorialDialog"), UDGTutorial::StaticClass()); UDGScreen::Register(TEXT("WB_Setting_OptionRow"), UDGOptionRow::StaticClass()); UDGScreen::Register(TEXT("WB_Setting_VolumeRow"), UDGVolumeRow::StaticClass());
	UDGScreen::Register(TEXT("DG_StaffRoll"), UDGStaffRoll::StaticClass());
	UDGScreen::Register(TEXT("WB_Setting"), UDGSettingMenu::StaticClass()); UDGScreen::Register(TEXT("WB_Setting_OptionList"), UDGOptionList::StaticClass()); UDGScreen::Register(TEXT("WB_Credits"), UDGCredits::StaticClass());
	UDGScreen::Register(TEXT("WB_GameOver_Gauge"), UDGGauge::StaticClass()); UDGScreen::Register(TEXT("WB_Coin"), UDGCoin::StaticClass()); UDGScreen::Register(TEXT("WB_DifficultySelect"), UDGDifficulty::StaticClass());
	UDGScreen::Register(TEXT("WB_GameMenu"), UDGGameMenu::StaticClass()); UDGScreen::Register(TEXT("WB_TrickList"), UDGTrickList::StaticClass()); UDGScreen::Register(TEXT("WB_SoulTrickResult"), UDGTrickList::StaticClass()); UDGScreen::Register(TEXT("WB_SoulResult"), UDGSoulScreen::StaticClass()); UDGScreen::Register(TEXT("WB_TipsList"), UDGTips::StaticClass());
	UDGScreen::Register(TEXT("WB_MainGame"), UDGMainGame::StaticClass());
}
static FText UIText(const FString& K) { return FDGData::Text(TEXT("UI"), K); }

// ---------------------------------------------------------------- subtitles
void UDGDialogue::Ready() { SetText(TEXT("TextBlock_1Line"), FString()); SetVisibility(ESlateVisibility::Hidden); } // hidden, not gone: the settings page counts on its height
void UDGDialogue::Say(const FText& Tx, float Hold, TFunction<void()> Done)
{
	const bool bWas = bOn; Goal = Tx.ToString(); OnDone = MoveTemp(Done); Stay = Hold; T = 0; Shown = 0; bStandard = false;
	bTwo = Goal.Split(TEXT("\n"), &L0, &L1); if (!bTwo) { L0 = Goal; L1.Reset(); }
	L1.ReplaceInline(TEXT("\n"), TEXT(" ")); Len = L0.Len() + L1.Len();
	if (UWidgetSwitcher* S = W<UWidgetSwitcher>(TEXT("WidgetSwitcher_0"))) S->SetActiveWidgetIndex(bTwo ? 1 : 0);
	SetText(bTwo ? TEXT("TextBlock_2Line_Size_0") : TEXT("TextBlock_1Line_Size"), L0); if (bTwo) SetText(TEXT("TextBlock_2Line_Size_1"), L1);
	if (UWidget* I = W(TEXT("Image_WaitNext"))) I->SetRenderOpacity(0); Stop(TEXT("WaitLoop"));
	SetVisibility(ESlateVisibility::HitTestInvisible);
	SetRenderOpacity(1); if (UWidget* R = WidgetTree->RootWidget) R->SetRenderOpacity(1);
	bOn = true; Put(); if (!bWas) Play(TEXT("FadeIn"));
}
void UDGDialogue::Put()
{
	if (bTwo) { SetText(TEXT("TextBlock_2Line_0"), L0.Left(Shown)); SetText(TEXT("TextBlock_2Line_1"), L1.Left(FMath::Max(0, Shown - L0.Len()))); }
	else SetText(TEXT("TextBlock_1Line"), L0.Left(Shown));
}
void UDGDialogue::Complete() { Shown = Len; T = 0; Put(); }
void UDGDialogue::Hide() { bOn = false; SetVisibility(ESlateVisibility::Hidden); }
void UDGDialogue::Tick1(float Dt)
{
	if (!bOn) return;
	T += Dt;
	if (Shown < Len)
	{
		static const float PerLetter[] = { .2f, .1f, .1f / 3, 0.f }; // BCS_TextTypeSpeed: a letter every .2 s, every .1 s, three letters every .1 s, all at once
		const float D = bStandard ? .1f : PerLetter[FMath::Clamp(UI() ? UI()->Get(EDGSet::TextSpeed) : 1, 0, 3)];
		const int32 N = D > 0 ? FMath::Min(Len, FMath::FloorToInt(T / D)) : Len;
		if (N != Shown) { Shown = N; Put(); }
		if (Shown >= Len) { T = 0; if (Stay < 0) { Play(TEXT("WaitLoop"), nullptr, 1, false, 0); From(TEXT("WaitLoop"), .7f); } }
	}
	else if (Stay >= 0)
	{
		if (T > Stay && WidgetTree->RootWidget) WidgetTree->RootWidget->SetRenderOpacity(FMath::Clamp(1 - (T - Stay) / .2f, 0.f, 1.f));
		if (T > Stay + .2f) { Hide(); if (OnDone) { TFunction<void()> F = MoveTemp(OnDone); OnDone = nullptr; F(); } }
	}
}

// ---------------------------------------------------------------- first language choice
static const TCHAR* FemmeBoot = TEXT("Fam/T_FAM_STANDBY_A_TYPEC_07");
static void Pick(UDGScreen* Choice, bool b)
{
	if (UWidget* I = Choice->W(TEXT("SelectedImage"))) { I->SetVisibility(b ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed); I->SetRenderOpacity(b ? 1 : 0); }
}
/** Language buttons, five across as they fill the 1500-wide panel. */
static void FillLanguages(UDGScreen* S, UUniformGridPanel* G, TArray<TObjectPtr<UDGScreen>>& Out, TFunction<void(int32)> Fn)
{
	if (!G) return;
	const auto& L = UDGUI::Languages();
	for (int32 I = 0; I < L.Num(); ++I)
	{
		FJObj V = MakeShared<FJsonObject>(), T = MakeShared<FJsonObject>();
		T->SetStringField(TEXT("table"), TEXT("UI")); T->SetStringField(TEXT("key"), TEXT("SYS_05BTN_LNG_") + L[I].Value); V->SetObjectField(TEXT("ComponentText"), T);
		FJObj N = MakeShared<FJsonObject>(); N->SetStringField(TEXT("n"), FString::Printf(TEXT("Lang_%d"), I)); N->SetStringField(TEXT("c"), TEXT("WB_Setting_ChoiceButtonLang")); N->SetObjectField(TEXT("p"), V);
		UDGScreen* C = Cast<UDGScreen>(S->Add(N, G)); if (!C) continue;
		if (UUniformGridSlot* Sl = Cast<UUniformGridSlot>(C->Slot)) { Sl->SetRow(I / 4); Sl->SetColumn(I % 4); Sl->SetHorizontalAlignment(HAlign_Fill); }
		C->Btn()->OnPress = [Fn, I] { Fn(I); };
		Out.Add(C);
	}
}
void UDGLanguageSelect::Ready()
{
	const FString Cur = FDGData::Language();
	for (int32 I = 0; I < UDGUI::Languages().Num(); ++I) if (UDGUI::Languages()[I].Key == Cur) Chosen = I;
	FillLanguages(this, W<UUniformGridPanel>(TEXT("LanguageButtonBox")), Choices, [this](int32 I) { Chosen = I; FDGData::SetLanguage(UDGUI::Languages()[I].Key); Mark(); RefreshTexts(); });
	Mark();
	Movie(TEXT("Fam"), FemmeBoot, true, true);
	OnClick(TEXT("DecideButton"), [this] { UI()->Settings->Language = UDGUI::Languages()[Chosen].Key; UI()->SaveSettings(); UI()->GoBoot(); });
}
void UDGLanguageSelect::Mark() { for (int32 I = 0; I < Choices.Num(); ++I) Pick(Choices[I], I == Chosen); }
UDGButton* UDGLanguageSelect::FirstFocus() { return Choices.IsValidIndex(Chosen) ? Choices[Chosen]->Btn() : nullptr; }

// ---------------------------------------------------------------- notice and logo film
void UDGBoot::Ready()
{
	Movie(TEXT("Fam"), FemmeBoot, true, true);
	Show(TEXT("SkipButton"), false);
	Play(TEXT("Start"), [this] { Logo(); });
	OnClick(TEXT("SkipButton"), [this] { Finish(); });
}
void UDGBoot::Logo()
{
	if (Phase) return; Phase = 1;
	StopMovies();
	Show(TEXT("Fam"), false); Show(TEXT("Attention"), false); Show(TEXT("AA_logo"), true, ESlateVisibility::HitTestInvisible); Show(TEXT("SkipButton"), true);
	const FString& L = FDGData::Language();
	Movie(TEXT("AA_logo"), L == TEXT("ja") ? TEXT("Logo/T_PRERENDER_OP_JP") : L == TEXT("zh-hans") ? TEXT("Logo/T_PRERENDER_OP_SC") : TEXT("Logo/T_PRERENDER_OP_EN"), false, false, [this] { Finish(); });
	if (UDGScreen* S = Sub(TEXT("SkipButton"))) S->SetLoc(TEXT("LabelText"), TEXT("UI"), TEXT("SYS_05BTN_EVT_000"));
}
void UDGBoot::Finish() { if (Phase == 2) return; Phase = 2; StopMovies(); UDGUI* U = UI(); U->After(.01f, [U] { U->GoTitle(); }); }
bool UDGBoot::OnKey(const FKey& K)
{
	if (Age < .15f) return true; // the press that opened it
	if (K == EKeys::LeftMouseButton || K == EKeys::Enter || K == EKeys::SpaceBar || K == EKeys::Escape || K == EKeys::Gamepad_FaceButton_Bottom || K == EKeys::Gamepad_FaceButton_Right) { if (Phase == 0) { Stop(TEXT("Start")); Logo(); } else Finish(); }
	return true;
}

// ---------------------------------------------------------------- title
void UDGTitle::LanguageChanged()
{
	if (UDGScreen* S = Sub(TEXT("WB_Title_Logo"))) if (UWidgetSwitcher* Sw = S->W<UWidgetSwitcher>(TEXT("WidgetSwitcher_20")))
		Sw->SetActiveWidgetIndex(FDGData::Language() == TEXT("ja") ? 1 : FDGData::Language() == TEXT("zh-hans") ? 2 : 0);
}
void UDGTitle::Ready()
{
	UDGUI* U = UI();
	Movie(TEXT("Movie"), TEXT("Event/T_PRERENDER_TITLE"), true);
	SetText(TEXT("Version"), FDGData::Text(TEXT("System"), TEXT("SYS_VERSION_000")));
	// The released edition hides the bug report, streaming guide and save-deleting buttons.
	Show(TEXT("Overlay_Issue"), false); Show(TEXT("Box_StreamGuide"), false); Show(TEXT("Button_DeleteSaveGame"), false);
	Show(TEXT("Button_Challenge"), U->Progress->bChallengeUnlocked); Show(TEXT("ChallengeNewBadge"), U->Progress->bChallengeUnlocked && !U->Progress->bChallengeSeen, ESlateVisibility::HitTestInvisible);
	if (UDGScreen* C = Sub(TEXT("Button_Continue"))) C->SetIsEnabled(U->HasSave());
	LanguageChanged();
	Play(TEXT("FadeInV2"));
	U->BGM(TEXT("bgm010"));

	auto Difficulty = [this, U] { if (UDGDifficulty* D = Cast<UDGDifficulty>(U->Open(TEXT("WB_DifficultySelect"), 120))) D->Picked = [this, U](int32 N) { U->NewGame(N); StartGame(true); }; };
	OnClick(TEXT("Button_NewGame"), [U, Difficulty] { if (U->HasSave()) U->Confirm(TEXT("UI"), TEXT("SYS_05BTN_TTL_080"), [Difficulty](bool b) { if (b) Difficulty(); }); else Difficulty(); });
	OnClick(TEXT("Button_Continue"), [this, U] { U->bChallenge = false; StartGame(false); });
	// with a challenge under way: go on (and at which round) or start over, which has to be confirmed
	OnClick(TEXT("Button_Challenge"), [this, U]
	{
		U->Progress->bChallengeSeen = true; U->Save(); Show(TEXT("ChallengeNewBadge"), false); const int32 Wins = U->Director()->ChallengeWins();
		if (Wins < 0) { U->bChallenge = true; StartGame(false); return; }
		TWeakObjectPtr<UDGScreen> C = U->Open(TEXT("WB_ChoiseSimple"), 120); if (!C.IsValid()) return; Asking = C;
		const FText L[2] = { FText::Format(INVTEXT("{0} {1}"), UIText(TEXT("SYS_05BTN_TTL_010")), FText::Format(UIText(TEXT("SYS_05BTN_TURN_010")), Wins + 1)), UIText(TEXT("SYS_05BTN_TTL_000")) };
		for (int32 I = 0; I < 2; ++I)
		{
			UDGScreen* B = C->AddScreen(TEXT("ChoicePanel"), TEXT("WB_ChoiseSimpleButton")); if (!B) continue; B->SetText(TEXT("NavText"), L[I]); if (UVerticalBoxSlot* V = Cast<UVerticalBoxSlot>(B->Slot)) V->SetPadding(FMargin(0, 8));
			if (UDGButton* X = B->Btn(TEXT("NavButton"))) { X->SoundClick = TEXT("ClickButton_Important"); X->SoundFocus = TEXT("FocusButton"); if (!I) C->Focus(X, true); X->OnPress = [this, U, C, I]
			{
				if (C.IsValid()) U->Close(C.Get());
				if (!I) { U->SE(TEXT("DoorBell")); U->bChallenge = true; StartGame(false); }
				else U->Confirm(TEXT("UI"), TEXT("SYS_05BTN_TTL_081"), [this, U](bool b) { if (b) { U->Progress->RunChallenge.Reset(); U->bChallenge = true; StartGame(false); } });
			}; }
		}
	});
	OnClick(TEXT("Button_Setting"), [U] { U->Open(TEXT("WB_Setting"), 120); U->Director()->TitleRemark(TEXT("CS_Title_Settings")); });
	OnClick(TEXT("Button_Credits"), [U] { U->Open(TEXT("WB_Credits"), 120); });
	OnClick(TEXT("Button_Discord"), [] { FPlatformProcess::LaunchURL(TEXT("https://alliance-arts.co.jp/redirect/whoyou_discord/"), nullptr, nullptr); });
	OnClick(TEXT("Button_Twitter"), [] { FPlatformProcess::LaunchURL(TEXT("https://x.com/pukeygoddess"), nullptr, nullptr); });
	OnClick(TEXT("Button_Exit"), [this, U] { U->Confirm(TEXT("UI"), TEXT("SYS_05BTN_TTL_090"), [this, U](bool b)
	{
		if (!b) return;
		U->LockInput(true); Play(TEXT("FadeInV2"), nullptr, 1.5f, true); U->StopBGM(3); if (UDGScreen* F = Sub(TEXT("WB_Common_Frame"))) F->Play(TEXT("FadeOut"));
		U->Director()->TitleLine(TEXT("CS_Title_Exit"), [this] { UKismetSystemLibrary::QuitGame(this, nullptr, EQuitPreference::Quit, false); });
	}); });
}
UDGButton* UDGTitle::FirstFocus() { return Btn(UI()->HasSave() ? TEXT("Button_Continue") : TEXT("Button_NewGame")); }
/** The title goes nearly black behind the question about the challenge under way. */
void UDGTitle::Tick1(float Dt) { Show(TEXT("ChoiceDialogDim"), Asking.IsValid() && Asking->IsInViewport(), ESlateVisibility::HitTestInvisible); }
void UDGTitle::StartGame(bool bNew)
{
	UDGUI* U = UI();
	// WB_Title: the door opens while Femme speaks (CS_Title_NewGame / CS_Title_Continue); the game starts when she has finished. A new game keeps the title music.
	U->LockInput(true); if (bNew) U->SE(TEXT("DoorBell")); else U->StopBGM(3);
	Play(TEXT("FadeInV2"), nullptr, 1.5f, true);
	if (UDGScreen* F = Sub(TEXT("WB_Common_Frame"))) F->Play(TEXT("FadeOut"));
	Movie(TEXT("Movie"), TEXT("Event/T_PRERENDER_DOOR_OPEN"), false);
	// two seconds after the door opens the picture goes black, whether she is still speaking or not
	const double T0 = FPlatformTime::Seconds(); TWeakObjectPtr<UDGTitle> Me(this); U->After(2, [Me] { if (Me.IsValid()) Me->Play(TEXT("BlackIn")); });
	U->Director()->TitleLine(bNew ? TEXT("CS_Title_NewGame") : TEXT("CS_Title_Continue"), [U, bNew, T0] { U->After(FMath::Max(.05f, 3.05f - float(FPlatformTime::Seconds() - T0)), [U, bNew] { U->Play(bNew); }); });
}

// ---------------------------------------------------------------- yes / no, tutorial
void UDGConfirm::Ready()
{
	UI()->SE(TEXT("Opendialog")); Play(TEXT("FadeIn"));
	OnClick(TEXT("YesButton"), [this] { Give(true); }); OnClick(TEXT("NoButton"), [this] { Give(false); });
}
void UDGConfirm::Give(bool b) { TFunction<void(bool)> F = MoveTemp(Answer); Answer = nullptr; UI()->Close(this); if (F) F(b); }
void UDGTutorial::Ready()
{
	UI()->SE(TEXT("OpenInfoPanel"));
	if (HasAnim(TEXT("FadeIn"))) Play(TEXT("FadeIn")); SetRenderOpacity(0);
	OnClick(TEXT("OkButton"), [this] { OnBack(); });
}
// BCS_HelpDialogWidget: .2 s in, no answer before that; and the same way out
void UDGTutorial::Tick1(float Dt)
{
	if (Out < 0) { SetRenderOpacity(FMath::Min(Age / .2f, 1.f)); return; }
	Out += Dt; SetRenderOpacity(FMath::Max(0.f, 1 - Out / .2f)); if (Out >= .2f && !bGone) { bGone = true; TFunction<void()> F = MoveTemp(Done); Done = nullptr; UI()->Close(this); if (F) F(); }
}
void UDGTutorial::OnBack() { if (Age < .2f || Out >= 0) return; Out = 0; }

// ---------------------------------------------------------------- settings
TArray<FText> UDGSettingMenu::Options(int32 I) const
{
	TArray<FText> O; auto K = [&](const TCHAR* N) { O.Add(UIText(FString(TEXT("SYS_05BTN_SET_")) + N)); };
	switch ((EDGSet)I)
	{
	case EDGSet::Quality: K(TEXT("075")); K(TEXT("076")); K(TEXT("077")); break;
	case EDGSet::WindowMode: K(TEXT("078")); K(TEXT("079")); K(TEXT("080")); break;
	case EDGSet::Resolution: for (const FIntPoint& R : UDGUI::Resolutions()) O.Add(FText::FromString(FString::Printf(TEXT("%d×%d"), R.X, R.Y))); break;
	case EDGSet::FrameRate: K(TEXT("081")); K(TEXT("082")); K(TEXT("083")); break;
	case EDGSet::TextSpeed: K(TEXT("084")); K(TEXT("085")); K(TEXT("086")); K(TEXT("087")); break;
	case EDGSet::Keyboard: K(TEXT("071")); K(TEXT("072")); K(TEXT("073")); K(TEXT("074")); break;
	default: K(TEXT("038")); K(TEXT("037"));
	}
	return O;
}
void UDGOptionRow::Bind(UDGSettingMenu* M)
{
	Menu = M; Item = VarF(TEXT("Item"));
	Btn()->OnPress = [this] { Menu->Drop(this); };
	Btn()->OnStep = [this](int32 D)
	{
		const int32 N = Menu->Options(Item).Num(); Menu->Pending[Item] = (FMath::Min(Menu->Pending[Item], N - 1) + D + N) % N;
		UI()->SE(TEXT("MoveSlider")); Menu->Changed(); return true;
	};
	Refresh();
}
void UDGOptionRow::Refresh() { const TArray<FText> O = Menu->Options(Item); const int32 I = Item == (int32)EDGSet::Resolution ? FMath::Min(Menu->Pending[Item], O.Num() - 1) : Menu->Pending[Item]; SetText(TEXT("ValueText"), O.IsValidIndex(I) ? O[I] : FText()); }
void UDGVolumeRow::Bind(UDGSettingMenu* M)
{
	Menu = M; Item = VarF(TEXT("Item"), 5); Min = VarF(TEXT("MinValue"), 0); Max = VarF(TEXT("MaxValue"), 100); Step = VarF(TEXT("Interval"), 5);
	Btn(TEXT("NavButton"))->OnPress = [] {}; Btn(TEXT("NavButton"))->SoundClick = TEXT("FocusButton");
	Btn(TEXT("NavButton"))->OnStep = [this](int32 D) { Set(Menu->Pending[Item] + D * Step); return true; };
	for (int32 D : { -1, 1 }) if (UDGButton* B = Btn(D < 0 ? TEXT("LeftArrowButton") : TEXT("RightArrowButton"))) { B->bNavigable = false; B->SoundClick = TEXT("MoveSlider"); B->OnPress = [this, D] { Set(Menu->Pending[Item] + D * Step); }; }
	if (USlider* S = W<USlider>(TEXT("Slider"))) { S->SetMinValue(0); S->SetMaxValue(1); S->SetStepSize(Step / (Max - Min)); S->OnValueChanged.AddDynamic(this, &UDGVolumeRow::Slid); }
	Refresh();
}
void UDGVolumeRow::Slid(float V) { Set(FMath::RoundToFloat((Min + V * (Max - Min)) / Step) * Step); }
void UDGVolumeRow::Set(float V)
{
	const int32 N = FMath::RoundToInt(FMath::Clamp(V, Min, Max));
	if (N != Menu->Pending[Item]) { Menu->Pending[Item] = N; UI()->SE(TEXT("MoveSlider")); Menu->Changed(); } else Refresh();
}
void UDGVolumeRow::Refresh()
{
	const int32 V = Menu->Pending[Item];
	SetText(TEXT("NavText"), FString::FromInt(V) + (Item == (int32)EDGSet::SearchSpeed ? TEXT("%") : TEXT("")));
	if (USlider* S = W<USlider>(TEXT("Slider"))) S->SetValue((V - Min) / (Max - Min));
}
void UDGSettingMenu::Ready()
{
	UDGUI* U = UI(); Pending = U->Settings->V; Lang = FDGData::Language();
	for (const TCHAR* N : { TEXT("Row_Quality"), TEXT("Row_WindowMode"), TEXT("Row_Resolution"), TEXT("Row_FrameRate"), TEXT("Row_SpecialScreenEffect"), TEXT("Row_TextSpeed"), TEXT("Row_LookInvert"), TEXT("Row_KeyboardLayout") })
		if (UDGOptionRow* R = W<UDGOptionRow>(N)) { if (!FPlatformProperties::SupportsWindowedMode() && (!FCString::Strcmp(N, TEXT("Row_WindowMode")) || !FCString::Strcmp(N, TEXT("Row_KeyboardLayout")))) { R->SetVisibility(ESlateVisibility::Collapsed); continue; } R->Bind(this); Rows.Add(R); }
	for (const TCHAR* N : { TEXT("Row_LookSensitivity"), TEXT("Row_SearchFieldOfView"), TEXT("Row_SearchMoveSpeed"), TEXT("Row_VolumeMaster"), TEXT("Row_VolumeBGM"), TEXT("Row_VolumeSE"), TEXT("Row_VolumeVoice") })
		if (UDGVolumeRow* R = W<UDGVolumeRow>(N)) { R->Bind(this); Rows.Add(R); }
	FillLanguages(this, W<UUniformGridPanel>(TEXT("LanguageButtonPanel")), Langs, [this](int32 I) { Lang = UDGUI::Languages()[I].Key; Changed(); });
	const TCHAR* Tabs[] = { TEXT("TabBasic"), TEXT("TabSound"), TEXT("TabLanguage") };
	for (int32 I = 0; I < 3; ++I) OnClick(Tabs[I], [this, I] { SetTab(I); });
	OnClick(TEXT("DefaultButton"), [this] { Defaults(); });
	OnClick(TEXT("DecideButton"), [this] { UI()->ApplySettings(Pending, Lang); UI()->SaveSettings(); Changed(); });
	OnClick(TEXT("BackButton"), [this] { OnBack(); });
	SetTab(0); Changed();
}
void UDGSettingMenu::SetTab(int32 T)
{
	Tab = FMath::Clamp(T, 0, 2);
	const TCHAR* Tabs[] = { TEXT("TabBasic"), TEXT("TabSound"), TEXT("TabLanguage") };
	for (int32 I = 0; I < 3; ++I) if (UDGScreen* S = Sub(Tabs[I])) S->Show(TEXT("SelectedImage"), I == Tab, ESlateVisibility::HitTestInvisible);
	if (UWidgetSwitcher* S = W<UWidgetSwitcher>(TEXT("UINavSwitcher"))) S->SetActiveWidgetIndex(Tab);
	SetLoc(TEXT("DescriptionText"), TEXT("UI"), FString::Printf(TEXT("SYS_05BTN_SET_02%d"), Tab));
}
bool UDGSettingMenu::Dirty() const { return Pending != UI()->Settings->V || Lang != FDGData::Language(); }
void UDGSettingMenu::Changed()
{
	for (auto& R : Rows) { if (UDGOptionRow* O = Cast<UDGOptionRow>(R)) O->Refresh(); else if (UDGVolumeRow* V = Cast<UDGVolumeRow>(R)) V->Refresh(); }
	for (int32 I = 0; I < Langs.Num(); ++I) Pick(Langs[I], UDGUI::Languages()[I].Key == Lang);
	if (UDGScreen* D = Sub(TEXT("DecideButton"))) D->SetIsEnabled(Dirty());
}
void UDGSettingMenu::LanguageChanged() { if (Rows.Num()) Changed(); }
void UDGSettingMenu::Defaults()
{
	const TArray<int32> D = UDGSettings::Defaults();
	if (Tab == 2) Lang = TEXT("en");
	else for (int32 I = 0; I < D.Num(); ++I) if ((I >= (int32)EDGSet::VolMaster && I <= (int32)EDGSet::VolVoice) == (Tab == 1)) Pending[I] = D[I];
	Changed();
}
void UDGSettingMenu::OnBack()
{
	UDGUI* U = UI();
	auto Shut = [this, U] { TFunction<void()> F = Closed; U->SE(TEXT("CancelSelected")); U->Close(this); if (F) F(); };
	if (!Dirty()) { Shut(); return; }
	U->Confirm(TEXT("UI"), TEXT("SYS_05BTN_SET_060"), [this, U, Shut](bool b) { if (b) { U->ApplySettings(Pending, Lang); U->SaveSettings(); } Shut(); });
}
bool UDGSettingMenu::OnKey(const FKey& K)
{
	const int32 D = (K == EKeys::Q || K == EKeys::Gamepad_LeftShoulder) ? -1 : (K == EKeys::E || K == EKeys::Gamepad_RightShoulder) ? 1 : 0;
	if (!D) return false;
	Focus(nullptr, true); SetTab((Tab + D + 3) % 3); UI()->SE(TEXT("SwitchTab")); return true;
}
void UDGSettingMenu::Drop(UDGOptionRow* Row)
{
	if (UDGOptionList* L = Cast<UDGOptionList>(UI()->Open(TEXT("WB_Setting_OptionList"), 140)))
		L->Fill(Row, Options(Row->Item), Pending[Row->Item], [this, Row](int32 I) { Pending[Row->Item] = I; Changed(); });
}
void UDGOptionList::Fill(UDGOptionRow* Row, const TArray<FText>& T, int32 Sel, TFunction<void(int32)> Fn)
{
	At = Row; UVerticalBox* Box = W<UVerticalBox>(TEXT("ItemPanel")); if (!Box) return;
	for (int32 I = 0; I < T.Num(); ++I)
	{
		UDGScreen* C = UDGScreen::Make(this, TEXT("WB_Setting_ChoiceButton")); Box->AddChildToVerticalBox(C)->SetPadding(FMargin(0, 2));
		C->SetText(TEXT("NavText"), T[I]); Pick(C, I == Sel);
		FJObj N = MakeShared<FJsonObject>(); ByName.Add(FString::Printf(TEXT("Item_%d"), I), C); Children.Add(C);
		C->Btn()->OnPress = [this, Fn, I] { UDGUI* U = UI(); U->Close(this); Fn(I); };
		if (I == Sel) Focus(C->Btn(), true);
	}
	SetRenderOpacity(0);
}
void UDGOptionList::Tick1(float)
{
	UWidget* R = W(TEXT("ListRoot")); UCanvasPanelSlot* S = R ? Cast<UCanvasPanelSlot>(R->Slot) : nullptr; if (!S || !At.IsValid()) return;
	// just under the row it belongs to (or above when there is no room)
	const FGeometry& G = At->GetCachedGeometry(); const FGeometry& Me = GetCachedGeometry();
	const FVector2D A(Me.AbsoluteToLocal(G.LocalToAbsolute(FVector2D(0, 0)))), B(Me.AbsoluteToLocal(G.LocalToAbsolute(G.GetLocalSize()))), H(R->GetCachedGeometry().GetLocalSize()), Sz(Me.GetLocalSize());
	if (USizeBox* X = Cast<USizeBox>(R)) X->SetWidthOverride(B.X - A.X);
	S->SetPosition(FVector2D(A.X, B.Y + H.Y + 4 > Sz.Y ? A.Y - H.Y - 4 : B.Y + 4));
	if (Age > .05f) SetRenderOpacity(1);
}
void UDGOptionList::OnBack() { UI()->SE(TEXT("CancelSelected")); UI()->Close(this); }

// ---------------------------------------------------------------- credits
void UDGCredits::Ready()
{
	Area = WidgetTree->ConstructWidget<UCanvasPanel>(); Area->SetClipping(EWidgetClipping::ClipToBounds);
	if (UBorder* B = W<UBorder>(TEXT("RollArea"))) { B->AddChild(Area); B->SetHorizontalAlignment(HAlign_Fill); B->SetVerticalAlignment(VAlign_Fill); }
	Roll = WidgetTree->ConstructWidget<UVerticalBox>();
	UCanvasPanelSlot* S = Area->AddChildToCanvas(Roll); S->SetAnchors(FAnchors(0, 0, 1, 0)); S->SetAutoSize(true); S->SetOffsets(FMargin(0, 0, 0, 0));
	const FJObj A = FDGData::LoadJson(*(TEXT("Game/EventScript/StaffRoll/") + Data() + TEXT(".json"))); FString Rows(TEXT("DT_StaffRoll")); A->TryGetStringField(TEXT("RowsTable"), Rows); const FJObj T = FDGData::LoadJson(*(TEXT("Game/EventScript/StaffRoll/") + Rows + TEXT(".json")));
	auto Line = [&](const FString& Tx, float Size, FLinearColor C, ETextJustify::Type J)
	{
		UTextBlock* B = WidgetTree->ConstructWidget<UTextBlock>(); FSlateFontInfo F(FDGData::Font(TEXT("Font_Main")), Size, TEXT("Main"));
		B->SetFont(F); B->SetText(FText::FromString(Tx)); B->SetColorAndOpacity(C); B->SetJustification(J); return B;
	};
	auto Col = [](const FJObj& O) { const FJObj* C; return O->TryGetObjectField(TEXT("Color"), C) ? FLinearColor((*C)->GetNumberField(TEXT("R")), (*C)->GetNumberField(TEXT("G")), (*C)->GetNumberField(TEXT("B"))) : FLinearColor::White; };
	TMap<FString, FJObj> Over; for (const FJVal& V : A->GetArrayField(TEXT("CenterOverrides"))) Over.Add(V->AsObject()->GetStringField(TEXT("Text")), V->AsObject());
	TArray<FString> Keys; for (const auto& KV : T->Values) if (FString(*KV.Key) != TEXT("type")) Keys.Add(FString(*KV.Key)); Keys.Sort();
	const FLinearColor RoleC(.8f, .75f, .7f), NameC(1, 1, 1), HeadC(1, .85f, .6f);
	for (const FString& K : Keys)
	{
		const FJObj R = T->GetObjectField(K); const FString L = R->GetStringField(TEXT("Left")), C = R->GetStringField(TEXT("Center")), Rt = R->GetStringField(TEXT("Right"));
		UWidget* X = nullptr;
		if (!C.IsEmpty())
		{
			const FJObj* O = Over.Find(C); bool bImg = false;
			if (O && (*O)->TryGetBoolField(TEXT("bUseImage"), bImg) && bImg)
			{
				UImage* I = WidgetTree->ConstructWidget<UImage>(); I->SetBrushFromTexture(Cast<UTexture2D>(FDGData::Asset(TEXT("/Game/Bacchus/Art/UI/Boot/AA_logo"))));
				const FJObj Z = (*O)->GetObjectField(TEXT("ImageSize")); I->SetDesiredSizeOverride(FVector2D(Z->GetNumberField(TEXT("X")), Z->GetNumberField(TEXT("Y")))); X = I;
			}
			else if (O) { const FJObj St = (*O)->GetObjectField(TEXT("Style")); X = Line(C, St->GetNumberField(TEXT("FontSize")), Col(St), ETextJustify::Center); }
			else X = Line(C, 44, HeadC, ETextJustify::Center);
		}
		else if (!L.IsEmpty() || !Rt.IsEmpty())
		{
			UHorizontalBox* H = WidgetTree->ConstructWidget<UHorizontalBox>();
			auto Put = [&](UWidget* Wd, FMargin P) { UHorizontalBoxSlot* Hs = H->AddChildToHorizontalBox(Wd); Hs->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); Hs->SetVerticalAlignment(VAlign_Center); Hs->SetPadding(P); };
			Put(Line(L, 26, RoleC, ETextJustify::Right), FMargin(0, 0, 30, 0)); Put(Line(Rt, 32, NameC, ETextJustify::Left), FMargin(30, 0, 0, 0)); X = H;
		}
		else { USpacer* Sp = WidgetTree->ConstructWidget<USpacer>(); Sp->SetSize(FVector2D(1, 32)); X = Sp; }
		UVerticalBoxSlot* Vs = Roll->AddChildToVerticalBox(X); Vs->SetPadding(FMargin(0, 5)); Vs->SetHorizontalAlignment(Cast<UImage>(X) ? HAlign_Center : HAlign_Fill);
	}
	OnClick(TEXT("BackButton"), [this] { OnBack(); });
	OnClick(TEXT("ScrollUpButton"), [this] { Pos -= 200; Wait = 2; }); OnClick(TEXT("ScrollDownButton"), [this] { Pos += 200; Wait = 2; });
	if (USlider* Sl = W<USlider>(TEXT("ScrollBar"))) Sl->OnValueChanged.AddDynamic(this, &UDGCredits::Slid);
}
void UDGCredits::Slid(float V) { const float M = FMath::Max(0.f, float(Roll->GetDesiredSize().Y - Area->GetCachedGeometry().GetLocalSize().Y)); Pos = (1 - V) * M; Wait = 2; }
void UDGCredits::Tick1(float Dt)
{
	const float M = FMath::Max(0.f, float(Roll->GetDesiredSize().Y - Area->GetCachedGeometry().GetLocalSize().Y));
	if (Wait > 0) Wait -= Dt; else Pos += Dt * 60;
	Pos = FMath::Clamp(Pos, 0.f, M);
	Cast<UCanvasPanelSlot>(Roll->Slot)->SetPosition(FVector2D(0, -Pos));
	if (USlider* Sl = W<USlider>(TEXT("ScrollBar"))) if (M > 0) { const float V = 1 - Pos / M; if (FMath::Abs(Sl->GetValue() - V) > .0005f) Sl->SetValue(V); }
}
void UDGCredits::OnBack() { UI()->SE(TEXT("CancelSelected")); UI()->Close(this); }

void UDGStaffRoll::Ready()
{
	UDGCredits::Ready(); const FJObj A = FDGData::LoadJson(*(TEXT("Game/EventScript/StaffRoll/") + Data() + TEXT(".json")));
	A->TryGetNumberField(TEXT("TargetDurationSeconds"), Dur); A->TryGetNumberField(TEXT("EndHoldSeconds"), Hold1);
	OnClick(TEXT("SkipButton"), [this] { OnBack(); }); if (UDGScreen* S = Sub(TEXT("SkipButton"))) S->SetLoc(TEXT("LabelText"), TEXT("UI"), TEXT("SYS_05BTN_EVT_000"));
}
void UDGStaffRoll::Tick1(float Dt)
{
	// From below the screen until the last line stands in the middle, in the time the music needs.
	const float H = Area->GetCachedGeometry().GetLocalSize().Y, C = Roll->GetDesiredSize().Y; if (H < 1 || C < 1) return;
	Age += Dt; const float A = FMath::Clamp(Age / FMath::Max(1., Dur - Hold1), 0., 1.);
	Cast<UCanvasPanelSlot>(Roll->Slot)->SetPosition(FVector2D(0, FMath::Lerp(H, H * .5f - C + 40, A))); if (Age > Dur) bDone = true;
}
void UDGStaffRoll::OnBack() { if (!bDone) UI()->SE(TEXT("CancelSelected")); bDone = true; }

// ---------------------------------------------------------------- level gauge, coins
void UDGGauge::Init(int32 XP, int32 L, int32 Diff)
{
	const int32 Mx = UDGProgress::MaxLevel(), N = FMath::Min(L, Mx - 1), Base = UDGProgress::XPFor(N, Diff), Next = UDGProgress::XPFor(N + 1, Diff) - Base, Have = FMath::Clamp(XP - Base, 0, Next);
	SetText(TEXT("Text_CurrentXP"), FString::FromInt(Have)); SetText(TEXT("Text_NextXP"), FString::FromInt(Next));
	SetText(TEXT("Text_CurrentLevel"), FString::FromInt(L)); SetText(TEXT("Text_MaxLevel"), FString::FromInt(Mx));
	if (UProgressBar* P = W<UProgressBar>(TEXT("ProgressBar"))) P->SetPercent(Next ? float(Have) / Next : 1);
}
void UDGCoin::Ready() { Pose(TEXT("In"), 10); Show(TEXT("Overlay_0"), false); Set(UI()->Progress->Coins); OnClick(TEXT("HelpButton"), [this] { UI()->Tutorial(FDGData::Text(TEXT("Help"), TEXT("HELP_030_TITLE")), FDGData::Text(TEXT("Help"), TEXT("HELP_030_TEXT"))); }); }
void UDGCoin::Set(int32 N, bool bAnim)
{
	if (bAnim && N == Goal) return; const int32 By = N - Goal; Goal = N;
	if (!bAnim || !IsVisible()) { Value = N; SetText(TEXT("Money_text"), FString::FromInt(Value)); return; }
	Step = FMath::Max((FMath::Abs(Goal - Value) + 24) / 25, 1); T = 0; SetText(TEXT("Money_text"), FString::FromInt(Value));
	SetText(TEXT("Money_text_ChangeValue"), By > 0 ? FString::Printf(TEXT("+%d"), By) : FString::FromInt(By)); Show(TEXT("Overlay_0"), true, ESlateVisibility::HitTestInvisible); Show(TEXT("Money_text_ChangeValue"), true, ESlateVisibility::HitTestInvisible); Play(TEXT("ShowChangeValue"));
}
void UDGCoin::Tick1(float Dt)
{
	if (Value == Goal) return; T += Dt; bool b = false;
	while (T >= .02f && Value != Goal) { T -= .02f; Value = FMath::Clamp(Goal, Value - Step, Value + Step); b = true; }
	if (b) { SetText(TEXT("Money_text"), FString::FromInt(Value)); Play(TEXT("Update")); if (Value == Goal && bEndAfter) Slide(false); }
}
void UDGCoin::Slide(bool bIn)
{
	const bool bWas = IsVisible(); if (bIn) { if (!bWas) { Stop(TEXT("ShowChangeValue")); Show(TEXT("Overlay_0"), false); } SetVisibility(ESlateVisibility::SelfHitTestInvisible); bEndAfter = false; if (!bShown || !bWas) { bShown = true; Play(TEXT("In")); } return; }
	if (!IsVisible()) { bShown = false; return; } bShown = false; bEndAfter = Value != Goal; if (bEndAfter) return;
	Play(TEXT("In"), [this] { if (!bShown) SetVisibility(ESlateVisibility::Collapsed); }, 2, true);
}
void DGCoinPanel(UDGScreen* H, bool bIn) { if (UDGCoin* C = H ? H->W<UDGCoin>(TEXT("WB_Coin")) : nullptr) C->Slide(bIn); }

// ---------------------------------------------------------------- difficulty
void UDGDifficulty::Ready()
{
	UI()->SE(TEXT("Opendialog"));
	Sel = UI()->Progress->Difficulty;
	OnClick(TEXT("Card_Normal"), [this] { Choose(0); }); OnClick(TEXT("Card_Hard"), [this] { Choose(1); });
	OnClick(TEXT("YesButton"), [this] { TFunction<void(int32)> F = Picked; const int32 D = Sel; UI()->Close(this); if (F) F(D); });
	OnClick(TEXT("NoButton"), [this] { OnBack(); });
	if (UDGScreen* G = Sub(TEXT("WB_GameOver_Gauge"))) G->OnClick(TEXT("HelpButton"), [this] { UI()->Tutorial(FDGData::Text(TEXT("Help"), TEXT("HELP_060_TITLE")), FDGData::Text(TEXT("Help"), TEXT("HELP_060_TEXT"))); });
	Choose(Sel);
}
void UDGDifficulty::Choose(int32 D)
{
	Sel = D; UDGProgress* P = UI()->Progress; const int32 L = UDGProgress::LevelAt(P->TotalXP, D);
	for (int32 I : { 0, 1 }) if (UDGScreen* C = Sub(I ? TEXT("Card_Hard") : TEXT("Card_Normal"))) { if (UWidget* X = C->W(TEXT("Image_Check"))) X->SetVisibility(I == D ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden); }
	if (UDGGauge* G = W<UDGGauge>(TEXT("WB_GameOver_Gauge"))) G->Init(P->TotalXP, L, D);
	SetText(TEXT("Text_AlcoholMax"), FString::FromInt(P->Stat(TEXT("AlcoholMax"), L))); SetText(TEXT("Text_LP"), FString::FromInt(P->Stat(TEXT("LP"), L)));
	SetText(TEXT("Text_InitialHandCount"), FString::FromInt(P->Stat(TEXT("TrickCount"), L))); SetText(TEXT("Text_HandLimit"), FString::FromInt(P->Stat(TEXT("HandLimit"), L)));
}
void UDGDifficulty::OnBack() { UI()->SE(TEXT("CancelSelected")); UI()->Close(this); }
UDGButton* UDGDifficulty::FirstFocus() { return Btn(Sel ? TEXT("Card_Hard") : TEXT("Card_Normal")); }

// ---------------------------------------------------------------- pause menu
/** A card (1 to 10): its rank now, -1 while its drink is locked; and the ranks seen so far. The three basic cards are never new. */
static int32 Known(int32 I) { static const bool bAll = FCString::Stristr(FCommandLine::Get(), TEXT("DGAll")) != nullptr; return bAll ? 3 : dgr::card_known(I - 1); }
static int32 Seen(const UDGProgress* P, int32 I) { return FMath::Max(P->SeenRanks.FindRef(I), I <= 3 ? 1 : 0); }
/** The badge beside Drunken Deception says that something came since the list was last opened; entry 100 keeps how much there was then. */
static int32 KnownAll() { int32 N = 0; for (int32 I = 1; I <= 10; ++I) N += FMath::Max(0, Known(I) + 1); return N; }
static bool AnyNew(const UDGProgress* P) { if (KnownAll() <= P->SeenRanks.FindRef(100)) return false; for (int32 I = 1; I <= 10; ++I) if (Seen(P, I) < Known(I) + 1) return true; return false; }
void UDGSoulScreen::Ready()
{
	// the whole value, and in brackets how much of it the souls add
	UDGUI* U = UI(); UDGProgress* P = U->Progress; int32 Limit, Hand; U->Director()->SoulBonus(Limit, Hand);
	auto Stat = [this](const TCHAR* N, int32 V, int32 E) { const FString S(N); SetText(*(S + TEXT("ValueText")), FString::FromInt(FMath::Max(0, V))); if (W(*(S + TEXT("BonusText")))) { SetText(*(S + TEXT("BonusText")), FString::Printf(TEXT("(+%d)"), E)); Show(*(S + TEXT("BonusText")), E > 0, ESlateVisibility::HitTestInvisible); } };
	Stat(TEXT("AlcoholMax"), dgr::level_max_alc() + Limit, Limit); Stat(TEXT("LP"), dgr::G.lives, 0); Stat(TEXT("InitialHand"), FMath::Min(5, P->Stat(TEXT("TrickCount"))), 0); Stat(TEXT("HandLimit"), P->Stat(TEXT("HandLimit")) + Hand, Hand);
	Show(TEXT("SoulPopup"), false); Souls = U->Director()->SoulList();
	for (int32 I = 0; I < Souls.Num(); ++I) if (UDGScreen* C = AddScreen(TEXT("SoulPanel"), TEXT("WB_GameMenu_SoulButton")))
	{
		Ghosts.Add(C->W<UImage>(TEXT("SoulIcon"))); UDGButton* B = C->Btn(); if (!B) continue;
		B->OnPress = [] {}; B->SoundFocus = TEXT("FocusButton");
		B->OnFocusGained = [this, I] { SetText(TEXT("SoulPopupNameText"), Souls[I].Name); SetText(TEXT("SoulPopupDescriptionText"), Souls[I].Text); Show(TEXT("SoulPopup"), true, ESlateVisibility::HitTestInvisible); };
		B->OnFocusLost = [this] { Show(TEXT("SoulPopup"), false); };
	}
}
UDGButton* UDGSoulScreen::FirstFocus() { return Btn(TEXT("OkButton")); }
void UDGGameMenu::Ready()
{
	UDGUI* U = UI(); UDGProgress* P = U->Progress;
	U->SE(TEXT("OpenMenu")); Play(TEXT("In"));
	U->Director()->Sync();
	SetText(TEXT("CoinText"), FString::FromInt(P->Coins));
	SetText(TEXT("GameLevelRoundText"), FText::Format(UIText(TEXT("SYS_05BTN_TURN_000")), P->GameLevel).ToString() + TEXT("   ") + FText::Format(UIText(TEXT("SYS_05BTN_TURN_010")), P->Round).ToString());
	const int32 Turn = U->Director()->MatchTurn(); Show(TEXT("TurnText"), Turn > 0); if (Turn > 0) SetText(TEXT("TurnText"), UIText(TEXT("SYS_05BTN_TURN_020")).ToString() + FString::Printf(TEXT(" %d"), Turn));
	SetText(TEXT("PlayerLevelText"), FString::FromInt(P->Level)); SetText(TEXT("PlayerLevelMaxText"), TEXT("/") + FString::FromInt(UDGProgress::MaxLevel()));
	const int32 N = FMath::Min(P->Level, UDGProgress::MaxLevel() - 1), Base = UDGProgress::XPFor(N, P->Difficulty), Next = UDGProgress::XPFor(N + 1, P->Difficulty) - Base, Have = FMath::Clamp(P->TotalXP - Base, 0, Next);
	SetText(TEXT("XPText"), FString::Printf(TEXT("%d/%d"), Have, Next)); if (UProgressBar* B = W<UProgressBar>(TEXT("XPBar"))) B->SetPercent(Next ? float(Have) / Next : 1);
	Super::Ready();
	// CS_Battle_Pose: a word from her when the game is paused
	U->After(.05f, [Me = TWeakObjectPtr<UDGGameMenu>(this)] { if (Me.IsValid()) if (UDGDialogue* D = Me->W<UDGDialogue>(TEXT("WB_MainGame_DialogueText"))) { const FString K = FString::Printf(TEXT("SYS_POSE_%03d"), FMath::RandRange(0, 4) * 10); if (Me->UI()->Director()->Remark(K)) D->Say(FDGData::Text(TEXT("System"), K), 1.5f); } });
	Show(TEXT("TrickNewBadge"), AnyNew(P), ESlateVisibility::HitTestInvisible);
	OnClick(TEXT("TrickListButton"), [this, U, P] { U->Open(TEXT("WB_TrickList"), 60); Show(TEXT("TrickNewBadge"), AnyNew(P)); });
	OnClick(TEXT("SettingButton"), [U] { U->Open(TEXT("WB_Setting"), 120); });
	OnClick(TEXT("TitleButton"), [this, U] { U->Confirm(TEXT("UI"), TEXT("SYS_05BTN_MNU_040"), [this, U](bool b) { if (b) Leave([U] { U->GoTitle(); }); }); });
	OnClick(TEXT("QuitButton"), [this, U] { U->Confirm(TEXT("UI"), TEXT("SYS_05BTN_MNU_041"), [this, U](bool b) { if (b) Leave([this, U] { U->Director()->TitleLine(TEXT("CS_Menu_Exit"), [U] { UKismetSystemLibrary::QuitGame(U, nullptr, EQuitPreference::Quit, false); }); }); }); });
	OnClick(TEXT("BackButton"), [this] { OnBack(); });
	UGameplayStatics::SetGamePaused(this, true);
}
void UDGSoulScreen::Tick1(float)
{
	for (int32 I = 0; I < Souls.Num() && I < Ghosts.Num(); ++I)
	{
		const TArray<TObjectPtr<UTexture2D>>& F = Souls[I].Frames; UImage* M = Ghosts[I].Get(); if (!M || !F.Num()) continue;
		UTexture2D* T = F[int32(Age * 10) % F.Num()]; if (M->GetBrush().GetResourceObject() != T) M->SetBrushResourceObject(T);
	}
}
UDGButton* UDGGameMenu::FirstFocus() { return Btn(TEXT("TrickListButton")); }
void UDGGameMenu::Leave(TFunction<void()> Then)
{
	UDGUI* U = UI(); U->LockInput(true); U->StopBGM(1);
	Play(TEXT("Exit"), [this, Then] { UGameplayStatics::SetGamePaused(this, false); Then(); });
}
void UDGGameMenu::OnBack()
{
	if (bLeaving) return; bLeaving = true;
	UDGUI* U = UI(); U->SE(TEXT("CancelSelected"));
	Play(TEXT("Out"), [this, U] { UGameplayStatics::SetGamePaused(this, false); U->Close(this); });
}

// ---------------------------------------------------------------- Drunken Deception list
static FJObj Card(int32 N) { return FDGData::LoadJson(FString::Printf(TEXT("Game/Gameplay/MainGame/SkillItem/DA_SkillItemV2_%04d.json"), N)); }
static FString CardIcon(int32 N, int32 Rank)
{
	const FJObj C = Card(N); const FJObj *M, *A; const TArray<FJVal>* I;
	if (C && C->TryGetObjectField(TEXT("SkillDataMap"), M) && (*M)->TryGetObjectField(TEXT("ActiveSkill"), A) && (*A)->TryGetArrayField(TEXT("Icons"), I) && I->IsValidIndex(Rank)) return TEXT("/Game/Bacchus/Art/Prop/Card/") + (*I)[Rank]->AsString();
	return TEXT("/Game/Bacchus/Art/Prop/Card/T_CARD_I_99_Background");
}
void UDGTrickList::Ready()
{
	UDGProgress* P = UI()->Progress; if (Name == TEXT("WB_TrickList")) { P->SeenRanks.Add(100, KnownAll()); UI()->Save(); }
	for (int32 I = 1; I <= 10; ++I)
	{
		UHorizontalBox* Row = W<UHorizontalBox>(I <= 3 ? /* TopRowCount */ TEXT("TopRow") : TEXT("BottomRow"));
		FJObj N = MakeShared<FJsonObject>(); N->SetStringField(TEXT("n"), FString::Printf(TEXT("Card_%d"), I)); N->SetStringField(TEXT("c"), TEXT("WB_TrickList_Card")); N->SetObjectField(TEXT("p"), MakeShared<FJsonObject>());
		UDGScreen* C = Cast<UDGScreen>(Add(N, Row)); if (!C) continue;
		const int32 Best = Known(I); const bool bKnown = Best >= 0;
		C->SetImage(TEXT("CardImage"), bKnown ? CardIcon(I, Best) : TEXT("/Game/Bacchus/Art/Prop/Card/T_CARD_I_99_Background"));
		C->Show(TEXT("NewBadge"), Seen(P, I) < Best + 1, ESlateVisibility::HitTestInvisible);
		UDGButton* B = C->Btn();
		B->OnPress = [this, I, bKnown] { if (bKnown) Ranks(I); else UI()->SE(TEXT("Error")); };
		UWidget* Body = C->W(TEXT("Overlay_Root")); Body->SetRenderTransformPivot(FVector2D(.5f, .5f));
		Grow[I - 1] = FGrow{ Body }; B->OnFocusGained = [this, I] { Grow[I - 1].To(1.1f); }; B->OnFocusLost = [this, I] { Grow[I - 1].To(1); };
	}
	if (Name == TEXT("WB_TrickList")) for (int32 I = 10; I > 0; --I) if (Seen(P, I) < Known(I) + 1) First = I; // the first new one
	Show(TEXT("RankDialogDim"), false); Show(TEXT("RankPopupOnRight"), false);
	OnClick(TEXT("BackButton"), [this] { OnBack(); }); bResult = Name == TEXT("WB_SoulTrickResult"); if (bResult) { SetRenderOpacity(0); Bars(); }
}
void UDGTrickList::Tick1(float Dt)
{
	if (bResult) SetRenderOpacity(FMath::Min(1.f, Age / .2f));
	// BCS_TrickCardFocusScaleSettings: 1.1 times as large in .14 s, a tenth too far on the way; back in .09 s
	for (FGrow& G : Grow) if (G.Body.IsValid() && G.Now != G.End)
	{
		const bool bUp = G.End > G.From; G.T += FMath::Clamp(Dt, 0.f, 1 / 30.f); const float A = FMath::Min(1.f, G.T / (bUp ? .14f : .09f)), U = A - 1;
		G.Now = A >= 1 ? G.End : G.From + (G.End - G.From) * (bUp ? 1 + U * U * (2.70158f * U + 1.70158f) : 1 - U * U); G.Body->SetRenderScale(FVector2D(G.Now, G.Now));
	}
}
/** After a soul: OK, and Back only while a card is open. */
void UDGTrickList::Bars() { if (!bResult) return; Show(TEXT("OkButton"), !OpenCard); Show(TEXT("BackButton"), OpenCard != 0); Show(TEXT("BackGuideGlyph"), OpenCard != 0, ESlateVisibility::HitTestInvisible); }
void UDGTrickList::Ranks(int32 I)
{
	OpenCard = I; UDGProgress* P = UI()->Progress; UVerticalBox* Box = W<UVerticalBox>(TEXT("RankPopupOnRight")); if (!Box) return;
	Box->ClearChildren(); UI()->SE(TEXT("OpenInfoPanel"));
	const FJObj C = Card(I); const TArray<FJVal>* Req = nullptr; if (C) C->TryGetArrayField(TEXT("RankRequiredAlcohol"), Req);
	const int32 Best = Known(I);
	for (int32 R = 0; R < 4; ++R)
	{
		UDGScreen* S = UDGScreen::Make(this, TEXT("WB_TrickList_RankPanel")); Box->AddChildToVerticalBox(S);
		const bool bKnown = R <= Best; const FText Q = UIText(TEXT("SYS_05BTN_MNU_050"));
		S->SetText(TEXT("NameText"), bKnown ? FText::FromString(FDGData::Text(TEXT("Trick"), FString::Printf(TEXT("SYS_00TRK_%02d_00"), I)).ToString() + TEXT(" ") + FDGData::Text(TEXT("Trick"), FString::Printf(TEXT("SYS_00TRK_00_%02d"), R + 1)).ToString()) : Q);
		S->SetText(TEXT("DescriptionText"), bKnown ? FDGData::Text(TEXT("Trick"), FString::Printf(TEXT("SYS_00TRK_%02d_%02d"), I, R + 1)) : Q);
		S->SetText(TEXT("RequiredAlcoholText"), FText::Format(UIText(TEXT("SYS_05BTN_MNU_051")), bKnown && Req && Req->IsValidIndex(R) ? FText::AsNumber(dgr::card_need(I - 1, R)) : Q));
		S->Show(TEXT("NewBadge"), bKnown && Seen(P, I) < R + 1, ESlateVisibility::HitTestInvisible);
	}
	// seen once is enough: gone from the card and the menu, and it stays that way
	P->SeenRanks.Add(I, Best + 1); P->SeenRanks.Add(100, KnownAll()); UI()->Save(); if (UDGScreen* K = Sub(*FString::Printf(TEXT("Card_%d"), I))) K->Show(TEXT("NewBadge"), false);
	Show(TEXT("RankDialogDim"), true, ESlateVisibility::Visible); Show(TEXT("RankPopupOnRight"), true);
	// BCS_TrickImageLibrary::ApplyTrickDescriptionImage: what the card is about, large, left of the ranks (fits into 720 x 720 times the card's own scale)
	if (UImage* Pic = W<UImage>(TEXT("TrickImageOnRight")))
	{
		FString Tex; double Size = 1; UTexture2D* X = nullptr; if (C && Best >= 0 && C->TryGetStringField(TEXT("DescriptionImage"), Tex)) X = Cast<UTexture2D>(FDGData::Asset((Tex.StartsWith(TEXT("T_BOTTLE")) ? TEXT("/Game/Bacchus/Art/Prop/Drink/Texture/") : TEXT("/Game/Bacchus/Art/Prop/Glass/Texture/T_GLASS_A_TYPEA_SELECT/")) + Tex));
		if (C) C->TryGetNumberField(TEXT("DescriptionImageScale"), Size);
		if (X) { const FVector2D Full(X->GetSizeX(), X->GetSizeY()); Pic->SetBrushFromTexture(X); Pic->SetDesiredSizeOverride(Full * (FMath::Min(720 / Full.X, 720 / Full.Y) * Size)); }
		Pic->SetVisibility(X ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (UWidget* A = W(TEXT("CardArea"))) A->SetIsEnabled(false); Bars();
}
UDGButton* UDGTrickList::FirstFocus() { return OpenCard ? nullptr : Btn(*FString::Printf(TEXT("Card_%d"), First)); }
void UDGTrickList::CloseRanks() { OpenCard = 0; Bars(); Show(TEXT("RankDialogDim"), false); Show(TEXT("RankPopupOnRight"), false); Show(TEXT("TrickImageOnRight"), false); if (UWidget* A = W(TEXT("CardArea"))) A->SetIsEnabled(true); }
void UDGTrickList::OnBack() { if (bResult && !OpenCard) return; UI()->SE(TEXT("CancelSelected")); if (OpenCard) CloseRanks(); else UI()->Close(this); }

// ---------------------------------------------------------------- notes
static FString TipTable(const FString& Key) { return Key.StartsWith(TEXT("SYS_DIALOGUE")) ? TEXT("UI") : TEXT("Item"); }
static TArray<FString> TipKeys()
{
	TArray<FString> O; if (FJObj D = FDGData::LoadJson(TEXT("Game/Gameplay/MainGame/Tips/DA_Tips.json"))) for (const FJVal& V : D->GetArrayField(TEXT("Entries"))) O.Add(V->AsObject()->GetStringField(TEXT("TextKey")));
	return O;
}
int32 UDGTips::Pages() const { return FMath::Max(1, FMath::DivideAndRoundUp(TipKeys().Num(), 18)); }
void UDGTips::Ready()
{
	OnClick(TEXT("BackButton"), [this] { OnBack(); });
	OnClick(TEXT("PreviousPageButton"), [this] { Page = (Page + Pages() - 1) % Pages(); Fill(); }); OnClick(TEXT("NextPageButton"), [this] { Page = (Page + 1) % Pages(); Fill(); });
	const bool b = Pages() > 1; Show(TEXT("PreviousPageButton"), b); Show(TEXT("NextPageButton"), b); Show(TEXT("PageText"), b);
	Fill();
}
void UDGTips::Fill()
{
	UUniformGridPanel* G = W<UUniformGridPanel>(TEXT("EntryGrid")); if (!G) return;
	Focus(nullptr, true);
	for (int32 I = Children.Num() - 1; I >= 0; --I) if (Children[I]->Name == TEXT("WB_TipsList_Entry")) Children.RemoveAt(I);
	G->ClearChildren(); const TArray<FString> K = TipKeys(); UDGProgress* P = UI()->Progress; const bool bAll = FCString::Stristr(FCommandLine::Get(), TEXT("DGAll")) != nullptr;
	SetText(TEXT("PageText"), FString::Printf(TEXT("%d / %d"), Page + 1, Pages()));
	for (int32 I = Page * 18; I < FMath::Min(K.Num(), (Page + 1) * 18); ++I)
	{
		UDGScreen* E = UDGScreen::Make(this, TEXT("WB_TipsList_Entry")); Children.Add(E);
		UUniformGridSlot* S = G->AddChildToUniformGrid(E, (I % 18) / 3, I % 3); (void)S;
		const bool bHas = bAll || P->Tips.Contains(K[I]) || (K[I].StartsWith(TEXT("SYS_DIALOGUE_FEMMEART_")) && P->Tips.Contains(TEXT("PaintingMemo") + K[I].Right(2))); const FString Key = K[I];
		if (bHas) E->SetLoc(TEXT("EntryText"), TipTable(Key), Key + TEXT("_TITLE")); else E->SetText(TEXT("EntryText"), FString(TEXT("？？？？？")));
		E->Show(TEXT("NewBadge"), bHas && !P->ReadTips.Contains(Key), ESlateVisibility::HitTestInvisible);
		E->Btn()->OnPress = [this, bHas, Key, E]
		{
			if (!bHas) { UI()->SE(TEXT("Error")); return; }
			UI()->SE(TEXT("Memo_Open")); UI()->Progress->ReadTips.AddUnique(Key); E->Show(TEXT("NewBadge"), false);
			UI()->Tutorial(FDGData::Text(TipTable(Key), Key + TEXT("_TITLE")), FDGData::Text(TipTable(Key), Key + TEXT("_TEXT")));
		};
	}
}
bool UDGTips::OnKey(const FKey& K)
{
	const int32 D = (K == EKeys::Q || K == EKeys::Gamepad_LeftShoulder) ? -1 : (K == EKeys::E || K == EKeys::Gamepad_RightShoulder) ? 1 : 0;
	if (!D || Pages() < 2) return false; Page = (Page + D + Pages()) % Pages(); Fill(); UI()->SE(TEXT("SwitchTab")); return true;
}
UDGButton* UDGTips::FirstFocus() { for (UDGScreen* C : Children) if (C->Name == TEXT("WB_TipsList_Entry")) return C->Btn(); return nullptr; }
void UDGTips::OnBack() { UI()->SE(TEXT("CancelSelected")); UI()->Close(this); }

// ---------------------------------------------------------------- at the bar
void UDGMainGame::Ready()
{
	if (UDGRound* R = W<UDGRound>(TEXT("RoundTurnCount"))) R->Set(UI()->Progress->GameLevel, UI()->Progress->Round, 1);
	 OnClick(TEXT("GameMenuOpenButton"), [this] { OnBack(); }); }
void UDGMainGame::OnBack() { UI()->Open(TEXT("WB_GameMenu"), 50); }
