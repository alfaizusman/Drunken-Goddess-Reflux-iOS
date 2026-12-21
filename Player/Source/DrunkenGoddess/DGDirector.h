// Runs the game itself: plays the original's scene scripts, the match, the search for souls and the story between them.
#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "DGCo.h"
#include "DGData.h"
#include "DGRules.h"
#include "DGDirector.generated.h"

class UDGUI; class UDGScreen; class ADGSprite; class ADGFemme; class UDGPick; class UAudioComponent; class ACameraActor; class AStaticMeshActor; class ADGWalker; class SImage;

/** One command of a scene script with its arguments by place or by name. */
struct FDGCmd
{
	FString C; TArray<FJVal> P; FJObj N;
	FJVal Get(int32 I, const TCHAR* Name) const;
	float F(int32 I, const TCHAR* Name, float Def = 0) const; bool B(int32 I, const TCHAR* Name, bool Def = false) const; FString S(int32 I, const TCHAR* Name) const;
	FVector V(int32 I, const TCHAR* Name, FVector Def = FVector::ZeroVector) const; FVector2D V2(int32 I, const TCHAR* Name, FVector2D Def = FVector2D::ZeroVector) const; FRotator R(int32 I, const TCHAR* Name) const;
	bool Has(int32 I, const TCHAR* Name) const { return Get(I, Name).IsValid(); }
	FText T(int32 I, const TCHAR* Name, FString* Key = nullptr) const;
	TArray<FText> Texts(int32 I, const TCHAR* Name) const;
};
struct FDGArgs { TMap<FString, float> V; double Start = 0; /** The script run these belong to; @RunScript stays in the run of its caller. */ uint32 Run = 0; bool bInner = false; };
typedef TSharedPtr<FDGArgs> FDGArgsP;

/** A plain colour over (part of) the picture that can fade. */
struct FDGShade { TSharedPtr<SImage> W; FLinearColor C = FLinearColor::Black; float A = 0, A0 = 0, A1 = 0, T = 0, L = 0; int32 Z = 0; void To(float X, float Sec) { A0 = A; A1 = X; T = 0; L = Sec; if (Sec <= 0) A = X; } void Tick(float Dt) { if (L > 0) { T += Dt; const float K = FMath::Clamp(T / L, 0.f, 1.f); A = FMath::Lerp(A0, A1, K); if (K >= 1) L = 0; } } bool Busy() const { return L > 0; } };
struct FDGTween { float V = 0, A = 0, B = 0, T = 0, L = 0; void Set(float X) { V = A = B = X; L = 0; } void To(float X, float S) { A = V; B = X; T = 0; L = S; if (S <= 0) V = X; } void Tick(float Dt) { if (L > 0) { T += Dt; const float K = FMath::Clamp(T / L, 0.f, 1.f); V = FMath::Lerp(A, B, K * K * (3 - 2 * K)); if (K >= 1) L = 0; } } };

UCLASS()
class UDGDirector : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()
public:
	/** Phones: only the brightest spotlights shown keep their shadows (DGScript.cpp). */
	static void PhoneShadows(UWorld* World, int32 Quality);
	/** Phones: the room's resolution follows the time the graphics chip needs, between 80 % and 100 % of the chosen one (DGScript.cpp). */
	static void PhoneRes(float Percent, int32 Fps); static void PhoneResTick(float RealDt);
	virtual void Initialize(FSubsystemCollectionBase& C) override; virtual void Deinitialize() override;
	virtual void Tick(float Dt) override;
	/** A title screen script; Done runs when the line is over. */
	void TitleLine(const FString& Script, TFunction<void()> Done);
	/** CS_Title_Settings: Femme comments while the settings are open. */
	void TitleRemark(const FString& Script);
	/** Her voice for one line without a script, also while the game is paused; false if she is already talking. */
	bool Remark(const FString& Key);
	int32 MatchTurn() const; void SoulBonus(int32& Limit, int32& Hand) const; TArray<struct FDGSoulShown> SoulList() const;
	virtual bool IsTickable() const override { return !IsTemplate() && bRunning; }
	virtual bool IsTickableWhenPaused() const override { return false; }
	virtual UWorld* GetTickableGameObjectWorld() const override { return GetWorld(); }
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UDGDirector, STATGROUP_Tickables); }

	/** Enter the bar: from the beginning, or where the save left off. */
	void Begin(bool bNew); void BeginScript(const FString& Name);
	void Stop();
	bool Running() const { return bRunning; }
	/** A key or click; true if it was used here. */
	bool Key(const FKey& K);
	bool Walking() const; bool IsSearch() const { return Mode == EMode::Search; }
	enum class ENext : uint8 { None, Match, Search, SearchResume, Title, Retry };

	// save
	void NewGame(int32 Difficulty); void NewChallenge(); bool LoadRun(bool bChallenge = false); int32 ChallengeWins(); void TestState(); /** What the active rule's and the soul's ? button explain; 0 for nothing. */ int32 ActiveRule(int32 I) const; TArray<int32> SoulCards() const; /** The ? of a soul that raises no single card: its own name and effect. */ void SoulHelp(); void SaveRun(); void SavedToast(bool bNot = false); UPROPERTY() TObjectPtr<UDGScreen> Toast; int32 ToastNo = 0; void Sync();

	// tasks
	int32 Spawn(FDGCo&& C, const TCHAR* Name = TEXT("")); void Kill(int32& Id); bool Alive(int32 Id) const;
	Until Wait(float Sec); Until ScriptWait(float Sec);
	double Now = 0; float Speed = 1; bool bAuto = false;

	ADGFemme* Femme(); UDGUI* UI() const; FVector2D Look = FVector2D::ZeroVector;
private:
	friend class ADGWalker; friend struct FDGMod;
	enum class EMode : uint8 { None, Match, Search, Event };
	EMode Mode = EMode::None; ENext Next = ENext::None; bool bRunning = false, bNextWin = true, bNextScene = false;
	TArray<TUniquePtr<FDGTask>> Tasks; int32 LastId = 0;

	// ---- scenes (DGScript.cpp)
	FDGCo Main(bool bNew); FDGCo MainScript(FString Name);
	FDGCo Run(FString Name, FDGArgsP A = nullptr); FDGCo Do(TSharedRef<FDGCmd> O, FDGArgsP A); bool DoNow(const FDGCmd& O, FDGArgsP A);
	static FDGArgsP Args(std::initializer_list<TPair<const TCHAR*, float>> L);
	bool Cond(const FString& E, const FDGArgsP& A); struct FVal { double N = 0; FString S; bool bS = false; bool True() const { return bS ? !S.IsEmpty() : N != 0; } }; FVal Value(const FString& Id, const TArray<FString>& P, const FDGArgsP& A);
	TFunction<void()> GrowthSkip;
	int32 Result = 0; bool bSkip = false, bNext = false, bWantNext = false; FString Event; int32 Skipping = 0;
	// lines
	FDGCo Say(FText T, FString Voice, bool bAutoNext, float After, float MaxWait); void Hush(); /** Every spoken line that still sounds, her animations' ones included; with false only those without a name. */ void VoiceStop(bool bNamed = true); UPROPERTY() TArray<TObjectPtr<UAudioComponent>> Voices; class UDGDialogue* Line(); UPROPERTY() TObjectPtr<UDGScreen> Shared; float NearDoor = 0; FString NearText; bool bFrontDoor = false; void Speak(FString Vo); UPROPERTY() TObjectPtr<UAudioComponent> Voice; double VoiceAt = 0; float VoicePeak = 0; TWeakObjectPtr<class USoundWave> VoiceWave; float VoiceLoud(); double VoiceEnd = 0; bool bVoiceFx = false;
	class USoundBase* Sound(const FString& Name); UPROPERTY() TMap<FString, TObjectPtr<UAudioComponent>> Sounds;
	UAudioComponent* PlaySE(const FString& Name, float Vol = 1, const FString& As = FString(), bool bLoop = false, float FadeIn = 0);
	// picture
	FDGShade Fade, White, Dark, Film0; /* BCS_TrickMovieFadeSubsystem: in .3, out .25, after a card .15 */ float WallT = 0; bool bWallLoop = false; void WallGlow(float Dt); UPROPERTY() TArray<TObjectPtr<class UMaterialInstanceDynamic>> Walls; void Shades(); UDGScreen* Overlay(const FString& Name, int32 Z); void Drop(TObjectPtr<UDGScreen>& S);
	UPROPERTY() TArray<TObjectPtr<UDGScreen>> Overlays;
	/** Pictures over everything that come and go softly. */
	struct FSoft { TWeakObjectPtr<UDGScreen> S; float From = 0, To = 1, T = 0, L = 0; bool bDrop = false; }; TArray<FSoft> Soft; void SoftShow(UDGScreen* S, float Sec); void SoftHide(TObjectPtr<UDGScreen>& S, float Sec); void SoftTick(float Dt);
	/** BCS_ScreenEffectWidget: keys that glow (picture and halo breathe together) and the static of a broken picture, 320 x 180 grey dots that are drawn anew 24 times a second. */
	struct FGlow { TWeakObjectPtr<class UImage> I, Halo; FLinearColor C; float T = 0, Pulse = 1.2f; }; TArray<FGlow> Glows; void GlowOn(UDGScreen* S, class UImage* I, FVector2D Size, float Pulse); UPROPERTY() TObjectPtr<class UTexture2D> HaloTex; UPROPERTY() TObjectPtr<class UTexture2D> NoiseTex; float NoiseT = 0, FlipOut = 0; void NoiseDraw();
	/** BCS_DeathCallWidget: the line of a death comes up over 2.5 s and grows to 1.1 within 6. */
	TWeakObjectPtr<class UTextBlock> DeathText; float DeathT = 0;
	UPROPERTY() TObjectPtr<UDGScreen> Comic; UPROPERTY() TObjectPtr<UDGScreen> Film; UPROPERTY() TObjectPtr<UDGScreen> Hands; UPROPERTY() TObjectPtr<UDGScreen> Ending; UPROPERTY() TObjectPtr<UDGScreen> Skill; UPROPERTY() TMap<FString, TObjectPtr<UDGScreen>> Extra;
	bool bComicSkip = true, bFilmDone = true, bComicFilmDone = true, bKeepFilm = false, bFull = false; FDGTween ComicShow, ComicX, ComicY, ComicS; double FilmStart = 0; FString ComicMovie; bool bAsking = false;
	void ComicOpen(bool bSkippable); void ComicImage(const FString& Image, bool bFullMode); void ComicClose(); void ComicEnd(); float ComicLean = 0, ComicMouse = -1e6; FDGCo PlayFilm(FString Movie, bool bWait, bool bKeep, bool bChroma, float Max);
	// camera
	UPROPERTY() TObjectPtr<ACameraActor> Cam; FVector Off = FVector::ZeroVector, Off0, Off1; FRotator Rot = FRotator::ZeroRotator, Rot0, Rot1; float OT = 0, OL = 0; FDGTween Fov, Vig, Drunk, Blur, Fstop, DofK; float ShakeT = 0, ShakeAmp = 0, ShakeHz = 10, ShakeAt = 0, ShakeN[4] = {}; void Shake(float Sec, float Amp, float Hz); UPROPERTY() TArray<TObjectPtr<class USoundSubmix>> Abyss; void VoiceEcho(UAudioComponent* V); bool bDrunk = false; FIntPoint DrunkAt = FIntPoint(-1, -1); UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> FrostFx;
	/** The original's camera rigs of a match: at the bottles, normal, close to the glasses, down at the cards, and at the board. */
	enum class EView : uint8 { Bottles, Normal, Near, Cards, Board }; EView Rig = EView::Normal; FVector RigP = FVector(0, 40, 170), RigP0; int32 PresLevel = 0, FamMaxWas = 0, LookNow = -1, LookWas = -1; float LookFade = 1; bool bCheer = false, bStatusView = false; UPROPERTY() TArray<TObjectPtr<class UMaterialInstanceDynamic>> CelFx; UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> LookFx; float RigA = 0, RigA0 = 0, RigT = 0, RigL = 0; void View(EView V, float Sec = .5f);
	void Camera(float Dt); void MoveCam(FVector O, FRotator R, float Sec, bool bLoc = true, bool bRot = true);
	// Femme
	UPROPERTY() TObjectPtr<ADGFemme> Fem; FString FemScript; int32 FemTask = 0;
	FString ChooseFam(const FString& Moment); FDGCo PlayFam(FString What, bool bWait, float Max, bool bVoice, float Hold = 0); void FamIdle();
	void Layer(const FString& Level, bool bOn);
	/** Which of the four fog levels is in (Fog_MainGame, Fog_Seach_Win, Fog_Seach_Lose, Fog_Event000; their spelling), or none. */
	FString FogNow = TEXT("Fog_MainGame");
	UPROPERTY() TObjectPtr<UDGScreen> SoulSkip; bool bCardBack = false; FDGCo Ask(TArray<FText> L, bool bHands, TArray<FString> Help); FDGCo AskYesNo(FString Table, FString Key);

	// ---- match (DGMatch.cpp)
	FDGCo Match(); FDGCo MatchStart(); FDGCo Bottles(); FDGCo Shuffle(); FDGCo Cards(); FDGCo UseCard(int32 I); FDGCo PickGlass(FString Guide, bool bCancel, TArray<int32> Allowed); FDGCo Drink(); FDGCo DrawCards(); FDGCo FamRule(); FDGCo SkillMovie(int32 Type, int32 Rank); FDGCo FrontFilm(FString File, FString Script, FDGArgsP A, bool bCard); bool bHoldLine = false; /* the next line waits for a click whatever its script says */ FDGCo ChangeAnim(); FDGCo OpenGlass(int32 G, FString Fx, FString Se, float Hold = 1.2f);
	FDGCo Growth(FText Retry, bool bLeftOnly, bool bOver); FDGCo Win(); FDGCo LoadingPause();
	UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> DrunkFx;
	UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> DofFx;
	UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> RadialFx;
	/** BCS_NegaPulseSubsystem: armed when you drink 5 or more, starts .711 s into the sip; full strength only when that drink is one too many. */
	UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> NegaFx; float PulseT = 99, PulseScale = .3f; void Pulse(bool bTooMuch) { PulseT = -.711f; PulseScale = bTooMuch ? 1.f : .3f; } bool Pulsing() const { return PulseT < 1.34f; } void PulseTick(float Dt);
	bool bSealed = false; // this toast is the one that ends the story
	int32 BottleId[3] = { 0, 0, 0 }, BottleHot = -1; float SwayT[3] = {}, SwayV[3] = {}, HopT[3] = { 9, 9, 9 }; float GSwayT[3] = {}, RingT[3] = {}, GSwayV[3] = {}; void NumberSway(float Dt); FDGCo TakeGlass(int32 I); float TrayX = 0; bool bEndBack = false; bool TrayMake(float X); FDGCo TrayMove(bool bDown); void BottlePoint(); UPROPERTY() TObjectPtr<UDGScreen> Frame0; void TrayPose(float Dt); /* BP_Drink and BP_DrinkBoard */ FDGCo WaveArm(FVector At); int32 FamTurn = 0; float WaveFps = 12; float DrunkVig = 0, DrunkWave = 0; bool bOpening = false; void Hud(bool b); void HudNumbers(); void Music(); void TrayHide(); void GlassesMake(bool bOpen); void GlassesClear(); void GlassLook(int32 I, bool bHot = false); void GlassSpots(const TArray<int32>& L); UDGScreen* Main0();
	UPROPERTY() TArray<TObjectPtr<ADGSprite>> Glass; UPROPERTY() TArray<TObjectPtr<ADGSprite>> GlassNo; UPROPERTY() TArray<TObjectPtr<ADGSprite>> Ring; UPROPERTY() TArray<TObjectPtr<ADGSprite>> Bottle; UPROPERTY() TArray<TObjectPtr<ADGSprite>> BottleNo; UPROPERTY() TArray<TObjectPtr<ADGSprite>> BottleAura;
	UPROPERTY() TObjectPtr<AStaticMeshActor> Tray; UPROPERTY() TObjectPtr<UDGPick> Pick; UPROPERTY() TObjectPtr<UDGScreen> Hud0;
	FVector GlassAt[3]; int32 Picked = -1; bool bTwo = false, bBell = false, bPicking = false; int32 Halve = 0; FDGTween TrayZ; FDGTween DarkAdd; int32 You[2], Her[2]; int32 LastCard = -1; bool bOverkill = false; int32 WinCoins = 0; int32 PickTask = 0; TArray<FText> Labels; TArray<int32> FreeGlass; bool bBoard = true; float HighMusic = -1; float BlurOut = 0, KeyFade = 0; int32 MusicOf = 0; void SearchMusic(bool bWin);
	FString CutIn();

	// ---- search (DGSearch.cpp)
	FDGCo Search(bool bWin, bool bResume); FDGCo SearchLoop(); FDGCo TakeSoul(int32 Sp); FDGCo SoulResult(); void SoulSkipEnd(); TArray<TWeakObjectPtr<UAudioComponent>> Effects; double WallAt = 0; void SearchSetup(bool bWin, bool bEvent, bool bAgain); void SearchClear(); void SearchTick(); void WalkerMake(); void MakePoints(); int32 Aimed() const; void Examine(int32 I);
	bool SearchDo(const FDGCmd& O, FDGArgsP A); FDGCo SearchCo(TSharedRef<FDGCmd> O, FDGArgsP A); FVal SearchValue(const FString& Id, const TArray<FString>& P, bool& bKnown);
	UPROPERTY() TObjectPtr<ADGWalker> Walker; UPROPERTY() TObjectPtr<UDGScreen> SearchHud; UPROPERTY() TObjectPtr<UDGScreen> Prompt; UPROPERTY() TObjectPtr<UDGScreen> Panel; UPROPERTY() TObjectPtr<UDGScreen> Guide; UPROPERTY() TObjectPtr<ADGSprite> Soul;
	UPROPERTY() TMap<FString, TObjectPtr<ADGSprite>> Marks;
	UPROPERTY() TMap<int32, TObjectPtr<class ADGAura>> Auras;
	UPROPERTY() TMap<FString, TObjectPtr<ADGSprite>> Props; void PropsClear(); void Candles(); int32 LifeShown = -1, LifeKeep = 0; /* the candle of the life just lost, until the toilet scene puts it out */ bool bScene = false; FVector SceneAt; FRotator SceneRot; float SceneFov = 70; /* a camera of its own for a filmed scene */ void Outlines(); int32 Canvas[2] = { -1, -1 }; const UWorld* CanvasWorld = nullptr; public: void Stand(const FVector& P, const FRotator& R); private: TArray<TWeakObjectPtr<class UStaticMeshComponent>> Glow; UPROPERTY() TArray<TObjectPtr<ADGSprite>> Flames; UPROPERTY() TObjectPtr<AStaticMeshActor> Beam;
	TArray<uint8> SnapBattle, SnapSearch, SnapPrev; uint8 RetryFrom = 0; void Snap(TArray<uint8>& To); void Restore(const TArray<uint8>& From);
	bool bControl = false, bSearchReady = false, bResumed = false, bKeysHidden = false, bFragmentHidden = false, bStand = false, bGuideMove = false, bNoteNew = false; int32 AtSpot = -1, AtSoul = -1, AtRabbit = -1, NoteNow = -1, Asked = -1, OldCard[10] = {};
	struct FPoint { FString Script; FVector At, Ext; float Yaw = 0; FString Prompt; TFunction<bool()> On; int32 Spot = -1, Rabbit = -1; float Front = 999; };
	TArray<FPoint> Points;
};
