// Looking for souls. Places, texts and conditions are the original level's and scripts' own.
#include "DGSearch.h"
#include "DGPlatform.h"
#include "DGCrumb.h"
#include "DGAssets.h"
#include "DGDirector.h"
#include "DGFemme.h"
#include "DGMatchUI.h"
#include "DGMenus.h"
#include "DGStage.h"
#include "DGAura.h"
#include "DGFirefly.h"
#include "DGUI.h"
#include "DGMod.h"
#include "DGTouch.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Components/PointLightComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"
#include "GameFramework/PlayerInput.h"
#include "Misc/CommandLine.h"
#include "Misc/App.h"
#include "Engine/PointLight.h"
#include "Components/LightComponent.h"
using namespace dgr;

void DGRegisterSearch() { UDGScreen::Register(TEXT("WB_SearchMode"), UDGSearchHud::StaticClass()); UDGScreen::Register(TEXT("DG_Pick"), UDGPick::StaticClass()); }
void UDGSearchHud::OnBack() { UI()->Open(TEXT("WB_GameMenu"), 50); }

// ---------------------------------------------------------------- on foot
static const float EyeUp = 90, HalfH = 90; // capsule 90 (BP_Player_Search), camera at 65 (GameplayCamera) + 25 (CSV_PlayerCamera_Search); after a loss 40 lower (CR_FirstPerson_Search_Toilet)
ADGWalker::ADGWalker()
{
	PrimaryActorTick.bCanEverTick = true; GetCapsuleComponent()->InitCapsuleSize(34, HalfH); bUseControllerRotationYaw = false; AutoPossessAI = EAutoPossessAI::Disabled;
	GetCapsuleComponent()->SetCollisionObjectType(ECC_Pawn); GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics); GetCapsuleComponent()->SetCollisionResponseToAllChannels(ECR_Block);
	UCharacterMovementComponent* M = GetCharacterMovement(); M->bRunPhysicsWithNoController = true; M->MaxWalkSpeed = 280; M->MaxAcceleration = 2048; M->BrakingDecelerationWalking = 2048; M->MaxStepHeight = 45; M->DefaultLandMovementMode = MOVE_Walking; M->bOrientRotationToMovement = false;
	// the original carries a light above the player, too
	Lamp = CreateDefaultSubobject<UPointLightComponent>(TEXT("Lamp")); Lamp->SetupAttachment(RootComponent); Lamp->SetRelativeLocation(FVector(0, 0, 100)); Lamp->IntensityUnits = ELightUnits::Unitless; Lamp->Intensity = 1; Lamp->AttenuationRadius = 900; Lamp->SourceRadius = 30; Lamp->bUseInverseSquaredFalloff = false; Lamp->LightFalloffExponent = 2.2f; Lamp->CastShadows = false; Lamp->SpecularScale = 0; Lamp->SetLightColor(FLinearColor(1, .62f, .78f));
	Lamp->Intensity = 1.4f; Lamp->AttenuationRadius = 2200; Lamp->LightFalloffExponent = 1.5f; // brighter than the original, as asked: above all away from where one stands
	float X; if (FParse::Value(FCommandLine::Get(), TEXT("DGLamp="), X)) Lamp->Intensity = X;
}
FVector ADGWalker::Eye() const { return GetActorLocation() + FVector(0, 0, EyeUp - (bLow ? 40 : 0)); }
void ADGWalker::Put(const FVector& P, bool bLoc, const FRotator& R, bool bRot)
{
	if (bLoc) { GetCharacterMovement()->StopMovementImmediately(); SetActorLocation(P, false, nullptr, ETeleportType::TeleportPhysics); Last = P; } if (bRot) View = FRotator(R.Pitch, R.Yaw, 0);
}
void ADGWalker::Tick(float Dt)
{
	Super::Tick(Dt); UDGDirector* W = D.Get(); if (!W) return; UDGUI* U = W->UI(); UCharacterMovementComponent* M = GetCharacterMovement(); U->Mouse();
	const bool bFree = W->Walking(); FDGMod& Mod = FDGMod::Get(); const bool bAir = Mod.bFly || Mod.bNoclip; if (GetActorEnableCollision() == Mod.bNoclip) SetActorEnableCollision(!Mod.bNoclip); const EMovementMode Want = bFree && !bAir ? MOVE_Walking : MOVE_None; if ((M->MovementMode == MOVE_None) != (Want == MOVE_None)) M->SetMovementMode(Want);
	if (!bFree) { return; }
	// Exactly the original: mouse counts x .07 (AxisConfig) x step (BCS_DeveloperSettings_UserSettings) x 1.5 (Data_PlayerSearch) x 2.5 (PlayerController scale).
	// Straight from the window, not through PlayerInput: that gets nothing while the viewport does not hold the mouse.
	static const float Steps[] = { .2f, .4f, .6f, .8f, 1, 1.25f, 1.5f, 1.75f, 2, 2.5f }; const float Sens = Steps[FMath::Clamp(FMath::RoundToInt(U->Get(EDGSet::LookSensitivity) / 10.f), 1, 10) - 1] * 3.75f, Inv = U->Get(EDGSet::LookInvert) ? -1 : 1; FVector2D L(0, 0);
	if (U->Captured() && FPlatformTime::Seconds() > U->CaptureT + .25) L = U->Moved * .07f * Sens; U->Moved = FVector2D::ZeroVector;
	L += FVector2D(U->Axis(EKeys::Gamepad_RightX), -U->Axis(EKeys::Gamepad_RightY)) * Sens * 60 * Dt; // there it is added once a frame
	View.Yaw += L.X; View.Pitch = FMath::Clamp(View.Pitch - L.Y * Inv, -89.f, 89.f);
	auto Is = [U](FKey A, FKey B) { return U->Held.Contains(A) || U->Held.Contains(B); };
	FVector2D V((Is(EKeys::W, EKeys::Up) ? 1 : 0) - (Is(EKeys::S, EKeys::Down) ? 1 : 0) + U->Axis(EKeys::Gamepad_LeftY), (Is(EKeys::D, EKeys::Right) ? 1 : 0) - (Is(EKeys::A, EKeys::Left) ? 1 : 0) + U->Axis(EKeys::Gamepad_LeftX)); V += FDGTouch::Get().Stick;
	M->MaxWalkSpeed = 280 * FMath::Clamp(U->Get(EDGSet::SearchSpeed), 50, 130) / 100.f * W->Speed; const FRotationMatrix R(FRotator(0, View.Yaw, 0)); if (V.Size() > 1) V.Normalize();
	if (bAir)
	{
		// the test menu's flying, in real time so that it also works while the game stands still; along a wall it slides
		const FVector Go = Mod.Drive(View) * Mod.FlySpeed * FMath::Min<float>(FApp::GetDeltaTime(), .1f); FHitResult Hit; SetActorLocation(GetActorLocation() + Go, !Mod.bNoclip, &Hit); if (!Mod.bNoclip && Hit.bBlockingHit) SetActorLocation(GetActorLocation() + FVector::VectorPlaneProject(Go * (1 - Hit.Time), Hit.Normal), true);
		bMoved |= !Go.IsNearlyZero(); Last = GetActorLocation(); return;
	}
	if (!V.IsNearlyZero(.1)) { AddMovementInput(R.GetScaledAxis(EAxis::X), V.X); AddMovementInput(R.GetScaledAxis(EAxis::Y), V.Y); bMoved = true; }
	// a step every half second while moving, right and left in turn; after a loss always the restroom's sound (SC_MainGame_Serach_FootStep)
	Last = GetActorLocation(); Step += Dt; if (Step >= .5f) { Step = 0; if (!GetVelocity().IsNearlyZero(1)) { U->SE(*FString::Printf(TEXT("Footstep/Footstep_%s_%s"), bLow ? TEXT("Toilet") : TEXT("Bar"), bLeft ? TEXT("L") : TEXT("R"))); bLeft = !bLeft; } }
	// fell out of the level
	if (Last.Z < -900) Put(FVector(0, 0, 95), true, FRotator(0, -90, 0), true);
}
bool ADGWalker::Key(const FKey& K)
{
	UDGDirector* W = D.Get(); if (!W || !W->Walking()) return false;
	const bool bGo = K == EKeys::LeftMouseButton || K == EKeys::E || K == EKeys::Enter || K == EKeys::SpaceBar || K == EKeys::Gamepad_FaceButton_Bottom || K == EKeys::Gamepad_FaceButton_Left;
	if (bGo && At >= 0) { W->Examine(At); return true; } return bGo && K != EKeys::LeftMouseButton;
}
bool UDGDirector::Walking() const { UDGScreen* F = UI()->Front(); return bRunning && !FDGMod::Get().Busy() && bControl && Walker && F && (F->Name == TEXT("WB_SearchMode") || (Mode == EMode::Search && F->Name == TEXT("WB_MainGame"))); }

// ---------------------------------------------------------------- what can be examined
static const TCHAR* SoulText(int32 S) { static FString X; X = ANSI_TO_TCHAR(soul_ids[S]); return *X; }
static FText Souls_(int32 S, const TCHAR* Sfx) { return FDGData::Text(TEXT("Bar_Souls"), FString(SoulText(S)) + Sfx); }
static FString Ghost(int32 S, bool bMenu)
{
	FString F; FString Id = SoulText(S); Id.RemoveFromStart(TEXT("SOULS_")); FString A, B; Id.Split(TEXT("_"), &A, &B); const TCHAR* Cap[] = { TEXT("Blessed"),TEXT("Drunkard"),TEXT("Envy"),TEXT("Gluttony"),TEXT("Greed"),TEXT("Lust"),TEXT("Miser"),TEXT("Pride"),TEXT("Rejection"),TEXT("Sloth"),TEXT("Wrath"),TEXT("Charity"),TEXT("Courage"),TEXT("Dareka"),TEXT("Faith"),TEXT("Hope"),TEXT("Ice"),TEXT("Justice"),TEXT("Order"),TEXT("Prudence"),TEXT("Gold"),TEXT("Silver") };
	for (const TCHAR* C : Cap) if (B.StartsWith(FString(C).ToUpper())) B = FString(C) + B.Mid(FCString::Strlen(C)); A = A.Left(1) + A.Mid(1).ToLower();
	const FJObj J = FDGData::LoadJson(FString::Printf(TEXT("Game/Gameplay/MainGame/Soul/DA_Soul_%s_%s.json"), *A, *B)); if (J) J->TryGetStringField(bMenu ? TEXT("MenuIconFlipbook") : TEXT("IconFlipbook"), F);
	return F.IsEmpty() ? (bMenu ? TEXT("PF_GHOST_A_Menu") : TEXT("PF_GHOST_A")) : F;
}
void UDGDirector::SoulHelp() { if (AtSoul >= 0) UI()->Tutorial(FDGData::Text(TEXT("SoulsSkill"), FString(SoulText(AtSoul)) + TEXT("_NAME")), FDGData::Text(TEXT("SoulsSkill"), FString(SoulText(AtSoul)) + TEXT("_TEXT"))); }
int32 UDGDirector::MatchTurn() const { return Mode == EMode::Match ? G.turn : 0; }
/** What the souls add to your limit (in a match its own bonus, else the one waiting for the next) and to the hand. */
void UDGDirector::SoulBonus(int32& Limit, int32& Hand) const { int M, F, H; soul_bonus(&M, &F, &H); Limit = M + (Mode == EMode::Match ? G.round_max : G.nr_max); Hand = H; }
TArray<FDGSoulShown> UDGDirector::SoulList() const
{
	TArray<FDGSoulShown> L;
	for (int32 K = 0; K < FMath::Min<int32>(G.recent_n, 5); ++K)
	{
		const int32 I = G.recent[K];
		FDGSoulShown& S = L.AddDefaulted_GetRef(); S.Name = FDGData::Text(TEXT("SoulsSkill"), FString(SoulText(I)) + TEXT("_NAME")); S.Text = FDGData::Text(TEXT("SoulsSkill"), FString(SoulText(I)) + TEXT("_TEXT"));
		for (const auto& Q : ADGSprite::Seq(Ghost(I, true))) if (UTexture2D* T = Cast<UTexture2D>(FDGData::Asset(Q.Key))) S.Frames.Add(T);
	}
	return L;
}
/** Seven years of paintings: the next one only appears once the one before has been seen (challenge and after ending 7: all). */
static bool PaintingShown(int32 Before) { return !Before || G.challenge || (G.endings >> 7 & 1) || (G.paintings & Before); }
void UDGDirector::MakePoints()
{
	Points.Reset(); auto Add = [this](const TCHAR* Sc, FVector At, FVector Ext, float Yaw, const TCHAR* Pr, TFunction<bool()> On, int32 Sp = -1, int32 Rb = -1) { FPoint P; P.Script = Sc; P.At = At; P.Ext = Ext; P.Yaw = Yaw; P.Prompt = Pr; P.On = MoveTemp(On); P.Spot = Sp; P.Rabbit = Rb; Points.Add(P); };
	const TCHAR* Ex = TEXT("SYS_05BTN_INT_000"); auto Bar = [] { return !G.in_room; }; auto Room = [] { return G.in_room; };
	Add(TEXT("CS_Serach_ConfirmFinishSearch"), FVector(7, -189, 153), FVector(71, 32, 32), 0, TEXT("SYS_BAR_FEMME"), [this] { return !G.in_room && G.search_win; });
	Add(TEXT("CS_Search_KeyItem_Silver"), FVector(-104, -129, 153), FVector(15, 15, 30), 90, Ex, [this] { return !G.in_room && !bKeysHidden && (G.keys & K_SILVER); });
	Add(TEXT("CS_Search_KeyItem_Gold"), FVector(-72, -155, 171), FVector(15, 15, 30), 90, Ex, [this] { return !G.in_room && !bKeysHidden && (G.keys & K_GOLD); });
	Add(TEXT("CS_Search_KeyItem_GoddessFragment"), FVector(91, -136, 155), FVector(15, 15, 30), 90, Ex, [this] { return !G.in_room && !bKeysHidden && !bFragmentHidden && (G.keys & K_FRAGMENT); });
	Add(TEXT("CS_Search_Tips"), FVector(305, -112, 179), FVector(32), 100, TEXT("SYS_05BTN_INT_000"), [this] { return !G.in_room && G.search_win; });
	Add(TEXT("CS_Search_DoorToBar"), FVector(-1360, -505, -435), FVector(32, 38, 74), -150, TEXT("SYS_05BTN_INT_010"), Bar);
	Add(TEXT("CS_Search_FamRoomDoor"), FVector(-223, -299, 117), FVector(32, 38, 90), 30, Ex, Bar);
	Add(TEXT("CS_Search_FamRoomExit"), FVector(-279, -332, 117), FVector(32, 38, 90), -150, Ex, Room);
	Add(TEXT("CS_Search_Painting_FamRoom"), FVector(-777, -433, 189), FVector(48, 52, 39), 30, Ex, [this] { return G.in_room && PaintingShown(0); });
	Add(TEXT("CS_Search_Painting_Toilet"), FVector(-1312, -613, -404), FVector(16, 48, 27), -150, Ex, [this] { return !G.in_room && PaintingShown(1); });
	Add(TEXT("CS_Search_Painting_Bar"), FVector(356, -460, 216), FVector(64, 54, 40), 60, Ex, [this] { return !G.in_room && PaintingShown(2); });
	// where a soul can be: gramophone, its box, mirror, both pictures, armour, shelf, Femme's purse, restroom mirror
	static const struct { FVector At, E; float Y; } S[SPOT_COUNT] = { {{-283,-100,200},{48,48,48},70}, {{-283,-100,55},{56,48,56},77}, {{-8,120,230},{48,32,48},-90}, {{-260,168,216},{48,64,56},-90}, {{347,138,164},{48,44,52},-90}, {{274,-399,190},{48,48,48},50}, {{0,-400,210},{40,40,40},90}, {{250,-180,100},{36,36,36},60}, {{-1500,-623,-425},{24,32,32},30} };
	for (int32 I = 0; I < SPOT_COUNT; ++I) Add(TEXT("CS_Search_InteractSoul"), S[I].At, S[I].E, S[I].Y, Ex, [I] { return !G.in_room && G.spot_soul[I] >= 0 && (G.searches > 0 || souls[G.spot_soul[I]].cat == SOUL_SPECIAL); }, I);
	static const FVector R[RABBIT_SPOTS] = { {-135,-128,146}, {-298,-136,45}, {-250,-245,26}, {120,-215,26}, {469,-449,132}, {-1456,-508,-535}, {348,-418,103}, {-727,-446,103} };
	for (FPoint& P : Points) if (P.Script == TEXT("CS_Search_FamRoomDoor") || P.Script == TEXT("CS_Search_FamRoomExit")) P.Front = P.Yaw; else if (P.Script == TEXT("CS_Search_Tips")) P.Front = P.Yaw + 50;
	for (int32 I = 0; I < RABBIT_SPOTS; ++I) Add(TEXT("CS_Search_Rabbit"), R[I], I == 5 ? FVector(30, 30, 85) : I >= 1 && I <= 3 ? FVector(55, 55, 100) : FVector(30), I == 5 ? 30 : 0, Ex, [I] { return G.rabbit[I] >= -1 && G.in_room == (I == RB_CHAIR); }, -1, I);
}
/** The nearest thing under the middle of the view. */
int32 UDGDirector::Aimed() const
{
	// DT_TargetPreset_Interact: a ball of 5 cm swept 100 cm from 80 above the body's middle; some things only answer from the front (bInteractOnlyFromFront + yaw)
	const FVector E = Walker->GetActorLocation() + FVector(0, 0, 80), V = Walker->Aim().Vector(); float Best = 100; int32 B = -1;
	for (int32 I = 0; I < Points.Num(); ++I)
	{
		const FPoint& P = Points[I]; if (!P.On()) continue; if (P.Front < 999 && FVector::DotProduct(FRotator(0, P.Front, 0).Vector(), FVector(E.X - P.At.X, E.Y - P.At.Y, 0)) <= 0) continue; const FRotator R(0, P.Yaw, 0); const FVector Ex = P.Ext + FVector(5); const FVector O = R.UnrotateVector(E - P.At), F = R.UnrotateVector(V);
		float T0 = 0, T1 = Best; bool b = true; for (int32 K = 0; K < 3 && b; ++K) { if (FMath::Abs(F[K]) < 1e-4) { b = FMath::Abs(O[K]) <= Ex[K]; continue; } float A = (-Ex[K] - O[K]) / F[K], C = (Ex[K] - O[K]) / F[K]; if (A > C) Swap(A, C); T0 = FMath::Max(T0, A); T1 = FMath::Min(T1, C); b = T0 <= T1; }
		if (b && T0 < Best) { Best = T0 + (P.Script.Contains(TEXT("Painting")) ? 5 : 0); B = I; }
	}
	return B;
}
void UDGDirector::Examine(int32 I) { if (!Points.IsValidIndex(I) || !bControl) return; bControl = false; Asked = I; }

// ---------------------------------------------------------------- beginning and end
void UDGDirector::WalkerMake()
{
	if (APlayerController* PC = GetGameInstance()->GetFirstLocalPlayerController(); PC && PC->GetPawn()) PC->GetPawn()->SetActorEnableCollision(false);
	if (!IsValid(Walker)) { FActorSpawnParameters P; P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn; Walker = GetWorld()->SpawnActor<ADGWalker>(FVector(0, 0, 95), FRotator::ZeroRotator, P); Walker->D = this; }
	if (!SearchHud || !SearchHud->IsInViewport()) SearchHud = UI()->Open(TEXT("WB_SearchMode"), 0); Mode = EMode::Search; DGCrumb(TEXT("scene: on foot")); FDGAssets::Tidy(); MoveCam(FVector::ZeroVector, FRotator::ZeroRotator, 0);
}
void UDGDirector::SearchSetup(bool bWin, bool bEvent, bool bAgain)
{
	UDGUI* U = UI(); U->SE(TEXT("SwitchPhase")); GlassesClear(); TrayHide(); Drop(Hands); PropsClear(); U->Board()->SetActorHiddenInGame(true); Femme()->SetActorHiddenInGame(true); if (Hud0) { U->Close(Hud0); Hud0 = nullptr; } bControl = false; Asked = -1; bKeysHidden = bFragmentHidden = false; bDrunk = !bEvent; DrunkAt = FIntPoint(-1, -1);
	WalkerMake(); Walker->bLow = !bWin && !bEvent; if (!bWin || bEvent) { Walker->Lamp->SetIntensity(1); Walker->Lamp->SetAttenuationRadius(900); Walker->Lamp->SetLightFalloffExponent(2.2f); } /* the restroom after a loss and the opening stay as they were */ if (FParse::Param(FCommandLine::Get(), TEXT("DGTrace"))) { TArray<FOverlapResult> Ov; GetWorld()->OverlapMultiByChannel(Ov, FVector(0, 10, 95), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(34, 90)); for (auto& X : Ov) UE_LOG(LogTemp, Display, TEXT("DG: in the way: %s at %s"), *GetNameSafe(X.GetActor()), X.GetActor() ? *X.GetActor()->GetActorLocation().ToCompactString() : TEXT("")); } Walker->Put(FVector(0, 0, 95), true, FRotator(0, -90, 0), true); if (bEvent) { Layer(bWin ? TEXT("Win") : TEXT("Lose"), true); bStand = true; return; }
	if (!bAgain) { if (bWin) level_won(); else --G.lives; SnapPrev = SnapSearch; search_begin(bWin); G.in_room = false; G.where = 1; Snap(SnapSearch); SaveRun(); }
	// BP_Player_Search runs CS_Search_StartFromWin the moment it appears, while it is still dark; our Search() only comes to it once the script before it has
	// said its last line, and until then one walked about with the blur of the match (issue #12). A retry loads the level anew, without any blur.
	if (bAgain) { Fstop.Set(0); DofK.Set(0); } else if (bWin) DofK.To(0, .1f);
	SearchMusic(bWin || bEvent); Layer(bWin ? TEXT("Win") : TEXT("Lose"), true); MakePoints(); bSearchReady = true; bStand = true; // BP_Player_Search loads LV_Sandbox_SearchMode_Fam after a win, after a loss and in the opening alike
	UE_LOG(LogTemp, Display, TEXT("DG: search after a %s: %d souls can be taken, %d coins, lives %d, level %d (%d wins), keys %d"), bWin ? TEXT("win") : TEXT("loss"), G.searches, G.coins, G.lives, G.level, G.level_wins, G.keys);
	for (int32 I = 0; I < SPOT_COUNT; ++I) if (G.spot_soul[I] >= 0) UE_LOG(LogTemp, Display, TEXT("DG:   %s at %s"), ANSI_TO_TCHAR(soul_ids[G.spot_soul[I]]), ANSI_TO_TCHAR(spot_name[I]));
}
void UDGDirector::SearchClear()
{
	if (Shared) Shared->Show(TEXT("WB_ApproachMessage"), false); NearDoor = 0; NearText.Reset(); bFrontDoor = false;
	for (auto& C : Glow) if (C.IsValid()) C->SetOverlayMaterial(nullptr);
	bControl = false; bSearchReady = false; Asked = -1; Points.Reset(); if (SearchHud) UI()->Close(SearchHud); SearchHud = nullptr; if (IsValid(Walker)) Walker->Destroy(); Walker = nullptr;
	for (auto& KV : Marks) if (IsValid(KV.Value)) KV.Value->Destroy(); Marks.Reset(); for (auto& KV : Auras) if (IsValid(KV.Value)) KV.Value->Destroy(); Auras.Reset(); bStand = false; Drop(Prompt); Drop(Panel); Drop(Guide); if (IsValid(Soul)) Soul->Destroy(); Soul = nullptr; if (bRunning) UI()->Mouse();
}
/** The candle flames all over the bar. */
void UDGDirector::Candles()
{
	// BP_LPCandle: the three blue flames in the restroom are the lives that are left, with their lights on only during a search
	auto Lives = [this]
	{
		static const int32 Line[3] = { 3, 1, 2 }; static const FVector L[3] = { { -1292.7, -682.7, -416.5 }, { -1308.2, -707.2, -415.5 }, { -1300.5, -694.8, -412.1 } }; const int32 Now1 = FMath::Clamp((int32)G.lives, 0, 3) + (Mode == EMode::Search ? 10 : 0) + LifeKeep * 100; if (Now1 == LifeShown) return; LifeShown = Now1;
		for (int32 I = 0; I < 3; ++I) if (Flames.IsValidIndex(9 + I) && IsValid(Flames[9 + I])) Flames[9 + I]->SetActorHiddenInGame(Line[I] > G.lives && Line[I] != LifeKeep);
		for (TActorIterator<APointLight> It(GetWorld()); It; ++It) for (int32 I = 0; I < 3; ++I) if (FVector::Dist(It->GetActorLocation(), L[I]) < 3) It->GetLightComponent()->SetVisibility(Mode == EMode::Search && (Line[I] <= G.lives || Line[I] == LifeKeep));
	};
	if (Flames.Num() && IsValid(Flames[0])) { Lives(); return; } Flames.Reset(); LifeShown = -1;
	static const struct { FVector At; float W, H; bool bB; } F[] = { {{67.3f,-129.9f,140.4f},28.0f,28.0f,false}, {{70.5f,-127.1f,132.6f},17.9f,17.9f,false}, {{-100.2f,-150.1f,132.8f},17.9f,17.9f,false}, {{-104.1f,-148.4f,140.6f},28.0f,28.0f,false}, {{305.7f,-126.2f,215.9f},24.1f,24.1f,false}, {{-440.5f,-200.1f,221.6f},37.9f,37.9f,false}, {{-728.2f,-366.1f,222.1f},37.9f,37.9f,false}, {{360.9f,-151.2f,256.4f},43.8f,43.8f,false}, {{536.8f,-371.9f,256.4f},43.8f,43.8f,false}, {{-1292.7f,-682.7f,-413.6f},13.5f,13.8f,true}, {{-1308.2f,-707.2f,-412.6f},13.5f,13.8f,true}, {{-1300.5f,-694.8f,-409.3f},13.5f,13.8f,true} /* on the socket "Effect", 5 cm up the candle */ };
	for (const auto& X : F) { ADGSprite* S = ADGSprite::Make(GetWorld(), X.At, 5); S->bFaceCamera = true; S->Anim(X.bB ? TEXT("PF_FIRE_A_TYPEB_LOOP1") : TEXT("PF_FIRE_A_TYPEA_LOOP"), X.H, true); if (!X.bB) S->Tint(FLinearColor(1.5f, 1.2f, 1.3f)); S->SetActorScale3D(FVector(X.W / X.H, 1, 1)); Flames.Add(S); }
}
void UDGDirector::PropsClear() { for (TActorIterator<ADGFirefly> It(GetWorld()); It; ++It) It->Destroy(); for (auto& KV : Props) if (IsValid(KV.Value)) KV.Value->Destroy(); Props.Reset(); }
/** Tests: put the player somewhere. */
void UDGDirector::Stand(const FVector& P, const FRotator& R) { if (IsValid(Walker)) Walker->Put(P, true, R, true); }
/** The object a soul hides in glows blue at its edge, the one looked at pink (BP_InteractObjectReward: HintOutlineMaterial, Outline Material). */
void UDGDirector::Outlines()
{
	static const struct { const TCHAR* Mesh; FVector At; int32 Spot; const TCHAR* Script; } O[] = {
		{TEXT("SM_Gramophone01"),{-289,-142,152},0,nullptr}, {TEXT("SM_Chest1_A"),{-298,-136,0},1,nullptr}, {TEXT("SM_OvalMirrorFrame01"),{-8,123,259},2,nullptr}, {TEXT("SM_Picture08"),{-262,119,223},3,nullptr},
		{TEXT("SM_Picture01"),{348,120,189},4,nullptr}, {TEXT("SM_GothicKnight01"),{251,-416,0},5,nullptr}, {TEXT("SM_CenterBottle01"),{0,-420,156},6,nullptr}, {TEXT("StaticMesh"),{310,-150,140},-1,TEXT("CS_Search_Tips")}, {TEXT("SM_Mirror01"),{-1485,-615,-427},8,nullptr},
		{TEXT("SM_Door02"),{-446,23,0},-1,TEXT("CS_Search_DoorToToilet")}, {TEXT("SM_Door02"),{-1357,-504,-558},-1,TEXT("CS_Search_DoorToBar")}, {TEXT("SM_Picture05"),{340,-488,218},-1,TEXT("CS_Search_Painting_Bar")},
		{TEXT("SM_Picture05"),{-1298,-605,-412},-1,TEXT("CS_Search_Painting_Toilet")}, {TEXT("SM_Picture05"),{-791,-441,190},-1,TEXT("CS_Search_Painting_FamRoom")} };
	if (Glow.Num() != UE_ARRAY_COUNT(O) || !Glow[0].IsValid())
	{
		Glow.Reset(); for (const auto& X : O)
		{
			UStaticMeshComponent* B = nullptr; float Bd = 12;
			for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It) { UStaticMeshComponent* C = It->GetStaticMeshComponent(); const float Dd = FVector::Dist(C->GetComponentLocation(), X.At); if (Dd < Bd && C->GetStaticMesh() && C->GetStaticMesh()->GetName() == X.Mesh) { Bd = Dd; B = C; } }
			if (!B) UE_LOG(LogTemp, Warning, TEXT("DG: nothing to outline for %s"), X.Mesh); Glow.Add(B);
		}
	}
	// a painting that has not been earned yet is only a black canvas (HiddenPaintingSourceMaterials -> MI_SPECIALART_Blank)
	static const struct { FVector At; int32 Before; const TCHAR* Art; } Pa[] = { {{340,-488,218},2,TEXT("MI_SPECIALART_020")}, {{-1299,-605,-412},1,TEXT("MI_SPECIALART_010")} };
	for (int32 K = 0; K < 2; ++K)
	{
		if (const int32 Now_ = PaintingShown(Pa[K].Before) ? 1 : 0; Canvas[K] == Now_ && CanvasWorld == GetWorld()) continue; else Canvas[K] = Now_;
		UMaterialInterface* Bl = Cast<UMaterialInterface>(FDGData::Asset(TEXT("/Game/DG/Materials/Bar/MI_SPECIALART_Blank"))); UMaterialInterface* Art = Cast<UMaterialInterface>(FDGData::Asset(FString(TEXT("/Game/DG/Materials/Bar/")) + Pa[K].Art));
		if (Bl && Art) for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
		{
			UStaticMeshComponent* C = It->GetStaticMeshComponent(); if (!C->GetStaticMesh() || FVector::Dist(C->GetComponentLocation(), Pa[K].At) > 12 || !C->GetMaterial(0)) continue;
			const FString Is = C->GetMaterial(0)->GetName(); const bool bPlane = C->GetStaticMesh()->GetName() == TEXT("Plane");
			if (!Canvas[K] && (Is == Pa[K].Art || (K == 0 && Is == TEXT("MI_Picture02")))) C->SetMaterial(0, Bl); else if (Canvas[K] && Is == TEXT("MI_SPECIALART_Blank")) C->SetMaterial(0, bPlane ? Art : nullptr);
		}
	}
	CanvasWorld = GetWorld();
	UMaterialInterface* Hint = Cast<UMaterialInterface>(FDGData::Asset(TEXT("/Game/DG/Materials/MI_SoulHint"))); UMaterialInterface* LookM = Cast<UMaterialInterface>(FDGData::Asset(TEXT("/Game/DG/Materials/MI_SoulFocus")));
	// the tips and the restroom door shine grey, with no soul behind them (bShowHintOutlineWithoutAura)
	UMaterialInterface* HintG = Cast<UMaterialInterface>(FDGData::Asset(TEXT("/Game/DG/Materials/MI_SoulHintGray"))); UMaterialInterface* LookG = Cast<UMaterialInterface>(FDGData::Asset(TEXT("/Game/DG/Materials/MI_SoulFocusGray")));
	const bool bOn = Mode == EMode::Search && IsValid(Walker) && !IsValid(Soul);
	for (int32 K = 0; K < Glow.Num(); ++K) if (UStaticMeshComponent* C = Glow[K].Get())
	{
		UMaterialInterface* M = nullptr;
		if (bOn) for (int32 I = 0; I < Points.Num(); ++I) if (Points[I].Rabbit < 0 && (O[K].Spot >= 0 ? Points[I].Spot == O[K].Spot : Points[I].Script == O[K].Script) && Points[I].On()) { const bool bGray = O[K].Script && (FCString::Strcmp(O[K].Script, TEXT("CS_Search_Tips")) == 0 || FCString::Strcmp(O[K].Script, TEXT("CS_Search_DoorToBar")) == 0); if (I == Walker->At) M = bGray ? LookG : LookM; else if (!M && (O[K].Spot >= 0 || bGray)) M = bGray ? HintG : Hint; }
		// the mirror's own outline is far brighter (MI_OverlayOutline_*_Mirror: Intensity 50)
		if (O[K].Spot == 2 && M) if (UMaterialInterface* Mi = Cast<UMaterialInterface>(FDGData::Asset(M == LookM ? TEXT("/Game/DG/Materials/MI_SoulFocusMirror") : TEXT("/Game/DG/Materials/MI_SoulHintMirror")))) M = Mi;
		if (C->GetOverlayMaterial() != M) C->SetOverlayMaterial(M);
		// the blue flame (NS_AnimeAura_Noise_Hard_Blue) only at the suit of armour; everything else has just its outline
		if (O[K].Spot != SP_ARMOR) continue; TObjectPtr<ADGAura>* Au = Auras.Find(O[K].Spot); const bool bAura = M != nullptr;
		if (bAura && !Au) { if (ADGAura* A = ADGAura::Make(C, FVector::ZeroVector)) Auras.Add(O[K].Spot, A); }
		else if (!bAura && Au) { if (IsValid(*Au)) (*Au)->Stop(); Auras.Remove(O[K].Spot); }
	}
}
/** Keeps what stands around in step with the state: keys on the counter, Femme, hints where a soul waits, bunnies, the prompt. */
void UDGDirector::SearchTick()
{
	auto Mark = [this](const FString& K, bool bOn, const FVector& At, TFunction<void(ADGSprite*)> Make) { TObjectPtr<ADGSprite>* S = Marks.Find(K); if (bOn && !S) { ADGSprite* X = ADGSprite::Make(GetWorld(), At, 20); X->bFaceCamera = true; Make(X); Marks.Add(K, X); } else if (!bOn && S) { if (IsValid(*S)) (*S)->Fade(0, K == TEXT("Silver") || K == TEXT("Gold") || K == TEXT("Fragment") ? KeyFade : .2f, true); Marks.Remove(K); } };
	// the keys stay on their stands on the counter in the bar and through the matches alike (only scripts hide them)
	{ const bool bK = (Mode == EMode::Search && Points.Num()) || Mode == EMode::Match;
	Mark(TEXT("Silver"), bK && !bKeysHidden && (G.keys & K_SILVER), FVector(-91.5f, -128.6f, 156.5f), [](ADGSprite* S) { S->Tilt = -18; S->Picture(TEXT("/Game/Bacchus/Art/Prop/Key/T_KEY_I_00_SilverKey"), 37.8f); });
	Mark(TEXT("Gold"), bK && !bKeysHidden && (G.keys & K_GOLD), FVector(-74.5f, -155, 171), [](ADGSprite* S) { S->Tilt = -18; S->Picture(TEXT("/Game/Bacchus/Art/Prop/Key/T_KEY_I_01_GoldKey"), 37.8f); });
	Mark(TEXT("Fragment"), bK && !bKeysHidden && !bFragmentHidden && (G.keys & K_FRAGMENT), FVector(96, -136.4f, 158.3f), [](ADGSprite* S) { S->Tilt = -18; S->Picture(TEXT("/Game/Bacchus/Art/Prop/Key/T_KEY_I_02_GoddessKey"), 37.8f); }); }
	if (!IsValid(Walker)) return;
	Mark(TEXT("Stand"), bStand && !G.fam_in_room && (!IsValid(Fem) || Fem->IsHidden()), FVector(0, -244, 106.8), [](ADGSprite* S) { S->Picture(fam_table_level() == 4 ? TEXT("/Game/Bacchus/Art/Character/Fam/Texture/T_FAM_STAND/T_FAM_STAND2_I_TYPEA") : TEXT("/Game/Bacchus/Art/Character/Fam/Texture/T_FAM_STAND/T_FAM_STAND1_I_TYPEA"), 215.6);
		static const bool bSolid = DG_PHONE || FParse::Param(FCommandLine::Get(), TEXT("DGSolid")); if (bSolid) S->Solid(); });
	if (Mode != EMode::Search) return;
	static const bool bTrace = FParse::Param(FCommandLine::Get(), TEXT("DGTrace")); if (bTrace && FMath::Fmod(Now, 2.) < .02) { FHitResult Hd; FCollisionQueryParams Qd; Qd.AddIgnoredActor(Walker); const FVector Lw = Walker->GetActorLocation(); const bool bHit = GetWorld()->LineTraceSingleByChannel(Hd, Lw, Lw - FVector(0, 0, 500), ECC_Pawn, Qd);
		UE_LOG(LogTemp, Display, TEXT("DG: at %s looking %s, control %d, fade %.2f, moving %d, below %s (%s)"), *Lw.ToCompactString(), *Walker->Aim().ToCompactString(), bControl, Fade.A, (int32)Walker->GetCharacterMovement()->MovementMode.GetValue(), bHit ? *GetNameSafe(Hd.GetActor()) : TEXT("nothing"), bHit && Hd.GetComponent() && Cast<UStaticMeshComponent>(Hd.GetComponent()) ? *GetNameSafe(Cast<UStaticMeshComponent>(Hd.GetComponent())->GetStaticMesh()) : TEXT("")); }
	if (Points.Num())
	{
		for (int32 I = 0; I < Points.Num(); ++I)
		{
			const FPoint& P = Points[I]; const bool bOn = P.On();
			if (P.Rabbit >= 0) Mark(FString::Printf(TEXT("Rabbit%d"), P.Rabbit), bOn, P.At, [](ADGSprite* S) { S->bFaceCamera = S->bFaceFully = true; S->Picture(TEXT("/Game/Bacchus/Art/Prop/Skill/Texture/GUI_Item_340pxSQ_StuffedAnimal"), 49.5f); /* 340 pixels at 6.8687 a unit */ });
		}
	}
	// prompt
	const int32 Was = Walker->At; const bool bW = Walking(); Walker->At = bW ? Aimed() : -1; if (!Prompt) { Prompt = Overlay(TEXT("WB_InteractInputButton"), 6); Prompt->Show(TEXT("Overlay_31"), false); }
	if (Walker->At != Was)
	{
		// BCS_InteractObject: only the three keys grow while they are looked at, to 1.15 in a tenth of a second (FocusScaleSpots, FocusScale, FocusScaleSeconds)
		for (const TCHAR* K : { TEXT("Silver"), TEXT("Gold"), TEXT("Fragment") }) if (TObjectPtr<ADGSprite>* S = Marks.Find(K); S && IsValid(*S))
		{
			const bool b = Points.IsValidIndex(Walker->At) && Points[Walker->At].Script.EndsWith(K); (*S)->ScaleTo(b ? 1.15f : 1.f, .1f);
		}
		if (Walker->At >= 0) { FString K = Points[Walker->At].Prompt; if (K == TEXT("SYS_BAR_FEMME") && G.fam_in_room) K = TEXT("SYS_BAR_NOFEMME"); Prompt->Show(TEXT("Overlay_31"), true); Prompt->SetText(TEXT("TextBlock_55"), FDGData::Text(TEXT("UI"), K)); Prompt->RefreshTexts(); Prompt->Play(TEXT("FadeIn")); UI()->SE(TEXT("SearchFocus")); }
		else Prompt->Play(TEXT("FadeOut"));
	}
	// BCS_ApproachMessageActor at the two doors that never open: no button there, only words while you stand at them (box 90 x 90 x 120) and face them (60 degrees), fading in .2 s.
	// The original turns them off when you look away from the middle of the box; right up against a door that middle is beside or behind you, so facing the door itself counts as well.
	{
		auto At = [this, bW](const FVector& Box, const FVector& Door)
		{
			const FVector P = Walker->GetActorLocation(), Q = P - Box; const float Rw = 34, Hh = 90; if (!bW || G.in_room || FMath::Abs(Q.X) >= 90 + Rw || FMath::Abs(Q.Y) >= 90 + Rw || FMath::Abs(Q.Z) >= 120 + Hh) return false;
			const FVector F = FRotator(0, Walker->Aim().Yaw, 0).Vector(); return Q.SizeSquared2D() < 1 || FVector::DotProduct(F, -Q.GetSafeNormal2D()) >= .5f || FVector::DotProduct(F, (Door - P).GetSafeNormal2D()) >= .5f;
		};
		// the front door: "It's locked" once Femme has gone to her room and in the challenge; with the gold key she calls you back, with other words from the third level on; otherwise "there's no leaving now"
		const bool bFrontAt = At(FVector(690, -115, 110), FVector(760, -118, 110)), bAway = G.challenge || G.fam_in_room, bFront = bFrontAt && !bAway && (G.keys & K_GOLD);
		const FString Key = At(FVector(-395, 22, 110), FVector(-498, -7, 110)) ? TEXT("SYS_BAR_TOILET_DOOR") : bFrontAt && !bFront ? (bAway ? TEXT("SYS_BAR_FAMROOM_DOOR") : TEXT("SYS_BAR_DOOR")) : TEXT("");
		if (!Key.IsEmpty() || NearDoor > 0)
		{
			Line(); if (UDGScreen* S = Shared ? Shared->W<UDGScreen>(TEXT("WB_ApproachMessage")) : nullptr)
			{
				if (!Key.IsEmpty() && Key != NearText) S->SetText(TEXT("TextBlock_Message"), FDGData::Text(TEXT("UI"), Key));
				NearDoor = FMath::FInterpConstantTo(NearDoor, Key.IsEmpty() ? 0.f : 1.f, FApp::GetDeltaTime(), 5.f); S->SetRenderOpacity(NearDoor); S->SetVisibility(NearDoor > 0 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
			}
		}
		NearText = Key;
		if (bFront && !bFrontDoor) { const FString K = G.level >= 3 ? TEXT("BAR_F_NEXTBATTLE_PHASE020_000") : TEXT("BAR_F_NEXTBATTLE_PHASE000_100"); if (UDGDialogue* X = Line()) { Hush(); Speak(K); X->Say(FDGData::Text(TEXT("Bar_Femme"), K), 3600); } }
		else if (!bFront && bFrontDoor && bW) Hush();
		bFrontDoor = bFront;
	}
	Outlines();
	if (Guide && bGuideMove && Walker->bMoved) Drop(Guide);
}

// ---------------------------------------------------------------- the search itself
FDGCo UDGDirector::Search(bool bWin, bool bResume)
{
	UDGUI* U = UI(); U->LockInput(false); ComicClose(); bComicSkip = true; bResumed = bResume;
	if (bResume) { Dark.To(0, 0); DarkAdd.Set(0); Drop(Film); Drop(Ending); for (auto& KV : Extra) Drop(KV.Value); Extra.Reset(); Fade.C = FLinearColor::Black; Fade.To(1, 0); SearchSetup(bWin, false, true); Snap(SnapSearch); if (G.in_room) Walker->Put(FVector(-320, -355, 95), true, FRotator(0, 180, 0), true); G.retry = false; }
	else if (!bSearchReady) SearchSetup(bWin, false, false);
	if (bWin) co_await Run(bResume ? TEXT("CS_Search_Continue") : TEXT("CS_Search_StartFromWin")); else co_await Run(TEXT("CS_Search_StartFromLose"));
	if (bResume && Next == ENext::None) Fade.To(0, .5f);
	if (Next == ENext::None) co_await SearchLoop();
	Drop(Prompt); Drop(Panel); if (IsValid(Soul)) Soul->Destroy(); Soul = nullptr; bControl = false;
}
FDGCo UDGDirector::SearchLoop()
{
	for (;;)
	{
		bControl = true; Asked = -1; const double T0 = Now;
		co_await Until([this, T0]
		{
			if (bAuto && Now > T0 + 1 && bControl)
			{
				// test runs: every soul and bunny first, then on with it
				static const bool bTour = FParse::Param(FCommandLine::Get(), TEXT("DGTour")); static TSet<FString> Been; int32 B = -1;
				if (bTour) for (int32 I = 0; I < Points.Num() && B < 0; ++I) { const FPoint& X = Points[I]; const FString K = X.Script + X.At.ToCompactString(); if (X.On() && X.Spot < 0 && X.Rabbit < 0 && !Been.Contains(K) && X.Script != TEXT("CS_Serach_ConfirmFinishSearch") && X.Script != TEXT("CS_Search_FamRoomExit") && X.Script != TEXT("CS_Search_DoorToBar") && X.Script != TEXT("CS_Search_FamTalk_Normal")) { Been.Add(K); B = I; if (X.Script == TEXT("CS_Search_FamRoomDoor") && FParse::Param(FCommandLine::Get(), TEXT("DGRoom"))) G.fam_in_room = true; UE_LOG(LogTemp, Display, TEXT("DG: tour %s"), *K); } }
				for (int32 I = 0; I < Points.Num() && B < 0; ++I) if (Points[I].On() && ((Points[I].Spot >= 0 && G.coins >= soul_cost(G.spot_soul[Points[I].Spot])) || Points[I].Rabbit >= 0)) B = I;
				if (B < 0) for (int32 I = 0; I < Points.Num(); ++I) if (Points[I].On() && (Points[I].Script == TEXT("CS_Serach_ConfirmFinishSearch") || Points[I].Script == TEXT("CS_Search_FamRoomExit") || (!G.search_win && Points[I].Script == TEXT("CS_Search_DoorToBar")))) B = I;
				if (B >= 0 && G.fam_in_room && !G.in_room && Points[B].Script == TEXT("CS_Serach_ConfirmFinishSearch")) for (int32 I = 0; I < Points.Num(); ++I) if (Points[I].Script == TEXT("CS_Search_FamRoomDoor")) B = I;
				if (B >= 0) Examine(B);
			}
			return Asked >= 0 || Next != ENext::None;
		});
		bControl = false; if (Next != ENext::None) co_return; const int32 I = Asked; Asked = -1; if (!Points.IsValidIndex(I)) continue;
		const FPoint P = Points[I]; UI()->SE(TEXT("CheckButton"));
		if (P.Spot >= 0) co_await TakeSoul(P.Spot);
		else if (P.Rabbit >= 0)
		{
			AtRabbit = P.Rabbit; NoteNow = G.rabbit[AtRabbit]; bNoteNew = NoteNow >= 0; G.rabbit[AtRabbit] = -2; ++G.rabbits_met; if (bNoteNew) G.memos |= 1 << NoteNow; co_await Run(P.Script); SaveRun(); AtRabbit = -1;
		}
		else { co_await Run(P.Script); if (Next != ENext::None) co_return; SaveRun(); }
		Hush(); if (Next != ENext::None) co_return;
	}
}
FDGCo UDGDirector::TakeSoul(int32 Sp)
{
	UDGUI* U = UI(); const int32 S = G.spot_soul[Sp]; if (S < 0) co_return; AtSpot = Sp; AtSoul = S; Result = 1;
	FRotator A = Walker->Aim(); // 150 in front, or closer and as much smaller when something is in the way
	const FVector Fw = A.Vector(), Ey = Walker->Eye(); float Ds = 150; FCollisionQueryParams Qp; Qp.AddIgnoredActor(Walker);
	for (int32 X = -1; X <= 1; ++X) for (int32 Z = -1; Z <= 2; ++Z) { FHitResult Hr; const FVector Sd = FRotator(0, A.Yaw + 90, 0).Vector() * X * 28 + FVector(0, 0, Z * 28); if (GetWorld()->LineTraceSingleByChannel(Hr, Ey, Ey + Fw * 150 + Sd, ECC_Visibility, Qp)) Ds = FMath::Min(Ds, FMath::Max(30.f, 150 * Hr.Time - 6)); }
	Soul = ADGSprite::Make(GetWorld(), Ey + Fw * Ds + FVector(0, 0, (Sp == 6 ? 15 - 18.06f : 15) * Ds / 150), 30); Soul->bFaceCamera = Soul->bFaceFully = true; Soul->Anim(Ghost(S, false), 150 * (Sp == 1 || Sp == 6 ? .5f : 1) * Ds / 150, true); Soul->Opacity = 0; Soul->Fade(1, .4f); // Effect Scale .1, or .05 at the box and the shelf
	U->SE(TEXT("Soul_Interact"));
	co_await Run(TEXT("CS_Search_InteractSoul"));
	if (Result == 2)
	{
		for (int32 C = 0; C < 10; ++C) OldCard[C] = card_known(C); const int32 Cost = soul_cost(S); const bool bOk = soul_acquire(S, Sp);
		UE_LOG(LogTemp, Display, TEXT("DG: swallowed %s for %d coins: %s (%d more, %d coins left)"), SoulText(S), Cost, bOk ? TEXT("ok") : TEXT("refused"), G.searches, G.coins);
		if (bOk)
		{
			if (Cost > 0) U->SE(TEXT("LoseCoins")); if (SearchHud) if (UDGCoin* C = SearchHud->W<UDGCoin>(TEXT("WB_Coin"))) C->Set(G.coins, true); SaveRun(); if (TObjectPtr<ADGSprite>* M = Marks.Find(FString::Printf(TEXT("Soul%d"), Sp))) { if (IsValid(*M)) (*M)->Destroy(); Marks.Remove(FString::Printf(TEXT("Soul%d"), Sp)); }
			// not in the original: the swallowing can be skipped
			SoulSkip = Overlay(TEXT("WB_Common_SkipButton"), 61); SoulSkip->SetPositionInViewport(FVector2D(-190, -170), false); SoulSkip->SetAlignmentInViewport(FVector2D(1, 1)); SoulSkip->SetAnchorsInViewport(FAnchors(1, 1)); SoulSkip->SetText(TEXT("LabelText"), FDGData::Text(TEXT("UI"), TEXT("SYS_05BTN_EVT_000")));
			if (UDGButton* B = SoulSkip->Btn(TEXT("SkipButton"))) B->OnPress = [this] { if (bSkip) return; bSkip = true; VoiceStop(); for (auto& C : Effects) if (C.IsValid()) C->FadeOut(.15f, 0); Effects.Reset(); if (SoulSkip) SoulSkip->SetVisibility(ESlateVisibility::Collapsed); };
			Effects.Reset(); co_await Run(souls[S].key ? (souls[S].key == K_GOLD ? TEXT("CS_Search_GetKey_Gold") : TEXT("CS_Search_GetKey_Silver")) : TEXT("CS_Search_AcquireSoul")); SoulSkipEnd(); SaveRun();
		}
		else U->SE(TEXT("Error"));
	}
	else U->SE(TEXT("CancelSelected"));
	Drop(Panel); Hush(); if (SearchHud) DGCoinPanel(SearchHud, false); if (IsValid(Soul)) Soul->Fade(0, .6f, true); Soul = nullptr; { TObjectPtr<UAudioComponent> X; if (Sounds.RemoveAndCopyValue(TEXT("SoulLoop"), X) && IsValid(X)) X->FadeOut(1, 0); } AtSpot = AtSoul = -1; if (Next == ENext::None) Drop(Hands);
}
/** What swallowing the soul did: the cards if it changed any (the first of them chosen), else your values and the souls of this search. */
void UDGDirector::SoulSkipEnd()
{
	if (SoulSkip) Drop(SoulSkip); if (!bSkip) return; bSkip = false;
	Drop(Film); bFilmDone = true; Drop(Hands); Fade.To(0, .25f); White.To(0, .25f); MoveCam(FVector::ZeroVector, FRotator::ZeroRotator, 0); if (IsValid(Soul)) Soul->Fade(0, .2f, true); Soul = nullptr; bWantNext = false;
}
FDGCo UDGDirector::SoulResult()
{
	SoulSkipEnd();
	UDGUI* U = UI(); if (AtSoul < 0) co_return; int32 First = 0; for (int32 C = 9; C >= 0; --C) if (card_known(C) > OldCard[C]) First = C + 1;
	TWeakObjectPtr<UDGScreen> S = U->Open(First ? TEXT("WB_SoulTrickResult") : TEXT("WB_SoulResult"), 46); if (!S.IsValid()) co_return;
	if (UDGTrickList* L = Cast<UDGTrickList>(S.Get())) L->First = First;
	TSharedRef<bool> R = MakeShared<bool>(false); S->OnClick(TEXT("OkButton"), [R] { *R = true; }); if (UDGButton* B = S->FirstFocus()) S->Focus(B, true);
	const double T0 = Now; co_await Until([this, R, S, T0] { return *R || !S.IsValid() || (bAuto && Now > T0 + .5); }); if (S.IsValid()) U->Close(S.Get());
}

// ---------------------------------------------------------------- commands of the search scripts
UDGDirector::FVal UDGDirector::SearchValue(const FString& I, const TArray<FString>& P, bool& bKnown)
{
	bKnown = true; auto N = [](double X) { return FVal{ X }; };
	if (I == TEXT("HasEscapeSpecialSoul")) { int32 K = 0; for (int32 S = 0; S < SOUL_COUNT; ++S) if (FCStringAnsi::Strstr(soul_ids[S], "UNIQUE_ICE") && G.soul_n[S]) ++K; return N(K >= 3); }
	if (I == TEXT("SoulEnduresRecall")) return N((G.keys & K_FRAGMENT) != 0);
	if (I == TEXT("CanResumeSearch")) return N(1);
	if (I == TEXT("SearchResumed")) return N(bResumed);
	if (I == TEXT("LoseSearch")) return N(!G.search_win);
	if (I == TEXT("RabbitHasMemo")) return N(bNoteNew);
	if (I == TEXT("TripDeath")) return N(!bAuto && !G.search_win && G.last_p_alc - G.p_max >= 10 && frand() < (G.endings >> 5 & 1 ? .05f : .5f));
	bKnown = false; return FVal();
}
static FVector TagAt(const FString& T, FRotator& R)
{
	R = FRotator(0, -90, 0);
	if (T == TEXT("Lose")) { R = FRotator(0, -30, 0); return FVector(-1411, -633, -462); }
	if (T == TEXT("OP_EnterBar")) { R.Yaw = -160; return FVector(539.6, 17.7, 95); }
	if (T == TEXT("OP_DoorInSide")) { R.Yaw = 150; return FVector(609.7, -66.3, 234); }
	if (T == TEXT("OP_DoorOutSide")) { R.Yaw = 150; return FVector(808.9, -181.3, 144); }
	return FVector(0, 0, 95);
}
bool UDGDirector::SearchDo(const FDGCmd& O, FDGArgsP A)
{
	const FString& C = O.C; UDGUI* U = UI(); const bool bS = Mode == EMode::Search;
	if (C == TEXT("StartSearchMode")) { bNextWin = O.B(0, TEXT("Win"), true); const bool bE = O.B(1, TEXT("EventScene")); SearchSetup(bNextWin, bE, false); if (!bE) Next = ENext::Search; return true; }
	if (C == TEXT("EnablePlayerControl") || C == TEXT("DisablePlayerControl")) { bControl = C[0] == 'E'; return true; }
	if (C == TEXT("ResumeSearchMode")) return true;
	if (bS && C == TEXT("ShowMainGameHud")) { if (bOpening) { Hud(true); for (const TCHAR* N : { TEXT("RoundTurnCount"), TEXT("CurrentFamRule") }) Hud0->Show(N, false); } return true; } // the opening walk only has the menu button
	if (C == TEXT("WarpPlayer")) { FRotator R; const FVector P = TagAt(O.S(0, TEXT("Tag")), R); if (IsValid(Walker)) Walker->Put(P, true, R, true); return true; }
	if (C == TEXT("SetPlayerLocation")) { if (IsValid(Walker)) Walker->Put(O.V(0, TEXT("Location")), true, FRotator::ZeroRotator, false); return true; }
	if (C == TEXT("SetPlayerRotation")) { if (IsValid(Walker)) Walker->Put(FVector(0), false, O.R(0, TEXT("Rotation")), true); return true; }
	if (C == TEXT("ShowSearchFam")) { Femme()->SetActorHiddenInGame(false); if (TObjectPtr<ADGSprite>* S = Marks.Find(TEXT("Stand"))) { if (IsValid(*S)) (*S)->Destroy(); Marks.Remove(TEXT("Stand")); } return true; }
	if (C == TEXT("HideSearchFam")) { if (bS) Femme()->SetActorHiddenInGame(true); return true; }
	if ((C == TEXT("ShowSubLevel") || C == TEXT("HideSubLevel")) && O.S(0, TEXT("Level")).EndsWith(TEXT("SearchMode_Fam"))) { bStand = C[0] == 'S'; if (bS && !bStand) if (TObjectPtr<ADGSprite>* S = Marks.Find(TEXT("Stand"))) { if (IsValid(*S)) (*S)->Destroy(); Marks.Remove(TEXT("Stand")); } return true; }
	if (C == TEXT("SetGoddessFragmentDisplayHidden")) { bFragmentHidden = O.B(0, TEXT("Hidden"), true); return true; }
	if (C == TEXT("SetKeyItemDisplayHidden")) { bKeysHidden = O.B(0, TEXT("bHidden"), true); KeyFade = O.F(1, TEXT("FadeSeconds"), 0); return true; }
	if (C == TEXT("UseBarDrink")) { G.bar_drink_used = true; G.bar_drink_pending = true; return true; }
	if (C == TEXT("MarkPaintingSeen")) { const FString P = O.S(0, TEXT("ID")); G.paintings |= P.StartsWith(TEXT("Fam")) ? 1 : P.StartsWith(TEXT("Toilet")) ? 2 : 4; SaveRun(); return true; }
	if (C == TEXT("RecordOneNight")) { ++G.one_nights; G.morning_talk = true; return true; }
	if (C == TEXT("ShowInputGuide")) { Drop(Guide); Guide = Overlay(TEXT("WB_InteractInputButton"), 6); Guide->Show(TEXT("Overlay_31"), true); Guide->SetText(TEXT("TextBlock_55"), O.T(1, TEXT("Text"))); if (UDGGlyph* Gl = Guide->W<UDGGlyph>(TEXT("KeyGlyph"))) { Gl->Action = 4; Gl->Refresh(); } Guide->Play(TEXT("FadeIn")); bGuideMove = O.B(-1, TEXT("HideOnMove")); if (IsValid(Walker)) Walker->bMoved = false; return true; }
	if (C == TEXT("HideInputGuide")) { Drop(Guide); return true; }
	if (C == TEXT("AddCoin") && bS) { add_coins(O.F(0, TEXT("Amount"), 0)); if (SearchHud) if (UDGCoin* W = SearchHud->W<UDGCoin>(TEXT("WB_Coin"))) W->Set(G.coins, true); U->SE(TEXT("GainCoins")); return true; }
	if (C == TEXT("HideCoin") && bS) { if (SearchHud) DGCoinPanel(SearchHud, false); return true; }
	if (C == TEXT("ShowLevelRoundBanner"))
	{
		TObjectPtr<UDGScreen>& S = Extra.FindOrAdd(TEXT("Banner")); Drop(S); S = Overlay(TEXT("WB_SearchLevelRoundBanner"), 30); S->SetText(TEXT("TextBlock_Level"), FText::Format(FDGData::Text(TEXT("UI"), TEXT("SYS_05BTN_TURN_000")), G.level)); S->SetText(TEXT("TextBlock_Round"), FText::Format(FDGData::Text(TEXT("UI"), TEXT("SYS_05BTN_TURN_010")), G.round)); S->Play(TEXT("In"));
		Spawn([](UDGDirector* D, TWeakObjectPtr<UDGScreen> W) -> FDGCo { co_await D->Wait(2.5f); if (W.IsValid()) W->Play(TEXT("Out")); co_await D->Wait(1); if (TObjectPtr<UDGScreen>* X = D->Extra.Find(TEXT("Banner"))) if (*X == W.Get()) { D->Drop(*X); D->Extra.Remove(TEXT("Banner")); } }(this, S), TEXT("banner")); return true;
	}
	if (C == TEXT("CallFunction"))
	{
		const FString F = O.S(0, TEXT("Function")); auto Coin = [this](bool b) { if (!SearchHud) return; DGCoinPanel(SearchHud, b); if (b) if (UDGCoin* W = SearchHud->W<UDGCoin>(TEXT("WB_Coin"))) W->Set(G.coins); };
		if (F == TEXT("HideDialogueForSearch")) Drop(Panel);
		else if (F == TEXT("HideSoul")) { if (IsValid(Soul)) Soul->Fade(0, .6f, true); Soul = nullptr; }
		else if (F == TEXT("StopSoulLoopSE")) { TObjectPtr<UAudioComponent> S; if (Sounds.RemoveAndCopyValue(TEXT("SoulLoop"), S) && IsValid(S)) S->FadeOut(1, 0); }
		else if (F == TEXT("ShowDialogueForSearch")) { Drop(Panel); if (AtSoul >= 0) { Panel = Overlay(TEXT("WB_CommonDialogue_ForSearch"), 21); Panel->SetText(TEXT("Text_Heading"), FDGData::Text(TEXT("SoulsSkill"), FString(SoulText(AtSoul)) + TEXT("_NAME"))); Panel->SetText(TEXT("Text_Sub"), FDGData::Text(TEXT("SoulsSkill"), FString(SoulText(AtSoul)) + TEXT("_TEXT"))); Panel->Show(TEXT("SoulTrickHelpButton"), true); U->SE(TEXT("OpenInfoPanel")); } }
		else if (F == TEXT("ShowCoinPanel")) Coin(true); else if (F == TEXT("HideCoinPanel")) Coin(false);
		else if (F == TEXT("PlayVanish")) { for (const FPoint& P : Points) if (P.Rabbit >= 0 && P.Rabbit == AtRabbit) { ADGSprite* S = ADGSprite::Make(GetWorld(), P.At, 30); S->bFaceCamera = S->bFaceFully = true; TWeakObjectPtr<ADGSprite> W = S; Spawn([](UDGDirector* D, TWeakObjectPtr<ADGSprite> X) -> FDGCo { for (int32 I = 1; I <= 6; ++I) { if (X.IsValid()) X->Picture(FString::Printf(TEXT("/Game/Bacchus/Gameplay/Search/Rabbit/T_RabbitSmoke_Temp_%02d"), I), 96); co_await D->Wait(1 / 12.f); } if (X.IsValid()) X->Destroy(); }(this, W), TEXT("smoke")); } }
		else if (F == TEXT("ShowChoiseWidget")) return false; return true;
	}
	return false;
}
FDGCo UDGDirector::SearchCo(TSharedRef<FDGCmd> O, FDGArgsP A)
{
	const FString C = O->C; UDGUI* U = UI();
	if (C == TEXT("ChoiceDialogue") || C == TEXT("AcceptDialogue"))
	{
		if (AtSoul < 0) co_return; const bool bAccept = C[0] == 'A'; FText T = O->T(0, TEXT("Text")); if (T.IsEmpty()) T = Souls_(AtSoul, bAccept ? TEXT("_020") : TEXT("_010"));
		PlaySE(TEXT("TextType_SOUL"), .8f, TEXT("SoulType")); if (bAccept) co_await Say(T, FString(), false, 0, 0);
		else { TWeakObjectPtr<UDGDialogue> D = Line(); if (D.IsValid()) { D->Say(T, -1); bNext = false; bWantNext = true; const double T0 = Now; co_await Until([this, D, T0] { if (!D.IsValid() || (bAuto && Now > T0 + .3)) return true; if (!bNext) { if (!D->Typing()) if (TObjectPtr<UAudioComponent> X; Sounds.RemoveAndCopyValue(TEXT("SoulType"), X) && IsValid(X)) X->FadeOut(.1f, 0); return false; } bNext = false; if (D->Typing()) { D->Complete(); return false; } return true; }); /* the choice only comes once the whole line has been clicked away */ bWantNext = false; } }
		{ TObjectPtr<UAudioComponent> X; if (Sounds.RemoveAndCopyValue(TEXT("SoulType"), X) && IsValid(X)) X->FadeOut(.1f, 0); }
	}
	else if (C == TEXT("CallFunction")) // the choice
	{
		if (AtSoul < 0) co_return; PlaySE(TEXT("SoulAura_Loop"), 1, TEXT("SoulLoop"), true, 0); const int32 Cost = soul_cost(AtSoul); if (SearchHud) { DGCoinPanel(SearchHud, true); if (UDGCoin* W = SearchHud->W<UDGCoin>(TEXT("WB_Coin"))) W->Set(G.coins); }
		for (;;)
		{
			UDGChoice* W = Cast<UDGChoice>(U->Open(TEXT("WB_Choise"), 20)); TWeakObjectPtr<UDGChoice> Ww = W; TSharedRef<int32> R = MakeShared<int32>(0); W->Set(FDGData::Text(TEXT("UI"), TEXT("SYS_05BTN_DRK_SOUL_010")), FDGData::Text(TEXT("UI"), TEXT("SYS_05BTN_DRK_SOUL_000")), -1, Cost > 0 ? Cost : -1); W->OnPick = [R](bool b) { *R = b ? 2 : 1; };
			const double T0 = Now; co_await Until([this, R, T0, Cost] { if (bAuto && Now > T0 + .5) *R = G.coins >= Cost ? 2 : 1; return *R != 0; }); if (Ww.IsValid()) U->Close(Ww.Get());
			if (*R == 2 && G.coins < Cost) { U->SE(TEXT("Error")); continue; } Result = *R; break;
		}
	}
	else if (C == TEXT("ShowSoulResult")) co_await SoulResult();
	else if (C == TEXT("ShowTipsList")) { TWeakObjectPtr<UDGScreen> S = U->Open(TEXT("WB_TipsList"), 46); const double T0 = Now; co_await Until([this, S, T0] { return !S.IsValid() || !S->IsInViewport() || (bAuto && Now > T0 + .5); }); if (S.IsValid() && S->IsInViewport()) U->Close(S.Get()); }
	else if (C == TEXT("ShowRabbitMemo"))
	{
		if (NoteNow >= 0 && !bAuto) { const FString K = FString::Printf(TEXT("SYS_MEMO_%03d"), NoteNow * 10); TSharedRef<bool> R = MakeShared<bool>(false); U->Tutorial(FDGData::Text(TEXT("Item"), K + TEXT("_TITLE")), FDGData::Text(TEXT("Item"), K + TEXT("_TEXT")), [R] { *R = true; }); co_await Until([R] { return *R; }); } bNoteNew = false;
	}
	else if (C == TEXT("WaitEvent")) { const double T0 = Now; co_await Until([this, T0] { if (bSkip || (bAuto && Now > T0 + 1) || !IsValid(Walker)) return true; const FVector P = Walker->GetActorLocation(); return P.Z > 0 && ((FMath::Abs(P.X - 6) < 50 + 24 && FMath::Abs(P.Y - 2) < 50 + 24) || FVector::DistXY(P, FVector(-2, -78, 0)) < 62); /* the original box, or bumping into the stool */ }); bControl = false; }
	else if (C == TEXT("PlaySequence"))
	{
		// LS_PukePlayer, key for key (smooth between flat keys): over the bowl, down, black, up again to the candles, one of which goes out
		struct FKey { float T, V; }; auto At = [](const TArray<FKey>& K, float T) { if (T <= K[0].T) return K[0].V; for (int32 I = 1; I < K.Num(); ++I) if (T < K[I].T) { const float A = (T - K[I - 1].T) / (K[I].T - K[I - 1].T); return FMath::Lerp(K[I - 1].V, K[I].V, A * A * (3 - 2 * A)); } return K.Last().V; };
		static const TArray<FKey> X = { { 2, -1414.269f }, { 2.367f, -1354.921f } }, Y = { { 2, -631.346f }, { 2.367f, -664.243f } }, Z = { { 2, -405.253f }, { 2.367f, -492.729f }, { 4.5f, -492.729f }, { 6, -470.507f } }, Pi = { { 2, -46.375f }, { 2.367f, -66.375f }, { 4.5f, -66.375f }, { 6, 20 } }, Ya = { { 4.5f, -29 }, { 6, -31.6f } },
			Fa = { { 0, 1 }, { .5f, 0 }, { 2.067f, 0 }, { 2.333f, 1 }, { 5.033f, 1 }, { 6.033f, 0 }, { 9, 0 }, { 10, 1 } };
		static const float Hand[] = { 0, 1, 5.567f, 6.567f, 7.567f, 8.567f, 9.567f }; // BP_CameraShake_CameraHand at .2: half a turn a second, 1 cm a side, each second with a start of its own
		Fade.C = FLinearColor::Black; LifeKeep = G.lives + 1; LifeShown = -1; Candles(); const bool bWas = bControl; bControl = false; if (IsValid(Walker)) Walker->SetActorHiddenInGame(true); MoveCam(FVector::ZeroVector, FRotator::ZeroRotator, 0);
		float Ph[3] = { 0, 0, 0 }; int32 Sec = -1; bool bSick = false, bOut = false; const double T0 = Now; SceneFov = 2 * FMath::RadiansToDegrees(FMath::Atan(23.76f / 2 / 8)); bScene = true;
		co_await Until([&]
		{
			const float T = bAuto && !FParse::Param(FCommandLine::Get(), TEXT("DGReal")) ? (Now - T0) * 8 : Now - T0; FVector Sh = FVector::ZeroVector;
			for (int32 I = 0; I < 7; ++I) if (T >= Hand[I] && T < Hand[I] + 1) { if (Sec != I) { Sec = I; for (float& P : Ph) P = FMath::FRand() * 2 * PI; } const float U1 = T - Hand[I], W = .2f * FMath::Min3(U1 / .2f, (1 - U1) / .2f, 1.f); for (int32 A = 0; A < 3; ++A) Sh[A] = W * FMath::Sin(Ph[A] + U1 * PI); }
			SceneRot = FRotator(At(Pi, T), At(Ya, T), 0); SceneAt = FVector(At(X, T), At(Y, T), At(Z, T)) + SceneRot.RotateVector(Sh); Fade.To(At(Fa, T), 0);
			if (!bSick && T >= 2.067f) { bSick = true; PlaySE(TEXT("PlayerVomit_Toilet")); }
			if (!bOut && T >= 6.35f) { bOut = true; PlaySE(TEXT("ExtinguishLife")); static const int32 Line[3] = { 3, 1, 2 }; for (int32 I = 0; I < 3; ++I) if (Line[I] == LifeKeep && Flames.IsValidIndex(9 + I) && IsValid(Flames[9 + I])) Flames[9 + I]->Anim(TEXT("PF_FIRE_A_TYPEB_OUT"), 13.8f, false, false); }
			return T >= 10 || bSkip;
		});
		Fade.To(1, 0); bScene = false; LifeKeep = 0; LifeShown = -1; Candles(); if (IsValid(Walker)) Walker->SetActorHiddenInGame(false); bControl = bWas;
	}
	else UE_LOG(LogTemp, Warning, TEXT("DG: unknown command %s"), *C);
}
