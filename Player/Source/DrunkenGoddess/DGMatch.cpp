// One round against Femme, in the order of the original's GA_MainGameState_* steps.
#include "DGDirector.h"
#include "DGCrumb.h"
#include "DGAssets.h"
#include "DGTouch.h"
#include "DGFemme.h"
#include "DGMatchUI.h"
#include "DGMenus.h"
#include "DGSearch.h"
#include "DGStage.h"
#include "DGUI.h"
#include "DGMod.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/HorizontalBox.h"
#include "GameFramework/PlayerController.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/OverlaySlot.h"
#include "Components/Image.h"
#include "Components/AudioComponent.h"
#include "Components/VerticalBox.h"
#include "Components/WidgetSwitcher.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMeshActor.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "MediaPlayer.h"
using namespace dgr;

static const TCHAR* BottleArt[D_COUNT] = { TEXT("00_Hellmouth_010"), TEXT("00_Hellquila_020"), TEXT("01_Water_030"), TEXT("01_Hellspiritus_040"), TEXT("01_Lucifabsinthe_050"), TEXT("01_Belphemead_060"), TEXT("01_Asmoretto_070"), TEXT("01_Satavodka_080"), TEXT("01_Mamontreau_090"), TEXT("01_Leviavit_100"), TEXT("01_Beelzebourbon_110"), TEXT("01_Astarquila_120") };
static FString BottlePic(int32 D) { return FString(TEXT("/Game/Bacchus/Art/Prop/Drink/Texture/T_BOTTLE_I_")) + BottleArt[D]; }
static FText DrinkName(int32 D) { return FDGData::Text(TEXT("Drink"), FString::Printf(TEXT("SYS_02BOT_%d_00"), (D + 1) * 10)); }
static FText U_(const TCHAR* K) { return FDGData::Text(TEXT("UI"), K); }
static FText RuleName(int32 R) { return R ? FDGData::Text(TEXT("FamRule"), FString::Printf(TEXT("SYS_01RUL_%02d_00"), R)) : FText(); }
static FText RuleBody(int32 R) { return R ? FDGData::Text(TEXT("FamRule"), FString::Printf(TEXT("SYS_01RUL_%02d_01"), R)) : FText(); }
static int32 CardNum(int32 T) { return T == C_LIVER ? 101 : T == C_BADBUZZ ? 201 : T + 1; }
static FDGCard CardOf(int32 I, bool bAll = false) { FDGCard C; const char* W = nullptr; C.Num = CardNum(G.hand[I].type); C.Rank = card_rank(I); C.bUsable = bAll || card_usable(I, &W); if (!C.bUsable) { const FString S = W ? FString(UTF8_TO_TCHAR(W)) : FString(); C.Deny = S.StartsWith(TEXT("Not drunk")) ? 3 : cards[G.hand[I].type].passive ? 2 : 4; } return C; }
static const TCHAR* BattleScript[10] = { TEXT("Check"), TEXT("TwoHand"), TEXT("CoolDown"), TEXT("DemonBlessing"), TEXT("MadnessBell"), TEXT("Breakthrough"), TEXT("Doping"), TEXT("HeavenHell"), TEXT("PukeyKiss"), TEXT("ResetShot") };
static const TCHAR* BattleMovie[10] = { TEXT("LIGHTER_A"), TEXT("TWOHAND_A"), TEXT("ICEPICK_A"), TEXT("PRAY_A"), TEXT("BELL_A"), TEXT("HAMMER_A"), TEXT("DOPING_A"), TEXT("COINTOSS_A_01"), TEXT("PUKEYKISS_A"), TEXT("RESETSHOT_A") };

FString UDGDirector::CutIn()
{
	auto K = [](int32 R) -> FString { switch (R) { case 1: case 2: case 13: case 14: case 17: case 19: return TEXT("Rule"); case 3: case 4: case 6: case 8: case 11: return TEXT("Bottle"); case 7: case 9: case 12: case 15: case 16: return TEXT("Card"); } return FString(); };
	const FString A = K(G.rule[0]), B = K(G.rule[1]); if (A.IsEmpty() && B.IsEmpty()) return TEXT("None"); if (A.IsEmpty() || B.IsEmpty()) return A + B;
	auto O = [](const FString& X) { return X == TEXT("Bottle") ? 0 : X == TEXT("Rule") ? 1 : 2; }; return O(A) <= O(B) ? A + B : B + A;
}

// ---------------------------------------------------------------- what is on screen
void UDGDirector::Hud(bool b)
{
	UDGUI* U = UI(); if (!Hud0 || !Hud0->IsInViewport()) { if (!b) return; Hud0 = U->Open(TEXT("WB_MainGame"), 0); Hud0->Show(TEXT("SelectGlassGuide"), false); Hud0->OnClick(TEXT("StatusCheckButton"), [this] { Spawn(ChangeAnim(), TEXT("status")); }); }
	// the banner and the rule only come in for the bottles, the rule also while a glass is chosen
	for (const TCHAR* N : { TEXT("RoundTurnCount"), TEXT("CurrentFamRule") }) Hud0->Show(N, false); Hud0->Show(TEXT("GameMenuOpenButton"), b); Hud0->Show(TEXT("WB_Coin"), false); Hud0->Show(TEXT("StatusCheckButton"), false); if (b) HudNumbers();
}
void UDGDirector::HudNumbers()
{
	UI()->Board()->Set(G.f_alc, G.f_max, G.p_alc, G.p_max); if (!Hud0) return;
	if (UDGRound* R = Hud0->W<UDGRound>(TEXT("RoundTurnCount"))) R->Set(G.level, G.round, G.turn);
	if (UDGRule* R = Hud0->W<UDGRule>(TEXT("CurrentFamRule"))) R->Set(RuleName(G.rule[0]), RuleName(G.rule[1]));
	if (UDGCoin* C = Hud0->W<UDGCoin>(TEXT("WB_Coin"))) C->Set(G.coins, true); Sync();
}
static int32 MusicLevelNo() { return G.challenge ? FMath::Clamp(G.ch_l4 ? 4 : fam_table_level(), 1, 5) : G.level; }
/** BCS_AudioDirector_MainGame: SearchBGM of the level after a win and in the opening, LoseSearchBGM (bgm160) after a loss. */
void UDGDirector::SearchMusic(bool bWin)
{
	FString S = TEXT("bgm160"); if (bWin) { const FJObj J = FDGData::LoadJson(FString::Printf(TEXT("Game/Gameplay/MainGame/Level/DA_GameLevel_%02d.json"), MusicLevelNo())); if (!J || !J->TryGetStringField(TEXT("SearchBGM"), S)) S = TEXT("bgm070"); }
	S = FPaths::GetBaseFilename(S); S.ReplaceInline(TEXT("-"), TEXT("_")); UI()->BaseBGM(S, 1, 1, false);
}
/** The battle music grows with the higher of the two intoxications (BattleBGMByAlcohol). */
void UDGDirector::Music()
{
	const int32 L = MusicLevelNo(); const FJObj J = FDGData::LoadJson(FString::Printf(TEXT("Game/Gameplay/MainGame/Level/DA_GameLevel_%02d.json"), L)); const TArray<FJVal>* A; FString S;
	const float H = FMath::Max(HighMusic, (float)FMath::Max(G.p_alc, G.f_alc)); HighMusic = H;
	if (J && J->TryGetArrayField(TEXT("BattleBGMByAlcohol"), A)) for (const FJVal& V : *A) if (H >= V->AsObject()->GetNumberField(TEXT("MinAlcohol"))) S = V->AsObject()->GetStringField(TEXT("Sound"));
	if (!S.IsEmpty()) { S.ReplaceInline(TEXT("-"), TEXT("_")); UI()->BaseBGM(S, 2, 2, MusicOf == L); MusicOf = L; }
}
static float Keys(const float (*K)[3], int32 N, float T) { if (T <= K[0][0]) return K[0][1]; for (int32 I = 1; I < N; ++I) if (T < K[I][0]) { const float D = K[I][0] - K[I - 1][0], S = (T - K[I - 1][0]) / D, S2 = S * S, S3 = S2 * S; return (2 * S3 - 3 * S2 + 1) * K[I - 1][1] + (S3 - 2 * S2 + S) * D * K[I - 1][2] + (3 * S2 - 2 * S3) * K[I][1] + (S3 - S2) * D * K[I][2]; } return K[N - 1][1]; }
static float SwayAt(float T) { static const float K[6][3] = { { -.4482f, -.3147f, 0 }, { 0, .0008f, 0 }, { .4601f, 1.2258f, .0743f }, { 1.0157f, .0737f, -1.8567f }, { 1.5443f, -.7866f, -.0861f }, { 2, 0, 0 } }; return Keys(K, 6, T) * .5f; }
static float SwayTurn(float T) { static const float K[6][3] = { { -.5f, -1, 0 }, { 0, 0, 0 }, { .5f, 1, 0 }, { 1, 0, -2 }, { 1.5f, -1, 0 }, { 2, 0, 0 } }; return Keys(K, 6, T) * 8; }
static const FVector Spot[3] = { FVector(-26.6, -142, 120.5), FVector(0, -142, 120.5), FVector(26.6, -142, 120.5) };
void UDGDirector::GlassesClear() { for (auto* L : { &Glass, &GlassNo, &Ring }) { for (auto& S : *L) if (IsValid(S)) S->Destroy(); L->Reset(); } }
void UDGDirector::GlassLook(int32 I, bool bHot)
{
	if (!Glass.IsValidIndex(I) || !IsValid(Glass[I])) return; const glass_t& X = G.glass[I]; const FVector At = GlassAt[I];
	const bool bEvent = Labels.Num() > 0; if (!IsValid(Ring[I])) { Ring[I] = ADGSprite::Make(GetWorld(), At + FVector(0, 1, .6), 18); Ring[I]->Picture(TEXT("/Game/Bacchus/Art/Effect/Glass/T_MAT_CIRCLE"), 21); Ring[I]->SetActorRotation(FRotator(0, 0, -78)); Ring[I]->SetActorHiddenInGame(true); }
	if (!IsValid(GlassNo[I])) GlassNo[I] = ADGSprite::Make(GetWorld(), At, 24);
	const bool bThere = !X.removed && X.taken == WHO_NONE; GlassNo[I]->SetActorHiddenInGame(!bThere || (bEvent && !Labels.IsValidIndex(I))); GlassNo[I]->Number(FMath::Clamp<int32>(X.abv, -99, 99), !X.known, bHot, 10.5f, bHot ? 6.f : 8.4f, bHot ? 5.4f : 7.2f); /* Update Text V2: planes at 7, pointed at 5, under a holder of .6 or .8; three signs 12 and 9 (WideNumberSpacing) */ GlassNo[I]->Mark(bHot ? 5 : 4); if (Labels.IsValidIndex(I)) GlassNo[I]->Label(Labels[I], bHot); GlassNo[I]->SetActorScale3D(FVector(bHot ? 1.333f : 1.f));
	Glass[I]->Tint(FLinearColor::White * (bHot ? 2.f : 1.f)); Ring[I]->Tint(FLinearColor(2.2f, 1.9f, 2.1f)); Ring[I]->SetActorHiddenInGame(!bThere || !X.known || bEvent);
}
/** BP_Glass.Select: its number turns red and grows, the glass is snatched away. */
FDGCo UDGDirector::TakeGlass(int32 I)
{
	if (!Glass.IsValidIndex(I) || !IsValid(Glass[I])) co_return;
	GlassLook(I, true); Glass[I]->Anim(TEXT("PF_GLASS_A_TYPEA_SELECT"), 30.f, false, true); co_await Wait(.36f);
	if (GlassNo.IsValidIndex(I) && IsValid(GlassNo[I])) GlassNo[I]->SetActorHiddenInGame(true); if (Ring.IsValidIndex(I) && IsValid(Ring[I])) Ring[I]->SetActorHiddenInGame(true);
}
void UDGDirector::NumberSway(float Dt)
{
	// NS_Glass: the ring under an opened glass breathes, a tenth larger and back in five seconds, after growing in for half a second
	for (int32 I = 0; I < Ring.Num(); ++I) if (IsValid(Ring[I])) { if (Ring[I]->IsHidden()) RingT[I] = 0; else { RingT[I] += Dt; Ring[I]->SetActorScale3D(FVector(FMath::Clamp(RingT[I] * 2, .001f, 1.f) * (1 + .1f * (FMath::Sin(RingT[I] * 1.256637f) * .5f + .5f)))); } }
	for (int32 I = 0; I < GlassNo.Num() && I < Glass.Num(); ++I) if (IsValid(GlassNo[I]) && IsValid(Glass[I]))
	{
		GSwayT[I] = FMath::Fmod(GSwayT[I] + Dt * GSwayV[I], 1.95f); const float L = SwayAt(GSwayT[I]);
		const FRotator Rt(SwayTurn(GSwayT[I]), 0, 0); GlassNo[I]->SetActorLocation(Glass[I]->GetActorLocation() + FVector(L, 2 + L, 10 + L) + Rt.RotateVector(FVector(0, 0, 5.4 * GlassNo[I]->GetActorScale3D().X))); GlassNo[I]->SetActorRotation(Rt); // 9 above the holder, which turns
	}
}
void UDGDirector::GlassesMake(bool bStart)
{
	GlassesClear(); Glass.SetNum(3); GlassNo.SetNum(3); Ring.SetNum(3);
	for (int32 I = 0; I < 3; ++I)
	{
		GSwayT[I] = FMath::FRandRange(0.f, 1.95f); GSwayV[I] = FMath::FRandRange(.3f, .8f); GlassAt[I] = Spot[I]; Glass[I] = ADGSprite::Make(GetWorld(), Spot[I] + FVector(0, 0, 10.7), 20); TWeakObjectPtr<ADGSprite> S = Glass[I];
		if (bStart) S->Anim(TEXT("PF_GLASS_A_TYPEA_START"), 30.f, false, false, [S] { if (S.IsValid()) S->Anim(TEXT("PF_GLASS_A_TYPEA_LOOP"), 30.f, true); }); else S->Anim(TEXT("PF_GLASS_A_TYPEA_LOOP"), 30.f, true); GlassLook(I);
	}
}
void UDGDirector::TrayHide() { if (IsValid(Beam)) Beam->Destroy(); Beam = nullptr; if (IsValid(Tray)) Tray->Destroy(); Tray = nullptr; for (auto* L : { &Bottle, &BottleNo, &BottleAura }) { for (auto& S : *L) if (IsValid(S)) S->Destroy(); L->Reset(); } }

// ---------------------------------------------------------------- the round
FDGCo UDGDirector::Match()
{
	UDGUI* U = UI(); const bool bEvent = Mode == EMode::Event; Mode = EMode::Match; DGCrumb(FString::Printf(TEXT("scene: match, level %d"), G.level)); SearchClear(); PropsClear(); FDGAssets::Tidy(); U->LockInput(false); Drop(Hands); ComicClose(); DofK.Set(0); bComicSkip = true; G.where = 0; G.in_room = false; FamMaxWas = G.f_max; bKeysHidden = bFragmentHidden = false; /* hidden by a script only until the match (CS_EVENT_060_01) */ if (G.level < 4 && level_can_advance()) level_advance(); Snap(SnapBattle); SaveRun();
	if (!bEvent) U->SE(TEXT("SwitchPhase")); Layer(TEXT("Match"), true); View(EView::Normal, bEvent ? .5f : 0); PresLevel = 0; if (!bEvent) MoveCam(FVector::ZeroVector, FRotator::ZeroRotator, 0); Fov.Set(0); Femme()->SetActorHiddenInGame(false); HighMusic = -1; MusicOf = 0; WinCoins = 0; bOverkill = false; bCheer = bStatusView = false;
	for (auto& KV : Extra) Drop(KV.Value); Extra.Reset(); Drop(Film); Drop(Ending); Dark.To(0, 0); DarkAdd.Set(0); Labels.Reset(); FreeGlass.Reset(); GlassesClear();
	round_start(); bDrunk = true; DrunkAt = FIntPoint(-1, -1); if (FParse::Param(FCommandLine::Get(), TEXT("DGWin"))) G.f_max = 1; if (FParse::Param(FCommandLine::Get(), TEXT("DGLose"))) G.p_max = 1; bBoard = true; U->Board()->SetActorHiddenInGame(false); Hud(true); FamIdle(); Music();
	const int32 Forced = FDGMod::Get().Result; FDGMod::Get().Result = 0;
	// GA_MainGameState_Start: the opening script runs at once (the level openings wait for this very fade), the picture comes up half a second later
	{ const double T0 = Now; U->After(.5f, [this] { if (Mode == EMode::Match) Fade.To(0, 1); }); if (Forced) { Fstop.Set(.45f); DofK.Set(1); } /* as that script does */ else co_await Run(TEXT("CS_Battle_Start")); co_await Until([this, T0] { return Now >= T0 + .5; }); } G.level_advanced = false; G.retry = false; if (Comic) ComicClose(); if (Fade.A1 > 0) Fade.To(0, 1); Hud(true); Layer(TEXT("Match"), true); MoveCam(FVector::ZeroVector, FRotator::ZeroRotator, .3f);
	if (Next != ENext::None) co_return;
	int32 R = 0;
	for (;;)
	{
		if (Forced) { const bool bOver = Forced == 4; G.p_alc = Forced == 1 || bOver ? G.p_max / 2 : G.p_max; G.f_alc = Forced == 2 ? G.f_max / 2 : G.f_max + (bOver ? 10 : 0); /* victory_coins: 10 over her limit is an overkill */ HudNumbers(); R = bOver ? 1 : Forced; break; } // the test menu ends it here
		co_await Bottles(); Spawn(Shuffle(), TEXT("shuffle")); co_await Wait(.8f); co_await Cards(); if (Next != ENext::None) co_return;
		co_await Drink(); if (Next != ENext::None) co_return; R = result(); if (R) break; bCheer = false;
		co_await DrawCards(); end_turn(); co_await FamRule();
	}
	UE_LOG(LogTemp, Display, TEXT("DG: round over, result %d (Femme %d/%d, you %d/%d, turn %d)"), R, G.f_alc, G.f_max, G.p_alc, G.p_max, G.turn);
	Vig.To(0, .3f); Hush(); G.gauge = 0; G.last_p_alc = G.p_alc;
	if (R == 1)
	{
		WinCoins = victory_coins(&bOverkill); add_coins(WinCoins); const bool bFirst = !G.challenge && G.level == 1 && !G.fam_won; G.fam_won = true; /* MarkFamWon */ G.search_win = true; bNextWin = true;
		co_await Run(bFirst ? TEXT("CS_EVENT_010_00") : TEXT("CS_Battle_Win")); if (Next == ENext::Title || Next == ENext::Retry || Next == ENext::Match) co_return;
		if (Next == ENext::None) { SearchSetup(true, false, false); Next = ENext::Search; } bNextWin = true;
	}
	else if (R == 2)
	{
		if (G.lives <= 0) { RetryFrom = 0; co_await Run(TEXT("CS_EVENT_020_00")); if (Next == ENext::None) { co_await Run(TEXT("CS_Battle_GameOver")); if (Next == ENext::None) co_await Growth(FText(), false, true); } if (Next == ENext::None) Next = ENext::Title; co_return; }
		co_await Run(TEXT("CS_Battle_Lose")); if (Next == ENext::Search || Next == ENext::None) { if (!bSearchReady) SearchSetup(false, false, false); Next = ENext::Search; bNextWin = false; }
	}
	else { WinCoins = victory_coins(&bOverkill); add_coins(WinCoins); bOverkill = false; co_await Run(TEXT("CS_Battle_Draw")); if (Next == ENext::None) Next = ENext::Match; }
}
/** BP_Drink: the strength sways on a 2 s loop of its own speed; pointing at a bottle makes it hop twice and its number grow. */
void UDGDirector::TrayPose(float Dt)
{
	const float Z = 155 + TrayZ.V; if (IsValid(Tray)) Tray->SetActorLocation(FVector(TrayX, -140, Z));
	for (int32 I = 0; I < Bottle.Num(); ++I)
	{
		SwayT[I] = FMath::Fmod(SwayT[I] + Dt * SwayV[I], 1.95f); HopT[I] += Dt; const float H = HopT[I] < .4f ? 5 * (1 - FMath::Abs(FMath::Fmod(HopT[I], .2f) / .1f - 1)) : 0, L = SwayAt(SwayT[I]); const FVector At(TrayX + I * 15 - 15, -140.1f + I * .1f, Z);
		if (IsValid(Bottle[I])) Bottle[I]->SetActorLocation(At + FVector(0, 4, 31.3f + H)); if (BottleAura.IsValidIndex(I) && IsValid(BottleAura[I])) BottleAura[I]->SetActorLocation(At + FVector(0, 3, 31.3f));
		if (IsValid(BottleNo[I])) { const FRotator Rt(SwayTurn(SwayT[I]), 0, 0); BottleNo[I]->SetActorLocation(At + FVector(L, 5 + L, 36.3f + L) + Rt.RotateVector(FVector(0, 0, 10 * BottleNo[I]->GetActorScale3D().X))); BottleNo[I]->SetActorRotation(Rt); }
	}
}
bool UDGDirector::TrayMake(float X)
{
	TrayHide(); Tray = GetWorld()->SpawnActor<AStaticMeshActor>(FVector(0, -140, 305), FRotator::ZeroRotator); Tray->SetMobility(EComponentMobility::Movable); Tray->GetStaticMeshComponent()->SetStaticMesh(Cast<UStaticMesh>(FDGData::Asset(TEXT("/Game/Bacchus/Art/Enviroment/Prop/Mesh/SM_ChainShelf01")))); Tray->GetStaticMeshComponent()->SetCastShadow(false);
	TArray<int32> Or = { 0, 1, 2 }; bool bSp = false; Or.Sort([](int32 A, int32 B) { return drinks[G.bottles[A]].abv > drinks[G.bottles[B]].abv; });
	TrayX = X; TrayZ.Set(150); BottleHot = -1; for (int32 I = 0; I < 3; ++I)
	{
		const int32 D = G.bottles[Or[I]]; bSp |= drinks[D].special || D == D_ASTAQUILA; ADGSprite* S = ADGSprite::Make(GetWorld(), FVector(I * 15 - 15, -136 + I * .1f, 323), 20); S->Picture(BottlePic(D), 60); Bottle.Add(S); BottleId[I] = D; SwayT[I] = FMath::FRandRange(0.f, 2.f); SwayV[I] = FMath::FRandRange(.3f, .8f); HopT[I] = 9;
		ADGSprite* Au = nullptr; if (drinks[D].special || D == D_ASTAQUILA) { Au = ADGSprite::Make(GetWorld(), FVector(I * 15 - 15, -137, 323), 19); Au->Picture(TEXT("/Game/Bacchus/Art/Prop/Drink/Texture/T_BOTTLE_Aura"), 60); } BottleAura.Add(Au);
		ADGSprite* N = ADGSprite::Make(GetWorld(), FVector(I * 15 - 15, -132, 349), 22); N->Number(FMath::Clamp(drinks[D].abv * G.mult, -99, 99), false, false, 10, 8); BottleNo.Add(N); // the strength the glass will have: Double / Triple show on the bottles too (the owner's choice)
	}
	TrayPose(0); return bSp;
}
/** Down or up in a quarter of a second. */
FDGCo UDGDirector::TrayMove(bool bDown)
{
	double Was = Now; float T = 0; while (T < .25f) { co_await Until([this, Was] { return Now > Was; }); const float Dt = Now - Was; Was = Now; T += Dt; const float K = FMath::Min(T / .25f, 1.f); TrayZ.Set(150 * (bDown ? 1 - K : K)); TrayPose(Dt); }
}
/** Pointing at a bottle: it hops, its number grows and the board turns to that drink. */
void UDGDirector::BottlePoint()
{
	int32 H = -1; float Near = 1e9f; FVector2D M; APlayerController* PC = UI()->GetGameInstance()->GetFirstLocalPlayerController();
	if (PC && PC->PlayerCameraManager && (FDGTouch::On() ? FDGTouch::Get().Pointer(UI(), M) : UWidgetLayoutLibrary::GetMousePositionScaledByDPI(PC, M.X, M.Y))) for (int32 I = 0; I < Bottle.Num(); ++I) if (IsValid(Bottle[I]))
	{
		const FVector At(TrayX + I * 15 - 15, -136, 175.4f), Rt = FRotationMatrix(PC->PlayerCameraManager->GetCameraRotation()).GetScaledAxis(EAxis::Y); FVector2D A, B;
		if (UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC, At - Rt * 9 + FVector(0, 0, 19.2f), A, false) && UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC, At + Rt * 9 - FVector(0, 0, 19.2f), B, false) && M.X > A.X && M.X < B.X && M.Y > A.Y && M.Y < B.Y && FMath::Abs(M.X - (A.X + B.X) / 2) < Near) { Near = FMath::Abs(M.X - (A.X + B.X) / 2); H = I; }
	}
	if (UDGScreen* F = UI()->Front(); F && (F->Name == TEXT("WB_TutorialDialog") || Cast<UDGHelpPage>(F))) H = -1;
	if (H == BottleHot) return; BottleHot = H;
	for (int32 I = 0; I < BottleNo.Num(); ++I) if (IsValid(BottleNo[I])) { const bool b = I == H; BottleNo[I]->Number(FMath::Clamp(drinks[BottleId[I]].abv * G.mult, -99, 99), false, b, 10, b ? 6 : 8); BottleNo[I]->ScaleTo(b ? 1.3f : 1.f, 0); }
	if (H >= 0 && HopT[H] > .5f) HopT[H] = 0; if (H >= 0) UI()->Board()->Drink(BottlePic(BottleId[H]), DrinkName(BottleId[H])); else UI()->Board()->Front();
}
/** Three bottles come down on the tray; keep them or pay for others. */
FDGCo UDGDirector::Bottles()
{
	UDGUI* U = UI(); deal_bottles(); HudNumbers(); Music(); GlassesClear(); bTwo = bBell = false; Halve = 0; You[0] = You[1] = Her[0] = Her[1] = -1; int32 Sc = 0; bool bOk = false, bBanner = false; UDGChoice* C = nullptr; TSharedRef<int32> R = MakeShared<int32>(0); TObjectPtr<UDGScreen> LastBonus;
	DGCoinPanel(Hud0, true); FamIdle(); View(EView::Bottles, .5f); co_await Wait(1.f);
	while (!bOk)
	{
		const bool bSp = TrayMake(0);
		// BP_DrinkBoard: straight down in a quarter of a second; the shaft of light comes on as it lands
		BottleHot = -1; U->SE(TEXT("RackDown")); U->SE(TEXT("BottleChange")); if (bSp) U->SE(TEXT("SpecialBottleApper")); co_await TrayMove(true);
		Beam = GetWorld()->SpawnActor<AStaticMeshActor>(FVector(1.371, -100.065, 144.786), FRotator(24.643, 90.952, 2.108)); Beam->SetMobility(EComponentMobility::Movable); { UStaticMeshComponent* M = Beam->GetStaticMeshComponent(); M->SetStaticMesh(Cast<UStaticMesh>(FDGData::Asset(TEXT("/Game/Bacchus/Art/Prop/GodRay/SM_GodRays")))); M->SetMaterial(0, Cast<UMaterialInterface>(FDGData::Asset(TEXT("/Game/DG/Materials/M_DG_GodRay")))); M->SetCollisionEnabled(ECollisionEnabled::NoCollision); M->SetCastShadow(false); M->SetTranslucentSortPriority(1); } Beam->SetActorScale3D(FVector(.2, .2, .1975));
		bonus_preview(); HudNumbers(); if (!bBanner) { bBanner = true; if (UDGRound* B1 = Hud0->W<UDGRound>(TEXT("RoundTurnCount"))) B1->Slide(true); if (UDGRule* B2 = Hud0->W<UDGRule>(TEXT("CurrentFamRule"))) B2->Slide(true); }
		TObjectPtr<UDGScreen> Bon = Overlay(TEXT("WB_MainGame_DrinkDeckBonus"), 10); if (UDGBonus* B = Cast<UDGBonus>(Bon.Get())) { int Sum, Spc, Same; bonus_parts(&Sum, &Spc, &Same); B->Set(Sum, Spc, Same, G.last_coin); }
		if (!Alive(Sc)) Sc = Spawn(Run(TEXT("CS_Battle_Bottle_Wait_Select")), TEXT("talk"));
		if (*R != 2) *R = 0; if (!IsValid(C)) { C = Cast<UDGChoice>(U->Open(TEXT("WB_Choise"), 20)); C->bLeftKeeps = true; } C->SetIsEnabled(true); C->Set(U_(TEXT("SYS_05BTN_ING_000")), U_(TEXT("SYS_05BTN_ING_001")), reroll_cost()); C->OnPick = [R](bool b) { *R = b ? 2 : 1; };
		C->Show(TEXT("HandCheckButton"), G.hand_n > 0); if (UDGButton* H = C->Btn(TEXT("HandCheckButton"))) H->OnPress = [this] { Spawn(LoadingPause(), TEXT("cards")); };
		const double T0 = Now; double Was = Now; double Calm = Now; co_await Until([this, R, T0, &Was, &Calm, C, U] { TrayPose(Now - Was); Was = Now; BottlePoint();
			// the first toast ever: what the game is about, once nothing else has been on screen for half a second
			if (U->Front() != C) Calm = Now; else if (!U->Progress->bFirstHelp && !bAuto && Now > Calm + .5) { U->Progress->bFirstHelp = true; U->Save(); U->Tutorial(FDGData::Text(TEXT("Help"), TEXT("HELP_000_TITLE")), FDGData::Text(TEXT("Help"), TEXT("HELP_000_TEXT"))); } if (bAuto && Now > T0 + .5) *R = rnd(5) ? 2 : 1; return *R != 0; }); U->Board()->Front();
		if (*R == 1 && !reroll()) { *R = 0; if (!bAuto) co_await Wait(.6f); *R = bAuto ? 2 : 1; U->SE(TEXT("Error")); }
		// BP_DrinkBoard.Hide: bottles and light vanish at once, the empty tray flies up
		for (auto* L : { &Bottle, &BottleNo, &BottleAura }) { for (auto& S : *L) if (IsValid(S)) S->Destroy(); L->Reset(); } if (IsValid(Beam)) Beam->Destroy(); Beam = nullptr;
		Spawn([](UDGDirector* D) -> FDGCo { co_await D->TrayMove(false); D->TrayHide(); }(this), TEXT("tray"));
		if (IsValid(Bon)) Bon->Play(TEXT("FadeOut")); Kill(Sc); Hush(); Sc = 0;
		if (*R == 2) { bOk = true; U->Close(C); }
		else { U->SE(TEXT("LoseCoins")); HudNumbers(); bHoldLine = !bAuto; Sc = Spawn(Run(TEXT("CS_Battle_Bottle_Cancel")), TEXT("talk")); bHoldLine = false; /* stays until it is clicked away */ if (IsValid(C)) C->SetIsEnabled(false); co_await Wait(.5f); Drop(Bon); continue; }
		LastBonus = Bon;
	}
	const int32 N = lock_in(); HudNumbers(); if (N > 0) U->SE(TEXT("GainCoins")); Spawn(Run(TEXT("CS_Battle_Bottle_Confirm")), TEXT("talk")); co_await Wait(.4f); Drop(LastBonus); View(EView::Normal, .6f);
	// the chosen drinks, open, before they are mixed up
	for (int32 I = 0; I < 3; ++I) G.glass[I] = glass_t{ G.bottles[I], (int16_t)FMath::Clamp(drinks[G.bottles[I]].abv * G.mult, -99, 99), true, false, WHO_NONE, WHO_NONE };
	Algo::SortBy(G.glass, [](const glass_t& X) { return -X.abv; }); GlassesMake(true); U->SE(TEXT("PutGlass")); co_await Wait(.61f); DGCoinPanel(Hud0, false); if (UDGRound* B1 = Hud0->W<UDGRound>(TEXT("RoundTurnCount"))) B1->Slide(false); if (UDGRule* B2 = Hud0->W<UDGRule>(TEXT("CurrentFamRule"))) B2->Slide(false);
}
FDGCo UDGDirector::Shuffle()
{
	UDGUI* U = UI(); for (auto& S : Ring) if (IsValid(S)) S->SetActorHiddenInGame(true);
	// LS_GlassShuffle: the glasses rise and meet in the middle as black shapes, then come down one after the other: left, centre, right. Keys: second, place, speed.
	struct FK { float T, V, M; }; struct FTrack { TArray<FK> X, Z; };
	static const FTrack Tr[3] = {
		{ { {.16667f, -26, 0}, {.36667f, 0, 27}, {.53333f, 3, 0}, {.59583f, 0, -72}, {.7f, -26, 0} }, { {.16667f, 0, 0}, {.36667f, 20, 0}, {.59583f, 20, 0}, {.7f, 0, 0} } },
		{ { {0, 0, 0} }, { {.16667f, 0, 0}, {.36667f, 20, 0}, {.65833f, 20, 0}, {.7625f, 0, 0} } },
		{ { {.16667f, 26, 0}, {.36667f, 0, -27}, {.53333f, -3, 0}, {.7625f, 0, 19.6f}, {.86667f, 26, 0} }, { {.16667f, 0, 0}, {.36667f, 20, 0}, {.7625f, 20, 0}, {.86667f, 0, 0} } } };
	auto Key = [](const TArray<FK>& K, float T) -> float { if (T <= K[0].T) return K[0].V; for (int32 I = 1; I < K.Num(); ++I) if (T < K[I].T) { const float D = K[I].T - K[I - 1].T, S = (T - K[I - 1].T) / D, S2 = S * S, S3 = S2 * S; return (2 * S3 - 3 * S2 + 1) * K[I - 1].V + (S3 - 2 * S2 + S) * D * K[I - 1].M + (3 * S2 - 2 * S3) * K[I].V + (S3 - S2) * D * K[I].M; } return K.Last().V; };
	bool bMixed = false, bPut0 = false, bPut1 = false, bPut2 = false; float T = 0; double Last = Now;
	while (T < 1.17f)
	{
		co_await Until([this, Last] { return Now > Last; }); T += (Now - Last) * Speed; Last = Now; if (bSkip) T = 2;
		if (!bMixed && T >= .5333f) { bMixed = true; shuffle_glasses(); GlassesMake(false); for (auto& S : Ring) if (IsValid(S)) S->SetActorHiddenInGame(true); for (int32 I = 0; I < 3; ++I) if (IsValid(GlassNo[I])) { GlassNo[I]->Number(FMath::Clamp<int32>(G.glass[I].abv, -99, 99), !G.glass[I].known, false, 10.5f, 8.4f, 7.2f); GlassNo[I]->SetActorHiddenInGame(false); } }
		const float L = T < .36667f ? 1 - FMath::SmoothStep(0.f, .36667f, T) : FMath::SmoothStep(.46667f, 1.16667f, T);
		for (int32 I = 0; I < 3; ++I) if (Glass.IsValidIndex(I) && IsValid(Glass[I]))
		{
			const float Rest = (I - 1) * 26; Glass[I]->SetActorLocation(Spot[I] + FVector(Key(Tr[I].X, T) - Rest + (T > .3f && T < .65f ? (Rest - Spot[I].X) : 0), I == 0 ? -1 : I == 2 ? -.5f : 0, 10.7f + Key(Tr[I].Z, T))); Glass[I]->Tint(FLinearColor(L, L, L));
			if (IsValid(GlassNo[I])) { GlassNo[I]->Tint(FLinearColor(L, L, L)); } // the numbers travel along
		}
		if (!bPut0 && T >= .7f) { bPut0 = true; U->SE(TEXT("PutGlass")); } if (!bPut1 && T >= .7625f) { bPut1 = true; U->SE(TEXT("PutGlass")); } if (!bPut2 && T >= 1.1667f) { bPut2 = true; U->SE(TEXT("PutGlass")); }
	}
	for (int32 I = 0; I < 3; ++I) if (IsValid(Glass[I])) { Glass[I]->SetActorLocation(Spot[I] + FVector(0, 0, 10.7)); Glass[I]->Tint(FLinearColor::White); GlassLook(I); }
}
/** Cards may be played until the player goes for a glass. */
FDGCo UDGDirector::Cards()
{
	// tests: -DGCards = an endless match in which the cards take turns
	static const bool bAll = FParse::Param(FCommandLine::Get(), TEXT("DGCards")); static int32 Turn = 0;
	if (bAll) { G.p_max = G.f_max = 999; G.p_alc = 60; G.hand_n = 2; for (int32 I = 0; I < 2; ++I) { G.hand[I] = hcard_t{}; G.hand[I].type = Turn++ % (C_RESET + 1); } int32 Only; if (FParse::Value(FCommandLine::Get(), TEXT("DGCard="), Only)) { G.hand_n = 1; G.hand[0].type = Only; } if (G.hand[0].type == C_PUKEYKISS) G.p_alc = G.p_max - 2; }
	UDGUI* U = UI(); int32 Sc = Spawn(Run(TEXT("CS_Battle_Trick_Wait_Select")), TEXT("talk")); bool bFirst = true;
	while (G.hand_n > 0 && !bTwo && !bBell && Next == ENext::None)
	{
		View(EView::Cards, bFirst ? .5f : .35f); bFirst = false; Hud(false); UDGHand* H = Cast<UDGHand>(U->Open(TEXT("WB_MainGame_BeforeStart_V2"), 20)); TSharedRef<int32> R = MakeShared<int32>(-2); TArray<FDGCard> L; for (int32 I = 0; I < G.hand_n; ++I) L.Add(CardOf(I)); H->SetCards(L, spent(G.tax));
		if (UDGRule* Q = H->W<UDGRule>(TEXT("CurrentFamRule"))) { Q->Set(RuleName(G.rule[0]), RuleName(G.rule[1])); TWeakObjectPtr<UDGRule> W = Q; U->After(.4f, [W] { if (W.IsValid()) W->Slide(true); }); } H->OnCard = [this, R](int32 I) { if (*R == -2 && !bStatusView) *R = I; }; H->OnPickGlass = [R] { if (*R == -2) *R = -1; }; H->OnClick(TEXT("StatusCheckButton"), [this] { Spawn(ChangeAnim(), TEXT("status")); }); if (bAuto == false) H->Focus(H->FirstFocus(), true);
		const double T0 = Now; co_await Until([this, R, T0] { if (bAuto && Now > T0 + .4 && *R == -2) { const char* W = ""; if (bAll) { *R = -1; for (int32 K = 0; K < G.hand_n && *R < 0; ++K) if (card_usable(K, &W)) *R = K; else UE_LOG(LogTemp, Display, TEXT("DG: card %d cannot be played: %s"), G.hand[K].type, ANSI_TO_TCHAR(W)); } else { const int32 I = rnd(G.hand_n + 2); *R = I < G.hand_n && card_usable(I, &W) ? I : -1; } } return *R != -2; });
		const int32 I = *R; if (I >= 0) { H->UseCard(I); U->SE(TEXT("TakeTrickCard")); co_await Wait(.45f); Film0.C = FLinearColor::Black; Film0.To(1, .15f); co_await Wait(.15f); } if (I >= 0) { Drop(Frame0); Frame0 = Overlay(TEXT("WB_Common_Frame"), 32); if (Frame0) { Frame0->Show(TEXT("HeadingRoot"), false); Frame0->SetVisibility(ESlateVisibility::HitTestInvisible); } } U->Close(H); Kill(Sc); Hush(); Hud(I < 0); View(EView::Normal, .3f); if (I < 0) break;
		Sc = Spawn(Run(TEXT("CS_Battle_Trick_Select_End")), TEXT("talk")); const int32 Was = G.hand_n, T = G.hand[I].type; co_await UseCard(I); Drop(Frame0); Hud(true); if (G.cooloff_uses >= 3) break;
		// GA_MainGameState_SelectTrickCard.Restart V2: bForceMoveToSelectGlass cards go straight on to the glasses, and so does a hand with nothing left to play
		if (G.hand_n < Was && (T == C_TWOHAND || T == C_BELL || T == C_BREAK || T == C_PUKEYKISS)) break;
		bool bAnyLeft = false; for (int32 K = 0; K < G.hand_n; ++K) { const char* Y = ""; bAnyLeft |= card_usable(K, &Y); } if (!bAnyLeft) break;
	}
	Kill(Sc); Hush(); MoveCam(FVector::ZeroVector, FRotator::ZeroRotator, .2f); View(EView::Normal, .3f);
}
FDGCo UDGDirector::UseCard(int32 I)
{
	UDGUI* U = UI(); const int32 T = G.hand[I].type, R = card_rank(I); int32 At = -1;
	if (card_needs_glass(T))
	{
		Film0.To(0, .3f); TArray<int32> Ok; for (int32 K = 0; K < 3; ++K) if (!G.glass[K].removed && !(T == C_CHECK && G.glass[K].known)) Ok.Add(K);
		co_await PickGlass(TEXT("SYS_BATTLE_GRASSCHOSEN"), true, Ok); if (Picked < 0) co_return; At = Picked; if (IsValid(Glass[At])) { TWeakObjectPtr<ADGSprite> W = Glass[At]; W->Anim(TEXT("PF_GLASS_A_TYPEA_SELECT"), 30.f, false, false, [W] { if (W.IsValid()) W->Anim(TEXT("PF_GLASS_A_TYPEB"), 30.f, true); }); } Film0.To(1, .25f); co_await Wait(.25f);
	}
	UE_LOG(LogTemp, Display, TEXT("DG: card %d rank %d glass %d, rule %d %d, you %d, Femme %d"), T, R, At, G.rule[0], G.rule[1], G.p_alc, G.f_alc); 
	// the film can still be broken off with Back: the card stays in the hand and nothing is paid
	bCardBack = false; if (T != C_PUKEYKISS) co_await SkillMovie(T, R); // Pukey Kiss plays at the cheers
	if (bCardBack) { Hush(); U->SE(TEXT("CancelSelected")); if (At >= 0 && IsValid(Glass[At])) { Glass[At]->Anim(TEXT("PF_GLASS_A_TYPEA_LOOP"), 30.f, true); GlassLook(At); } Film0.To(0, .3f); co_return; }
	LastCard = CardNum(T); remove_card(I); if (G.tax) { Hud(true); DGCoinPanel(Hud0, true); add_coins(-spent(G.tax)); U->SE(TEXT("LoseCoins")); HudNumbers(); Spawn([](UDGDirector* D) -> FDGCo { co_await D->Wait(2.f); DGCoinPanel(D->Hud0, false); }(this), TEXT("tax")); }
	Drop(Frame0); Hud0->Show(TEXT("GameMenuOpenButton"), true); HudNumbers(); Film0.To(0, .3f);
	switch (T)
	{
	case C_CHECK:
		G.glass[At].known = true; co_await OpenGlass(At, TEXT("PF_TRICKEFFECT_FIRE_A"), TEXT("Trick_Check_Ignite"), 0); // a lucky second one lights up at the same moment
		if (rnd(100) < check_extra_pct(R)) { TArray<int32> L; for (int32 K = 0; K < 3; ++K) if (!G.glass[K].known && !G.glass[K].removed) L.Add(K); if (L.Num()) { const int32 K = L[rnd(L.Num())]; G.glass[K].known = true; co_await OpenGlass(K, TEXT("PF_TRICKEFFECT_FIRE_A"), TEXT("Trick_Check_Ignite"), 0); } } co_await Wait(1.2f); break;
	case C_TWOHAND: bTwo = true; Halve = twohand_halve_pct(R); break;
	case C_COOLOFF: use_cooloff(R); HudNumbers(); break;
	case C_BLESSING: use_blessing(R, At); U->SE(TEXT("Trick_DemonBlessing_Effect")); co_await OpenGlass(At, TEXT("PF_TRICKEFFECT_THUNDER_A"), TEXT(""), .5f); break;
	case C_BELL: bBell = rnd(100) < bell_pct(R); if (!bBell) U->SE(TEXT("Trick_MadnessBell_Fail")); break;
	case C_BREAK: { use_break(R, At); U->SE(TEXT("Trick_Breakthrough_Shatter")); ADGSprite* S = ADGSprite::Make(GetWorld(), GlassAt[At] + FVector(0, 3, 40.7f), 30); S->Anim(TEXT("PF_TRICKEFFECT_HAMMER_A"), 90, false, true); if (IsValid(Glass[At])) Glass[At]->Fade(0, .15f); GlassLook(At); co_await Wait(1.f); break; }
	case C_DOPING: G.doping_rank = R; break;
	case C_HEAVENHELL:
	{
		// stop the coin: front is water, back is Hellspirytus
		static const bool bTestClicks = FCString::Stristr(FCommandLine::Get(), TEXT("Click")) != nullptr; // tests: with clicks in -DGKeys the coin waits for one
		static const float Sp[4] = { 60, 40, 24, 12 }; TWeakObjectPtr<UDGScreen> S = U->Open(TEXT("WB_CoinFlip"), 40); const TArray<TPair<FString, float>>& Q = ADGSprite::Seq(TEXT("PF_COINFLIP_A_1212")); UImage* Im = nullptr; if (UDGScreen* P = S->Sub(TEXT("WB_PaperFlipbook_C_0"))) Im = P->W<UImage>(TEXT("Image_Flipbook"));
		TSharedRef<bool> bHit = MakeShared<bool>(false); TSharedRef<int32> Fr = MakeShared<int32>(0); if (UDGButton* B = S->Btn(TEXT("Button_24"))) { B->OnPress = [bHit] { *bHit = true; }; S->Focus(B, true); } const double T0 = Now; const float V = Sp[R & 3]; TWeakObjectPtr<UImage> Wi = Im;
		*Fr = -1; co_await Until([this, bHit, Fr, T0, V, Wi, &Q] { const int32 F = int32((Now - T0) * V) % 18; if (F != *Fr && Wi.IsValid() && Q.Num()) { const float At = (F + .5f) / 18 * Q.Last().Value; int32 K = 0; while (K < Q.Num() - 1 && Q[K].Value <= At) ++K; FSlateBrush B = Wi->GetBrush(); B.SetResourceObject(FDGData::Asset(Q[K].Key)); Wi->SetBrush(B); } *Fr = F; return *bHit || (bAuto && !bTestClicks && Now > T0 + .5); });
		const bool bFront = *Fr + 1 <= 5 || *Fr + 1 >= 15; UE_LOG(LogTemp, Display, TEXT("DG: coin stopped (%s)"), *bHit ? TEXT("pressed") : TEXT("auto")); U->SE(TEXT("Cointoss_Decided")); if (S.IsValid()) U->Close(S.Get());
		TObjectPtr<UDGScreen> D = Overlay(TEXT("WB_CoinFlipResult"), 40); if (UTexture2D* X = Cast<UTexture2D>(DGFindTexture(bFront ? TEXT("T_COINFLIP_I_TYPEA") : TEXT("T_COINFLIP_I_TYPEB")) /* BCS_CoinFlipAssetSettings ResultTextureFront / Back */)) if (UImage* Ic = D->W<UImage>(TEXT("Image_Coin"))) { FSlateBrush B = Ic->GetBrush(); B.SetResourceObject(X); Ic->SetBrush(B); } D->Play(TEXT("Start")); co_await Wait(2.f); Drop(D);
		use_heavenhell(bFront, At); co_await OpenGlass(At, TEXT("PF_TRICKEFFECT_SMOKE_A"), bFront ? TEXT("Trick_HeavenHell_Water") : TEXT("Trick_HeavenHell_Spirytus"), 0); break;
	}
	case C_PUKEYKISS: G.pukey_now = true; G.pukey_rank = R; break;
	case C_RESET: use_reset(R); break;
	}
	HudNumbers(); const int32 Re = Spawn(Run(FString::Printf(TEXT("CS_Trick_%s_Reaction"), BattleScript[T]), Args({ { TEXT("TrickRank"), (float)R } })), TEXT("react")); const double T0 = Now; co_await Until([this, Re, T0] { return !Alive(Re) || Now > T0 + 30; });
}
FDGCo UDGDirector::OpenGlass(int32 I, FString Fx, FString Se, float Hold)
{
	if (!Se.IsEmpty()) UI()->SE(*Se); ADGSprite* S = ADGSprite::Make(GetWorld(), GlassAt[I] + FVector(0, 3, 36.7f), 30); S->Anim(Fx, 90, false, true);
	if (IsValid(Glass[I])) Glass[I]->Anim(TEXT("PF_GLASS_A_TYPEA_LOOP"), 30.f, true); GlassLook(I);
	// BP_Glass.Active Effect: its number is gone while the effect covers it and comes back after .625 s
	if (GlassNo.IsValidIndex(I) && IsValid(GlassNo[I])) { GlassNo[I]->SetActorHiddenInGame(true); TWeakObjectPtr<ADGSprite> N = GlassNo[I]; UI()->After(.625f, [this, I, N] { if (N.IsValid() && GlassNo.IsValidIndex(I) && GlassNo[I] == N.Get()) GlassLook(I); }); }
	if (Hold > 0) co_await Wait(Hold);
}
/** CurveFloat_WaitSelectedGlass_EmissivePlane: the bottle wall's light cuts out and comes back as you go for a glass. */
void UDGDirector::WallGlow(float Dt)
{
	if (Walls.Num() && !IsValid(Walls[0])) Walls.Reset(); if (!Walls.Num() && Now > WallAt) if (WallAt = Now + 2; true) for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It) if (UStaticMeshComponent* C = It->GetStaticMeshComponent()) for (int32 I = 0; I < C->GetNumMaterials(); ++I) if (UMaterialInterface* M = C->GetMaterial(I)) if (M->GetName().StartsWith(TEXT("bottlelight_Inst"))) Walls.Add(FDGAssets::Fill(C->CreateDynamicMaterialInstance(I, M)));
	// the curve runs in half a second and starts again, but only while you are choosing what to drink; otherwise the light is steady
	float K = 1; if (bWallLoop) { WallT = FMath::Fmod(WallT + Dt, .5f); K = FMath::Lerp(.3f, 1.f, WallT < .1f ? 1 - WallT / .1f : (WallT - .1f) / .4f); } for (auto& X : Walls) if (IsValid(X)) X->SetVectorParameterValue(TEXT("Param"), FLinearColor(68.330666f, 16.63703f, 43.608406f) * K);
}
/** Lower right, for screens of one button: SetPositionInViewport puts the anchors back to the upper left, so they come last. */
static void AtCorner(UDGScreen* S, float X, float Y) { if (!S) return; S->SetPositionInViewport(FVector2D(X, Y), false); S->SetAlignmentInViewport(FVector2D(1, 1)); S->SetAnchorsInViewport(FAnchors(1, 1)); }
/** WB_MainGame_RunSkill: a movie in front, the bar blurred and darkened behind it. A card's lies under the picture frame and can be taken back. */
FDGCo UDGDirector::SkillMovie(int32 T, int32 R) { co_await FrontFilm(FString(TEXT("Player/T_PLAYER_")) + BattleMovie[T], FString(TEXT("CS_Trick_")) + BattleScript[T], Args({ { TEXT("TrickRank"), (float)R } }), true); }
FDGCo UDGDirector::FrontFilm(FString File, FString Script, FDGArgsP A, bool bCard)
{
	if (!bCard && bSkip) { if (!Script.IsEmpty()) Spawn(Run(Script, A), TEXT("skill")); co_return; }
	Drop(Skill); Skill = Overlay(TEXT("WB_MainGame_RunSkill"), 30); if (!Skill) co_return; for (const TCHAR* N : { TEXT("MovieBackScaleBox"), TEXT("MovieDialogue") }) Skill->Show(N, false); TSharedRef<bool> bEnd = MakeShared<bool>(false);
	if (UDGButton* B = Skill->Btn(TEXT("SkipButton"))) B->OnPress = [bEnd] { *bEnd = true; }; if (!bCard && SoulSkip) Skill->Show(TEXT("SkipButton"), false); // that one skips the whole swallowing
	TObjectPtr<UDGScreen> Cn;
	if (bCard)
	{
		if (UWidget* X = Skill->W(TEXT("DarkFade"))) { X->SetVisibility(ESlateVisibility::HitTestInvisible); X->SetRenderOpacity(1); } // a card's film comes out of black (BCS_TrickMovieFadeSubsystem)
		// TrickCancelButton (-190, -170): Back beside Skip
		if (UWidget* Sk = Skill->W(TEXT("SkipButton"))) if (UOverlaySlot* Sl = Cast<UOverlaySlot>(Sk->Slot)) Sl->SetPadding(FMargin(0, 0, 190 + 240, 170));
		Cn = Overlay(TEXT("WB_Common_TrickCancelButton"), 33); AtCorner(Cn, -190, -170); if (UDGButton* B = Cn->Btn(TEXT("SkipButton"))) B->OnPress = [this, bEnd] { if (!*bEnd) { bCardBack = true; *bEnd = true; } };
	}
	FDGMovie* Mv = Skill->Movie(TEXT("Image"), File, false, true); TWeakObjectPtr<UMediaPlayer> Pl = Mv ? Mv->Player : nullptr;
	// everything starts once the movie is open: out of black in half a second, darker and blurred for three quarters of the movie, then clear again and into black within a second
	float Len = 0; const double TO = Now; co_await Until([this, Pl, &Len, TO] { if (Pl.IsValid()) Len = Pl->GetDuration().GetTotalSeconds(); return Len > 0 || bSkip || Now > TO + 3; }); if (Len <= 0) Len = 3; if (Skill) { Skill->Show(TEXT("Image"), true, ESlateVisibility::HitTestInvisible); /* OnOpened: hidden until then */ Skill->Play(TEXT("Fade")); Skill->Play(TEXT("Start"), nullptr, 3 / Len); } Film0.To(0, 0);
	if (!bCard) if (const FString Se = FPaths::GetCleanFilename(File); FDGData::Asset(TEXT("/Game/Bacchus/Audio/SE/") + Se, true)) PlaySE(Se);
	int32 Sc = Script.IsEmpty() ? 0 : Spawn(Run(Script, A), TEXT("skill")); const double T0 = Now; const float Half = Len * .75f; bool bClear = false; co_await Until([this, bEnd, T0, Half, bCard, &bClear] { if (!bClear && Now >= T0 + Half) { bClear = true; if (Skill) Skill->Play(TEXT("Finish")); } return *bEnd || (!bCard && bSkip) || Now >= T0 + Half + .94 || (Speed > 1 && Now > T0 + 1); }); if (bCard) Kill(Sc); if (Cn) Drop(Cn);
	if (Skill) { const bool bBlack = !*bEnd && !bSkip; Film0.C = FLinearColor::Black; Film0.To(1, bBlack ? .03f : .25f); co_await Wait(bBlack ? .05f : .25f); Drop(Skill); } if (!bCard) Film0.To(0, .25f);
}

// ---------------------------------------------------------------- choosing a glass
void UDGDirector::GlassSpots(const TArray<int32>& L) { if (!Pick) return; TArray<UDGPick::FSpot> S; for (int32 I : L) S.Add({ GlassAt[I] + FVector(0, 0, 11), 20, 26, I }); Pick->Set(S); }
FDGCo UDGDirector::PickGlass(FString GuideText, bool bCancel, TArray<int32> Ok)
{
	UDGUI* U = UI(); Picked = -1; bPicking = true; TSharedRef<int32> R = MakeShared<int32>(-2); Pick = Cast<UDGPick>(U->Open(TEXT("DG_Pick"), 15)); TArray<int32> L; for (int32 I : Ok) if (Glass.IsValidIndex(I) && IsValid(Glass[I]) && !G.glass[I].removed && G.glass[I].taken == WHO_NONE) L.Add(I);
	if (!L.Num()) { bPicking = false; U->Close(Pick); Pick = nullptr; co_return; } GlassSpots(L); for (int32 I : L) GlassLook(I);
	if (Labels.Num()) for (int32 I = 0; I < 3 && I < Labels.Num(); ++I) { TObjectPtr<UDGScreen>& S = Extra.FindOrAdd(FString::Printf(TEXT("Label%d"), I)); Drop(S); S = nullptr; }
	Pick->OnHover = [this](int32 I) { GlassLook(I, true); if (Mode == EMode::Match && G.glass[I].known) UI()->Board()->Drink(BottlePic(G.glass[I].drink), DrinkName(G.glass[I].drink)); }; Pick->OnLeave = [this](int32 I) { GlassLook(I); UI()->Board()->Front(); }; Pick->OnPick = [R](int32 I) { *R = I; }; if (bCancel) Pick->Back = [R] { *R = -1; };
	TObjectPtr<UDGScreen> Cn; if (bCancel) { Cn = Overlay(TEXT("WB_Common_TrickCancelButton"), 33); AtCorner(Cn, -190, -170); if (UDGButton* B = Cn->Btn(TEXT("SkipButton"))) B->OnPress = [R] { *R = -1; }; }
	const bool bG = Hud0 != nullptr; if (bG) { Hud0->Show(TEXT("SelectGlassGuide"), true, ESlateVisibility::HitTestInvisible); if (UDGScreen* S = Hud0->Sub(TEXT("SelectGlassGuide"))) { S->SetText(TEXT("TextBlock_Guide"), U_(TEXT("SYS_BATTLE_GRASSCHOSEN"))); S->Play(TEXT("In")); } Hud0->Show(TEXT("StatusCheckButton"), Mode == EMode::Match && !bCancel && !FreeGlass.Num()); }
	const bool bView = Mode == EMode::Match && !FreeGlass.Num(); /* a scene's glasses keep the scene's camera */ const EView Was = Rig; if (bView) View(bCancel ? EView::Normal : EView::Near, .4f); bWallLoop = bView && !bCancel; WallT = 0;
	const double T0 = Now; co_await Until([this, R, T0, &L] { if (bAuto && Now > T0 + .4 && *R == -2) *R = L[rnd(L.Num())]; return *R != -2; });
	bWallLoop = false; if (bView) View(Was, .4f);
	U->Board()->Front(); Picked = *R; bPicking = false; if (Picked >= 0) U->SE(TEXT("SelectGlass")); else U->SE(TEXT("CancelSelected")); if (Pick) U->Close(Pick); Pick = nullptr; if (Cn) Drop(Cn); if (bG && Hud0) { if (UDGScreen* Gd = Hud0->Sub(TEXT("SelectGlassGuide"))) Gd->Play(TEXT("Out")); Hud0->Show(TEXT("StatusCheckButton"), false); } for (int32 I = 0; I < Glass.Num(); ++I) GlassLook(I);
}
/** View Status: the view draws back, everything on the screen steps aside and the bottles come down on the left. Pointing at a bottle shows that drink on the board. */
FDGCo UDGDirector::ChangeAnim()
{
	if (Tray) co_return; bStatusView = true; UDGUI* U = UI(); const EView Was = Rig; const FVector Off9 = Off1; const FRotator Rot9 = Rot1;
	TArray<TPair<TWeakObjectPtr<UDGScreen>, ESlateVisibility>> Gone; auto Hide = [&Gone](UDGScreen* X) { if (X && X->GetVisibility() != ESlateVisibility::Collapsed) { Gone.Add({ X, X->GetVisibility() }); X->SetVisibility(ESlateVisibility::Collapsed); } };
	Hide(U->Front()); Hide(Hud0); for (UDGScreen* X : Overlays) if (X != Toast) Hide(X);
	TWeakObjectPtr<UDGScreen> S = U->Open(TEXT("WB_MainGame_StatusCheck"), 30); TSharedRef<bool> R = MakeShared<bool>(false); S->SetText(TEXT("BackGuideGlyph"), FString()); const double T0 = Now; S->OnClick(TEXT("BackButton"), [this, R, T0] { if (Now > T0 + .2) *R = true; }); if (UDGButton* B = S->Btn(TEXT("BackButton"))) S->Focus(B, true);
	View(EView::Normal, .3f); MoveCam(FVector::ZeroVector, FRotator::ZeroRotator, .3f); TrayMake(-65); U->SE(TEXT("RackDown")); co_await TrayMove(true); double Last = Now;
	co_await Until([this, R, S, &Last] { TrayPose(Now - Last); Last = Now; BottlePoint(); return *R || !S.IsValid() || !S->IsInViewport(); }); if (S.IsValid() && S->IsInViewport()) U->Close(S.Get()); U->Board()->Front(); View(Was, .3f); MoveCam(Off9, Rot9, .3f);
	for (auto& X : Gone) if (X.Key.IsValid()) X.Key->SetVisibility(X.Value); for (auto* L : { &Bottle, &BottleNo, &BottleAura }) { for (auto& X : *L) if (IsValid(X)) X->Destroy(); L->Reset(); } co_await TrayMove(false); TrayHide(); bStatusView = false;
}
/** View Hand: the cards, only to look at. */
FDGCo UDGDirector::LoadingPause()
{
	UDGUI* U = UI(); TArray<TWeakObjectPtr<UWidget>> Gone; for (UDGScreen* S : { U->Front(), Hud0.Get() }) if (S && S->GetVisibility() != ESlateVisibility::Collapsed) { Gone.AddUnique(S); S->SetVisibility(ESlateVisibility::Collapsed); } for (UDGScreen* S : Overlays) if (S && S->Name == TEXT("WB_MainGame_DrinkDeckBonus") && S->GetVisibility() != ESlateVisibility::Collapsed) { Gone.AddUnique(S); S->SetVisibility(ESlateVisibility::Collapsed); } UDGHand* H = Cast<UDGHand>(U->Open(TEXT("WB_MainGame_BeforeStart_V2"), 30)); TArray<FDGCard> L; for (int32 I = 0; I < G.hand_n; ++I) L.Add(CardOf(I, true)); H->SetCards(L); for (const TCHAR* N : { TEXT("WB_ChoiseHandItem_Right"), TEXT("StatusCheckButton"), TEXT("GameMenuOpenButton") }) H->Show(N, false); TSharedRef<bool> R = MakeShared<bool>(false);
	H->Focus(H->FirstFocus(), true); // the first card's description is there at once
	TObjectPtr<UDGScreen> B = Overlay(TEXT("WB_MainGame_StatusCheck"), 35); B->SetText(TEXT("BackGuideGlyph"), FString()); B->OnClick(TEXT("BackButton"), [R] { *R = true; }); if (UWidget* X = B->W(TEXT("BackButton"))) X->SetRenderTranslation(FVector2D(-22, -94));
	TWeakObjectPtr<UDGHand> W = H; H->OnCard = [](int32) {}; H->Back = [R] { *R = true; }; co_await Until([R, W] { return *R || !W.IsValid() || !W->IsInViewport(); }); Drop(B); if (W.IsValid()) U->Close(W.Get()); for (auto& X : Gone) if (X.IsValid()) X->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
}

// ---------------------------------------------------------------- cheers
FDGCo UDGDirector::Drink()
{
	UDGUI* U = UI(); Hud(true); int32 Sc = 0; UDGRule* Rl = Hud0->W<UDGRule>(TEXT("CurrentFamRule")); if (Rl && G.cooloff_uses < 3) Rl->Slide(true);
	auto Hand = [this](const TCHAR* N, bool bLoop, float Rate) { if (!Hands) Hands = Overlay(TEXT("WB_PlayerAnimation"), 8); if (UDGHandAnim* H = Cast<UDGHandAnim>(Hands.Get())) { H->Rate = Rate; H->Change(N, bLoop); } };
	// Breakthrough (Bacchus.SkillEffect.Drink.Skip.Player): GA_MainGameState_SelectGlassPlayer goes straight on to Femme's choice, the player takes and drinks nothing
	bool bSkipPick = false; for (const glass_t& X : G.glass) bSkipPick |= X.removed;
	for (int32 K = 0; K < (bSkipPick ? 0 : bTwo ? 2 : 1); ++K)
	{
		bPicking = true; if (!K) { if (G.cooloff_uses >= 3) bPicking = false; Sc = Spawn(Run(TEXT("CS_Battle_Glass_Wait_Select")), TEXT("talk")); if (G.cooloff_uses >= 3) { co_await Until([this, Sc] { return !Alive(Sc); }); if (Next != ENext::None) co_return; } }
		co_await PickGlass(FString(), false, { 0, 1, 2 }); if (Picked < 0) break; You[K] = Picked; G.glass[Picked].taken = WHO_PLAYER; { const int32 I = Picked; G.glass[I].taken = WHO_NONE; co_await TakeGlass(I); G.glass[I].taken = WHO_PLAYER; }
		// GA_MainGameState_SelectGlassPlayer: the first of two glasses is held in the left hand alone; half a second until the next one
		if (!K && bTwo) { Hand(TEXT("Player_WaitCheer"), true, 1); if (UDGHandAnim* H = Cast<UDGHandAnim>(Hands.Get())) { H->Both(true, 0); H->Show(TEXT("Image"), false); H->Play(TEXT("FadeIn")); } co_await Wait(.5f); }
	}
	if (IsValid(Rl)) Rl->Slide(false); if (Sc) Kill(Sc); Hush(); Vig.To(0, .5f);
	if (!bSkipPick)
	{
	Spawn(Run(TEXT("CS_Battle_Glass_Selected")), TEXT("talk"));
	const bool bHeld = Hands != nullptr; Hand(TEXT("Player_WaitCheer"), true, 1); if (Hands) { Hands->Show(TEXT("Image"), true, ESlateVisibility::SelfHitTestInvisible); if (!bHeld && Hands->HasAnim(TEXT("FadeIn"))) Hands->Play(TEXT("FadeIn")); } co_await Wait(1.f); // .5 s of the player's step, .5 s until Femme reaches out
	}
	else co_await Wait(.5f);
	for (int32 I : You) if (I >= 0) G.glass[I].taken = WHO_NONE; // the rules mark them when they are drunk
	Her[0] = fam_pick(You[0], You[1]); Her[1] = bBell ? fam_pick(You[0], Her[0]) : -1; if (Her[1] == You[1] && Her[1] >= 0) Her[1] = -1;
	for (int32 K = 0; K < 2; ++K) if (Her[K] >= 0) { U->SE(TEXT("SelectGlass")); Spawn(TakeGlass(Her[K]), TEXT("take")); co_await Wait(.5f); }
	// GA_MainGameState_SelectedGlassBoth, then GA_MainGameState_Cheer; a frame there is 1/24 s
	const float Frame = .041667f; co_await Wait(.3f); const int32 MyWas = G.p_alc, HerWas = G.f_alc; bool bHalf[2]; int32 MyAbv = 0, HerAbv = 0, MyGlasses = 0, HerOwn = 0; const bool bKiss = G.pukey_now;
	for (int32 K = 0; K < 2; ++K) { bHalf[K] = bTwo && rnd(100) < Halve; if (You[K] >= 0) { const int32 A = glass_gain(WHO_PLAYER, You[K]); MyAbv += bHalf[K] ? A / 2 : A; ++MyGlasses; } if (Her[K] >= 0) HerAbv += glass_gain(WHO_FAM, Her[K]); }
	HerOwn = FMath::Max(0, HerWas + (G.decree ? -HerAbv : HerAbv));
	{ const int32 F1 = FMath::Max(0, HerOwn + (bKiss ? MyAbv : 0)); bSealed = F1 >= G.f_max && !(G.lastcall && F1 - G.f_max < 10) && (bKiss ? MyWas : MyWas + MyAbv) < G.p_max && G.level == 4 && final_win_next(); }
	const bool bFemStrong = HerAbv >= 4, bAnyStrong = HerAbv >= 4 || MyAbv >= 4; const TCHAR* Pre = TEXT("Bacchus.Anim.Fam.MainGame."); auto Act = [&](const TCHAR* N) { return PlayFam(FString(Pre) + N, false, 0, true); };
	const bool bSkipMe = !MyGlasses; auto Both = [&](float Aside) { if (UDGHandAnim* H = Cast<UDGHandAnim>(Hands.Get())) { H->Both(MyGlasses > 1, Aside); H->SetRenderOpacity(bSkipMe ? 0 : 1); } };
	bCheer = true; co_await Wait(Frame * 10); Spawn(Act(bSealed ? TEXT("Cheers.Final") : TEXT("Cheers")), TEXT("fam1")); Hand(TEXT("Player_Cheer"), false, 1); Both(0); Spawn(Run(TEXT("CS_Battle_Cheers")), TEXT("talk"));
	{ const double T0 = Now; ADGFemme* F = Femme(); co_await Wait(Frame * 25); co_await Until([this, T0, F] { return !IsValid(F) || F->Finished() || Now > T0 + 8 || (Speed > 1 && Now > T0 + 1); }); }
	co_await Wait(.5f + Frame * 10);
	// both drink
	Spawn(Act(bSealed ? TEXT("Drink.Final") : bFemStrong ? TEXT("Drink.Strong") : TEXT("Drink.Weak")), TEXT("fam2")); Hand(TEXT("Player_Drink"), false, 1); Both(350); if (MyAbv >= 5 && !bSkipMe) Pulse(!bKiss && MyWas + MyAbv >= G.p_max);
	{
		const double T0 = Now; ADGFemme* F = Femme(); co_await Wait(.22f); U->SE(TEXT("Drinking")); if (MyGlasses > 1) { co_await Wait(.3f); U->SE(TEXT("Drinking")); } co_await Until([this, T0] { return Now >= T0 + 1.5; }); Drop(Hands);
		co_await Until([this, T0, F] { return !IsValid(F) || F->Finished() || Now > T0 + 8 || (Speed > 1 && Now > T0 + 2); });
	}
	if (bKiss) { const int32 Re = Spawn(Run(TEXT("CS_Battle_Trick_PukeyKiss_AfterCheer"), Args({ { TEXT("TrickRank"), (float)FMath::Max(0, G.pukey_rank) } })), TEXT("kiss")); const double T0 = Now; co_await Until([this, Re, T0] { return !Alive(Re) || Now > T0 + 40; }); } else co_await Wait(.75f);
	{ const double T0 = Now; co_await Until([this, T0] { return !Pulsing() || Now > T0 + 6; }); } co_await Wait(Frame * (bKiss ? 2 : 10));
	for (int32 K = 0; K < 2; ++K) if (You[K] >= 0) drink_glass(WHO_PLAYER, You[K], bHalf[K]); for (int32 I : Her) if (I >= 0) drink_glass(WHO_FAM, I, false); const bool bBless = blessing_after_cheers(MyAbv, HerAbv); if (bKiss) G.fragment = G.f_alc >= G.f_max;
	// who has had how much: hers first, then yours, each for as long as its number counts
	Hush(); Hud(false); TObjectPtr<UDGScreen> D = Overlay(TEXT("WB_MainGame_DrinkResult"), 12); for (const TCHAR* N : { TEXT("Overlay_0"), TEXT("Overlay_1"), TEXT("Overlay_2"), TEXT("Overlay_3") }) D->Show(N, false);
	UDGUI* Ui = U; auto Put = [&](const TCHAR* Ov, const TCHAR* Im, const TCHAR* No, int32 Gl, int32 Abv) { if (Gl < 0) return; D->Show(Ov, true); D->Show(Im, true); D->Show(No, true); /* both start collapsed in the layout */ D->SetImage(Im, BottlePic(G.glass[Gl].drink), false); if (UDGScreen* N = D->Sub(No)) { const int32 V = FMath::Clamp(Abv, -99, 99), A = FMath::Abs(V); const bool b2 = V < 0 || A > 9; if (UWidgetSwitcher* S = N->W<UWidgetSwitcher>(TEXT("WidgetSwitcher_0"))) S->SetActiveWidgetIndex(b2); auto Dg = [&](const TCHAR* W, int32 X) { if (UImage* I = N->W<UImage>(W)) { FSlateBrush B = I->GetBrush(); B.SetResourceObject(FDGData::Asset(FString::Printf(TEXT("/Game/DG/Num/T_Num_%02d"), X))); I->SetBrush(B); } }; if (!b2) Dg(TEXT("Image00"), A); else { N->Show(TEXT("ImageLead"), V < 0); if (V < 0) Dg(TEXT("ImageLead"), 22); N->Show(TEXT("Image10"), A > 9); if (A > 9) Dg(TEXT("Image10"), A / 10); Dg(TEXT("Image11"), A % 10); } N->Play(TEXT("FadeIn")); } };
	auto Mine = [&](int32 K) { const int32 A = You[K] >= 0 ? glass_gain(WHO_PLAYER, You[K]) : 0; return bHalf[K] ? A / 2 : A; }; auto Hers = [&](int32 K) { const int32 A = Her[K] >= 0 ? glass_gain(WHO_FAM, Her[K]) : 0; return G.decree ? -A : A; };
	Spawn(Act(bSealed ? TEXT("Result.Final") : bAnyStrong ? TEXT("Result.Strong") : TEXT("Result.Weak")), TEXT("fam3")); U->SE(TEXT("CheersReaction"));
	View(EView::Board, .12f); U->Board()->Turn(true); Spawn(Run(TEXT("CS_Battle_Judge_Start")), TEXT("judge")); for (auto& S : GlassNo) if (IsValid(S)) S->SetActorHiddenInGame(true); co_await Until([] { return true; }); co_await Wait(.03f);
	U->Board()->Set(HerOwn, G.f_max, MyWas, G.p_max); D->Show(TEXT("HorizontalBox_Player"), false); Put(TEXT("Overlay_2"), TEXT("Image_Drink_Fam_00"), TEXT("NumberFam00"), Her[0], Hers(0)); Put(TEXT("Overlay_3"), TEXT("Image_Drink_Fam_01"), TEXT("NumberFam01"), Her[1], Hers(1)); D->Play(TEXT("FadeIn_Fam")); U->SE(TEXT("JudgeBottleSlotin"));
	if (HerOwn >= G.f_max) { co_await Wait(.1f); Ui->StopBGM(1); co_await Wait(ADGBoard::CountTime(HerAbv) + .1f); } else co_await Wait(ADGBoard::CountTime(HerAbv) + .2f);
	const bool bOut = G.p_alc >= G.p_max || G.f_alc >= G.f_max;
	U->Board()->Set(G.f_alc, G.f_max, G.p_alc, G.p_max); D->Show(TEXT("HorizontalBox_Player"), true); Put(TEXT("Overlay_1"), TEXT("Image_Drink_Player_00"), TEXT("NumberPlayer00"), You[0], Mine(0)); Put(TEXT("Overlay_0"), TEXT("Image_Drink_Player_01"), TEXT("NumberPlayer01"), You[1], Mine(1)); D->Play(TEXT("FadeIn_Player")); U->SE(TEXT("JudgeBottleSlotin")); if (bBless) U->SE(TEXT("Playerlimit"));
	if (bOut) { co_await Wait(.1f); Ui->StopBGM(1); co_await Wait(FMath::Max(0.f, ADGBoard::CountTime(MyAbv) - .1f)); } else co_await Wait(ADGBoard::CountTime(MyAbv));
	HudNumbers(); if (!bOut) Music(); co_await Wait(1 + Frame * (bOut ? 2 : 6)); Drop(D); U->Board()->Turn(false); bSealed = false; MoveCam(FVector::ZeroVector, FRotator::ZeroRotator, .2f); View(EView::Normal, .3f); LastCard = MyGlasses;
	// the glass nobody took goes back to the middle
	if (!bOut) { bool bAny = false; for (int32 I = 0; I < Glass.Num(); ++I) if (IsValid(Glass[I]) && G.glass[I].taken == WHO_NONE && !G.glass[I].removed && !bAny) { bAny = true; if (!Glass[I]->GetActorLocation().Equals(GlassAt[FMath::Min(1, Glass.Num() - 1)], .5f)) { FVector To = Spot[1]; To.Z = Glass[I]->GetActorLocation().Z; To.Y = Glass[I]->GetActorLocation().Y; Glass[I]->MoveTo(To, .3f); co_await Wait(.3f); } } }
	UE_LOG(LogTemp, Display, TEXT("DG: turn %d: you drank %d, Femme %d -> you %d/%d, Femme %d/%d"), G.turn, MyAbv, HerAbv, G.p_alc, G.p_max, G.f_alc, G.f_max);
}
/** New cards; whatever is over the hand limit has to go for a few coins. */
FDGCo UDGDirector::DrawCards()
{
	UDGUI* U = UI(); FamIdle(); const bool bKiss = G.pukey_rank >= 0; const int32 Was = bKiss ? 0 : G.hand_n; TArray<int32> Dr; for (int32 I : You) if (I >= 0) Dr.Add(G.glass[I].drink);
	for (int32 I = 0; I < Glass.Num(); ++I) if (IsValid(Glass[I]) && G.glass[I].taken == WHO_NONE && !G.glass[I].removed) { G.glass[I].known = true; GlassLook(I); }
	TArray<FDGCard> L; for (int32 I = 0; I < Was; ++I) L.Add(CardOf(I, true)); int32 Over = draw_after_cheers(LastCard); co_await Wait(.2f); GlassesClear();
	// GA_MainGameState_DrawCard: down to the hand, the glasses turn into cards and fly into it
	Hud(false); View(EView::Cards, .5f); if (bKiss) { L.Reset(); for (int32 I = 0; I < G.hand_n; ++I) L.Add(CardOf(I, true)); } UDGHand* H = Cast<UDGHand>(U->Open(TEXT("WB_MainGame_BeforeStart_V2"), 10)); H->Show(TEXT("WB_ChoiseHandItem_Right"), false); H->SetCards(L); U->SE(TEXT("Framein"));
	TObjectPtr<UDGScreen> D;
	if (G.hand_n > Was && !bKiss)
	{
		D = Overlay(TEXT("WB_MainGame_DrawCard"), 9); /* behind the hand (10), as in the original: its black sheet would cover the cards and take every click while some have to be given up */ D->SetVisibility(ESlateVisibility::HitTestInvisible); D->Show(TEXT("DiscardCoin"), false); D->Play(TEXT("FadeIn")); TArray<TWeakObjectPtr<UDGScreen>> Cs; if (UPanelWidget* P = D->W<UPanelWidget>(TEXT("HorizontalBox_Card"))) P->ClearChildren(); U->SE(TEXT("TrickCardServe")); int32 Sp = 0; TArray<int32> Special; for (int32 I : Dr) if (drinks[I].card >= 0) Special.Add(I);
		for (int32 I = Was; I < G.hand_n; ++I)
		{
			UDGScreen* C = D->AddScreen(TEXT("HorizontalBox_Card"), TEXT("WB_MainGame_SkillCard_Draw")); if (!C) continue; if (UHorizontalBoxSlot* S = Cast<UHorizontalBoxSlot>(C->Slot)) { S->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); S->SetVerticalAlignment(VAlign_Center); S->SetHorizontalAlignment(HAlign_Center); }
			// only a special drink's own card starts as that bottle
			const FJObj J = FDGData::LoadJson(FString::Printf(TEXT("Game/Gameplay/MainGame/SkillItem/DA_SkillItemV2_%04d.json"), CardOf(I, true).Num)); bool bSp = false; if (J) J->TryGetBoolField(TEXT("bIsSpecial"), bSp); const bool bBottle = bSp && Sp < Special.Num();
			C->SetImage(TEXT("Image"), bBottle ? BottlePic(Special[Sp++]) : FString(TEXT("/Game/Bacchus/Art/Prop/Glass/Texture/T_GLASS_A_TYPEA_LOOP/T_GLASS_A_TYPEA_LOOP_0001"))); Cs.Add(C);
		}
		co_await Wait(.5f); U->SE(TEXT("TakeTrickCard")); for (int32 I = 0; I < Cs.Num(); ++I) if (Cs[I].IsValid() && Was + I < G.hand_n) { Cs[I]->SetImage(TEXT("Image"), CardOf(Was + I, true).Icon()); if (UImage* M = Cs[I]->W<UImage>(TEXT("Image"))) M->SetDesiredSizeOverride(FVector2D(225, 400)); Cs[I]->Play(TEXT("ChangeToCard")); }
		co_await Wait(.5f); for (TWeakObjectPtr<UDGScreen>& C : Cs) if (C.IsValid()) C->Play(TEXT("Draw")); co_await Wait(.3f); for (TWeakObjectPtr<UDGScreen>& C : Cs) if (C.IsValid()) C->Show(TEXT("Image"), false);
		L.Reset(); for (int32 I = 0; I < G.hand_n; ++I) L.Add(CardOf(I, true)); if (IsValid(H)) H->SetCards(L); co_await Wait(1.f);
	}
	// Bad Buzz cannot be discarded: it stays until it wears off, and only the other cards count towards the limit
	TArray<int32> Buzz; for (int32 I = 0; I < G.hand_n; ++I) if (G.hand[I].type == C_BADBUZZ) Buzz.Add(I); Over = FMath::Min(Over, G.hand_n - Buzz.Num());
	if (Over > 0 && IsValid(H))
	{
		UDGCoin* Cn = D ? D->W<UDGCoin>(TEXT("DiscardCoin")) : nullptr; if (Cn) { Cn->Set(G.coins); Cn->Slide(true); }
		TSharedRef<bool> bGone = MakeShared<bool>(false); H->Discard(Over, [this, bGone, U, Cn](TArray<int32> Out) { *bGone = true; for (int32 I : Out) discard_card(I); U->SE(TEXT("GainCoins")); if (Cn) Cn->Set(G.coins, true); }, Buzz); H->Focus(H->FirstFocus(), true);
		const double T0 = Now; int32 Auto = 0; co_await Until([this, H, bGone, T0, Over, &Auto, Buzz] { if (bAuto && Now > T0 + .4 && !*bGone && IsValid(H)) { while (Buzz.Contains(Auto)) ++Auto; if (H->Ticked() < Over) H->Tick_(Auto++); else if (H->Confirm) { auto F = H->Confirm; F(); } } return *bGone || !IsValid(H); }); co_await Wait(.8f);
	}
	if (IsValid(H)) U->Close(H); if (D) { if (UDGCoin* Cn = D->W<UDGCoin>(TEXT("DiscardCoin"))) Cn->Slide(false); D->Play(TEXT("FadeOut")); } View(EView::Normal, .5f); co_await Wait(.5f); if (D) Drop(D);
	Hud(true);
}
/** Femme proposes a new rule once her gauge is full. */
FDGCo UDGDirector::FamRule()
{
	{ static bool bOnce = false; int32 X = 0; if (!bOnce && FParse::Value(FCommandLine::Get(), TEXT("DGGauge="), X)) G.gauge = FMath::Max(G.gauge, X); bOnce = true; } // test runs: a full gauge after the first turn
	if (!rule_due()) co_return; UDGUI* U = UI(); static bool bSeen = false; const bool bFirst = !bSeen && !(U->Progress->Tips.Contains(TEXT("FemmeTrick"))); bSeen = true; U->Progress->Tips.AddUnique(TEXT("FemmeTrick")); rule_suggest(true); Hud(true); DGCoinPanel(Hud0, true); UDGChoice* C = nullptr; TSharedRef<int32> R = MakeShared<int32>(0);
	int32 Sc = 0; bool bOk = false, bNew = true; ADGBoard* Eyes = U->Board(); Eyes->GlowBegin(); // the room darkens and the eyes flare up and pulse until she has her answer
	while (!bOk)
	{
		if (bNew) { Kill(Sc); Hush(); Spawn(PlayFam(TEXT("Bacchus.Anim.Fam.MainGame.Suggest"), false, 0, true), TEXT("fam")); Sc = Spawn(Run(TEXT("CS_Battle_FamRule_Suggest"), Args({ { TEXT("IsFirst"), bFirst ? 1.f : 0.f }, { TEXT("FamSkillID"), (float)G.sugg[0] }, { TEXT("PartnerFamSkillID"), (float)G.sugg[1] } })), TEXT("talk")); co_await Wait(.2f + Eyes->GlowDelay()); U->SE(TEXT("OpenInfoPanel")); }
		TObjectPtr<UDGScreen> S = Overlay(TEXT("WB_MainGame_SuggestFamRule"), 12); if (UDGCardPanel* P = S->W<UDGCardPanel>(TEXT("Dialogue"))) { P->SetRule(G.sugg[1] ? FText::Format(INVTEXT("{0} & {1}"), RuleName(G.sugg[0]), RuleName(G.sugg[1])) : RuleName(G.sugg[0]), G.sugg[1] ? FText::Format(INVTEXT("{0}\n{1}"), RuleBody(G.sugg[0]), RuleBody(G.sugg[1])) : RuleBody(G.sugg[0])); if (P->HasAnim(TEXT("In"))) P->Play(TEXT("In")); }
		if (!IsValid(C)) { co_await Wait(.2f); C = Cast<UDGChoice>(U->Open(TEXT("WB_Choise"), 20)); C->bLeftKeeps = true; } if (*R != 2) *R = 0; C->SetIsEnabled(true); C->Set(U_(TEXT("SYS_05BTN_ING_050")), U_(TEXT("SYS_05BTN_ING_051")), rule_change_cost()); C->OnFast = [R] { *R = 2; }; C->OnPick = [R](bool b) { if (!b) *R = 1; }; const double T0 = Now; co_await Until([this, R, T0] { if (bAuto && Now > T0 + .5) *R = rnd(4) ? 2 : 1; return *R != 0; });
		bNew = false; if (*R == 1) { if (rule_change()) { bNew = true; Eyes->GlowChanged(); U->SE(TEXT("LoseCoins")); HudNumbers(); C->SetIsEnabled(false); } else if (bAuto) *R = 2; else { U->SE(TEXT("Error")); co_await Wait(.5f); } }
		if (*R != 2) { Drop(S); continue; }
		// GA_MainGameState_SuggestChangeRules: the coins go as you press, the hands and the rule when the hand has closed
		bOk = true; DGCoinPanel(Hud0, false); TWeakObjectPtr<UDGScreen> Sw = S.Get(), Cw = C; U->After(bAuto ? .01f : .8f, [this, U, Sw, Cw] { if (Sw.IsValid()) { TObjectPtr<UDGScreen> P = Sw.Get(); Drop(P); } if (Cw.IsValid()) U->Close(Cw.Get()); });
	}
	// Femme agrees half a second after the press; the cut-in starts as she finishes and runs on into the next bottles
	Kill(Sc); Hush(); co_await Wait(.5f); Eyes->EyesHold = 3; rule_accept(); HudNumbers(); Eyes->GlowActivate(); co_await PlayFam(TEXT("Bacchus.Anim.Fam.MainGame.Suggest.Yes"), true, 0, true); Spawn(Run(TEXT("CS_Battle_FamRule_CutIn")), TEXT("cutin")); co_await Wait(.9f + .041667f * 6 + .034f); Eyes->EyesHold = -1; Eyes->GlowEnd();
	UE_LOG(LogTemp, Display, TEXT("DG: new rule %s %s"), *RuleName(G.rule[0]).ToString(), *RuleName(G.rule[1]).ToString());
}

// ---------------------------------------------------------------- experience and game over
FDGCo UDGDirector::Growth(FText Retry, bool bLeftOnly, bool bOver)
{
	UDGUI* U = UI(); bSkip = false; if (!bOver && G.run_xp <= 0) co_return; bWantNext = false; TWeakObjectPtr<UDGScreen> S = U->Open(TEXT("WB_GameOver"), bOver ? 66 : 46); S->Show(TEXT("SkipButton"), false); if (!bOver) S->Show(TEXT("BK"), false); const bool bCut = bOver && bEndBack, bOnly = bCut && G.challenge && Retry.IsEmpty(); bEndBack = false; if (!bCut) S->Play(TEXT("FadeIn")); if (bOnly) S->Show(TEXT("VerticalBox_67"), false);
	UDGGauge* Gg = S->W<UDGGauge>(TEXT("WB_GameOver_Gauge")); const int32 L0 = G.p_level, X0 = G.xp; if (Gg) Gg->Init(X0, L0, G.difficulty); co_await Wait(bCut ? .2f : .7f);
	if (!bOnly && S.IsValid())
	{
		// the four values of the level stand there from the start; a level gained puts arrows and new numbers beside them
		static const TCHAR* Cat[4] = { TEXT("SYS_05BTN_MNU_020"), TEXT("SYS_05BTN_MNU_022"), TEXT("SYS_05BTN_MNU_023"), TEXT("SYS_05BTN_MNU_021") }; TWeakObjectPtr<UDGScreen> Row[4];
		auto Put1 = [&](int32 K, int32 V) { UDGScreen* E = Row[K].Get(); if (!E) return; const int32 O = level_stat(L0, K); E->SetText(TEXT("Text_New"), FString::FromInt(V)); for (const TCHAR* N : { TEXT("Image_Arrow"), TEXT("Text_New") }) if (UWidget* Wg = E->W<UWidget>(N)) Wg->SetVisibility(V != O ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden); if (V != O) U->SE(TEXT("StatUp")); E->Play(TEXT("FadeIn")); };
		for (int32 K = 0; K < 4; ++K) { Row[K] = S->AddScreen(TEXT("VerticalBox_StatusUpRoot"), TEXT("WB_GameOver_StatusUp")); if (!Row[K].IsValid()) continue; Row[K]->SetText(TEXT("Text_Category"), U_(Cat[K])); Row[K]->SetText(TEXT("Text_Old"), FString::FromInt(level_stat(L0, K))); Put1(K, level_stat(L0, K)); }
		apply_xp(); Sync(); U->Save(); const int32 X1 = G.xp; int32 X = X0, Lv = L0; TSharedRef<bool> Skip = MakeShared<bool>(false); auto Cut = [Skip] { *Skip = true; };
		auto Up = [&](int32 L) { if (Gg) Gg->Play(TEXT("LevelUp"), nullptr, .5f); U->SE(TEXT("LevelUp")); U->SE(TEXT("LevelCountUp")); for (int32 K = 0; K < 4; ++K) if (level_stat(L, K) != level_stat(Lv, K)) Put1(K, level_stat(L, K)); Lv = L; };
		S->OnClick(TEXT("SkipButton"), Cut); GrowthSkip = Cut; S->Show(TEXT("SkipButton"), true); if (UDGScreen* Sk = S->Sub(TEXT("SkipButton"))) Sk->SetLoc(TEXT("LabelText"), TEXT("UI"), TEXT("SYS_05BTN_EVT_000"));
		TObjectPtr<UAudioComponent> Lp = PlaySE(TEXT("ExpGauge_Loop"), 1, TEXT("Exp"), true); double T = Now;
		while (X < X1 && !*Skip && S.IsValid()) { co_await Until([this, T, Skip] { return *Skip || Now >= T + .05; }); while (X < X1 && Now >= T + .05) { T += .05; ++X; const int32 L = FMath::Min(UDGProgress::LevelAt(X, G.difficulty), G.p_level); if (Gg) Gg->Init(X, FMath::Max(L, Lv), G.difficulty); if (L > Lv) Up(L); } }
		if (G.p_level > Lv) Up(G.p_level); if (S.IsValid() && Gg) Gg->Init(X1, G.p_level, G.difficulty);
		GrowthSkip = nullptr; if (S.IsValid()) S->Show(TEXT("SkipButton"), false); if (IsValid(Lp)) Lp->Stop(); U->SE(TEXT("ExpGauge_Stop")); co_await Wait(.2f);
	}
	Sync(); U->Save(); if (!bOver) { bNext = false; bWantNext = true; const double T1 = Now; TSharedRef<bool> Ok = MakeShared<bool>(false); TWeakObjectPtr<UDGScreen> B = U->Open(TEXT("WB_LevelUpOk"), 48); if (B.IsValid()) { B->OnClick(TEXT("OkButton"), [Ok] { *Ok = true; }); if (UDGButton* X = B->Btn(TEXT("OkButton"))) B->Focus(X, true); B->Show(TEXT("HelpNav"), false); } co_await Until([this, Ok, T1] { return *Ok || (bAuto && Now > T1 + .5) || (G.p_level < 0); }); bWantNext = false; if (B.IsValid()) U->Close(B.Get()); if (S.IsValid()) { S->Play(TEXT("FadeOut")); co_await Wait(.5f); if (S.IsValid()) U->Close(S.Get()); } co_return; }
	if (Retry.IsEmpty()) Retry = U_(TEXT("SYS_05BTN_TTL_000")); Result = 1; if (bAuto) Result = 2; else { UDGChoice* C = Cast<UDGChoice>(U->Open(TEXT("WB_Choise"), 70)); TSharedRef<int32> R = MakeShared<int32>(0); C->Set(U_(TEXT("SYS_05BTN_END_000")), bLeftOnly ? FText() : Retry); C->OnPick = [R](bool b) { *R = b ? 2 : 1; }; co_await Until([R] { return *R != 0; }); Result = *R; U->Close(C); }
	if (S.IsValid()) { S->Play(TEXT("FadeOut"), nullptr, .5f); co_await Wait(1.f); Fade.C = FLinearColor::Black; Fade.To(1, 0); if (S.IsValid()) U->Close(S.Get()); } for (auto& KV : Extra) Drop(KV.Value); Extra.Reset(); Drop(Film); Drop(Ending); ComicClose(); White.To(0, 0);
	const uint8 From = RetryFrom; RetryFrom = 0;
	if (Result == 1) { if (From) { const TArray<uint8>& B = From == 1 ? SnapBattle : From == 2 ? SnapSearch : SnapPrev; if (B.Num()) Restore(B); } else if (bOver && !bLeftOnly) { if (G.challenge) NewChallenge(); else NewGame(G.difficulty); } SaveRun(); Next = ENext::Title; }
	else if (From) { const TArray<uint8> B = From == 1 ? SnapBattle : From == 2 ? SnapSearch : SnapPrev; if (B.Num()) Restore(B); G.retry = true; Next = G.where == 1 ? ENext::SearchResume : ENext::Match; }
	else { if (G.challenge) NewChallenge(); else NewGame(G.difficulty); G.seen_opening = true; G.retry = true; Next = ENext::Match; }
	if (bAuto && G.challenge) UE_LOG(LogTemp, Display, TEXT("DG: challenge run ended"));
}
FDGCo UDGDirector::Win() { co_return; } FDGCo UDGDirector::MatchStart() { co_return; } UDGScreen* UDGDirector::Main0() { return Hud0; }

// ---------------------------------------------------------------- save
void UDGDirector::Snap(TArray<uint8>& To) { To.SetNumUninitialized(sizeof(game_t)); FMemory::Memcpy(To.GetData(), &G, sizeof(game_t)); }
/** Back to a saved moment; what was learnt since stays. */
void UDGDirector::Restore(const TArray<uint8>& F)
{
	const game_t Was = G; FMemory::Memcpy(&G, F.GetData(), FMath::Min<int32>(F.Num(), sizeof(game_t))); G.xp = FMath::Max(G.xp, Was.xp); G.p_level = FMath::Max(G.p_level, Was.p_level); G.endings |= Was.endings; G.endings_run |= Was.endings_run; G.memos |= Was.memos; G.tip_lust |= Was.tip_lust; G.tips |= Was.tips; G.seen_opening |= Was.seen_opening; G.run_xp = 0; G.hand_limit = hand_limit_calc();
}
void UDGDirector::Sync()
{
	UDGProgress* P = UI()->Progress; P->Level = G.p_level; P->TotalXP = G.xp; P->Coins = G.coins; P->GameLevel = G.level; P->Round = G.round; P->Difficulty = G.difficulty; P->Souls.Reset(); for (int32 I = 0; I < SOUL_COUNT; ++I) for (int32 K = 0; K < G.soul_n[I]; ++K) P->Souls.Add(ANSI_TO_TCHAR(soul_ids[I]));
	for (int32 I = 0; I < 11; ++I) if (G.endings >> I & 1) P->Endings.AddUnique(I); for (int32 I = 0; I < 16; ++I) if (G.memos >> I & 1) P->Tips.AddUnique(FString::Printf(TEXT("SYS_MEMO_%03d"), I * 10));
}
int32 UDGDirector::ActiveRule(int32 I) const { return I >= 0 && I < 2 ? G.rule[I] : 0; }
TArray<int32> UDGDirector::SoulCards() const
{
	TArray<int32> L; if (AtSoul >= 0) for (int32 C = 0; C < 10; ++C) if (souls[AtSoul].rmask >> C & 1) L.Add(C + 1); // the dialog knows cards 1 to 10
	return L;
}
void UDGDirector::SaveRun() { Sync(); UDGProgress* P = UI()->Progress; P->bStarted = true; Snap(G.challenge ? P->RunChallenge : P->Run); UI()->Save(); if (Mode == EMode::Match || Mode == EMode::Search) SavedToast(FDGMod::Get().bSafe); }
/** "Autosaved" slides in at the lower left, stays 2.5 s after the last save and slides out (BCS_AutoSaveToastWidget: DisplaySeconds). */
void UDGDirector::SavedToast(bool bNot)
{
	const int32 Id = ++ToastNo; if (!Toast) { Toast = Overlay(TEXT("WB_AutoSaveToast"), 90); if (!Toast) return; Toast->SetVisibility(ESlateVisibility::HitTestInvisible); Toast->Play(TEXT("In")); }
	// the test menu changed the game: say that this autosave was skipped, instead of skipping it in silence
	Toast->SetText(TEXT("TextBlock_AutoSave"), bNot ? FText::FromString(TEXT("Not saved: safe mode is on")) : FDGData::Text(TEXT("UI"), TEXT("SYS_AUTOSAVE_000")));
	TWeakObjectPtr<UDGScreen> W = Toast; UI()->After(2.65f, [this, Id, W] { if (Id != ToastNo || !W.IsValid() || Toast != W.Get()) return; Toast = nullptr; W->Play(TEXT("Out")); UI()->After(.31f, [this, W] { if (W.IsValid()) { TObjectPtr<UDGScreen> P = W.Get(); Drop(P); } }); });
}
bool UDGDirector::LoadRun(bool bCh) { UDGProgress* P = UI()->Progress; const TArray<uint8>& R = bCh ? P->RunChallenge : P->Run; if (R.Num() < 64) return false; G = game_t{}; G.doping_rank = -1; FMemory::Memcpy(&G, R.GetData(), FMath::Min<int32>(R.Num(), sizeof(game_t))); if (R.Num() <= (int32)offsetof(game_t, fam_won)) G.fam_won = G.level > 1 || G.level_wins > 0 || G.keys_ever || G.challenge; /* a save from before 0.2.5 */ for (int32 E : P->Endings) G.endings |= 1 << E; return true; }
/** Rounds won in the challenge that is under way, -1 without one. */
int32 UDGDirector::ChallengeWins() { const TArray<uint8>& R = UI()->Progress->RunChallenge; if (R.Num() < 64) return -1; game_t X = game_t{}; FMemory::Memcpy(&X, R.GetData(), FMath::Min<int32>(R.Num(), sizeof(game_t))); return X.level_wins; }
/** Test runs can start anywhere: -DGLevel= -DGWins= -DGLives= -DGCoins= -DGKeysHeld= -DGWhere=1 -DGPaint= */
void UDGDirector::TestState()
{
	auto I = [](const TCHAR* K, auto& V) { int32 X; if (FParse::Value(FCommandLine::Get(), K, X)) V = X; }; I(TEXT("DGLevel="), G.level); I(TEXT("DGWins="), G.level_wins); I(TEXT("DGLives="), G.lives); I(TEXT("DGCoins="), G.coins); I(TEXT("DGKeysHeld="), G.keys); I(TEXT("DGWhere="), G.where); I(TEXT("DGPaint="), G.paintings); I(TEXT("DGRound="), G.round); I(TEXT("DGEndings="), G.endings); G.keys_ever |= G.keys; G.round = FMath::Max(G.round, G.challenge ? 1 : FMath::Min(G.level_wins + 1, 3));
	int32 W; if (FParse::Value(FCommandLine::Get(), TEXT("DGSearch="), W)) { G.last_p_alc = 15; search_begin(W != 0); G.where = 1; } if (FParse::Value(FCommandLine::Get(), TEXT("DGBunny="), W)) G.rabbit[W & 7] = 0; FParse::Value(FCommandLine::Get(), TEXT("DGSoul="), W); FParse::Value(FCommandLine::Get(), TEXT("DGResult="), FDGMod::Get().Result); bool bT = false; if (FParse::Bool(FCommandLine::Get(), TEXT("DGLust="), bT)) G.tip_lust = bT;
}
void UDGDirector::NewGame(int32 D)
{
	// LEVEL and coins carry over (SYS_05BTN_TTL_080), and everything that was found out
	UDGProgress* P = UI()->Progress; const game_t Was = G; const bool bHad = P->Run.Num() >= 64 || Was.p_level > 0; game_new(D); if (bHad) { G.xp = FMath::Max(Was.xp, P->TotalXP); G.coins = FMath::Max(100, FMath::Max(Was.coins, P->Coins)); G.endings = Was.endings; G.memos = Was.memos; G.tip_lust = Was.tip_lust; G.tips = Was.tips; G.paintings = Was.paintings; G.seen_opening = Was.seen_opening; }
	G.p_level = UDGProgress::LevelAt(G.xp, D); G.lives = level_lives(); G.hand_limit = hand_limit_calc(); for (int32 E : P->Endings) G.endings |= 1 << E; SaveRun();
}
void UDGDirector::NewChallenge() { UDGProgress* P = UI()->Progress; const game_t Was = G; game_new_challenge(); G.xp = P->TotalXP; G.p_level = UDGProgress::LevelAt(G.xp, 1); G.lives = level_lives(); G.hand_limit = hand_limit_calc(); G.seen_opening = true; G.tip_lust = Was.tip_lust; for (int32 E : P->Endings) G.endings |= 1 << E; P->bChallengeSeen = true; SaveRun(); }
