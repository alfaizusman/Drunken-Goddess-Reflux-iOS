// The parts shown during a match: card fan, hand choices, score board, bonus panel, round strip.
#pragma once
#include "CoreMinimal.h"
#include "DGScreen.h"
#include "GameFramework/Actor.h"
#include "DGMatchUI.generated.h"

void DGRegisterMatchUI();

struct FDGCard
{
	int32 Num = 1, Rank = 0, Deny = 0; /* EBCS_TrickUseDenyReason: 2 works by itself, 3 not drunk enough, 4 and up anything else */ bool bUsable = true, bFaceDown = false;
	bool operator==(const FDGCard& O) const { return Num == O.Num && Rank == O.Rank; }
	FString Icon() const; FText Title() const; FText Text() const;
	/** Intoxication needed, or MIN_int32 for cards that work by themselves. */
	int32 Need() const;
};

/** Drawn hand, played frame by frame. */
UCLASS() class UDGHandAnim : public UDGScreen
{
	GENERATED_BODY()
public:
	virtual void Ready() override; virtual void Tick1(float Dt) override;
	/** Anim: Choise_Wait, Choise_Yes, Choise_No, Player_Cheer, Player_Drink, Player_WaitCheer. */
	void Change(const FString& Anim, bool bLoop, TFunction<void()> Done = nullptr);
	float Rate = 1;
	/** Use Reverse: the same hand mirrored on the left as well, for two glasses. */
	void Both(bool bTwo, float Offset);
private:
	UPROPERTY() TArray<TObjectPtr<UTexture2D>> Frames; TArray<int32> Map; float T = 0; int32 Last = -1; bool bLoops = true; TFunction<void()> OnDone;
};
/** Two hands offering a choice; either can cost coins. Empty text hides that hand. */
UCLASS() class UDGChoice : public UDGScreen
{
	GENERATED_BODY()
public:
	virtual void Ready() override; virtual UDGButton* FirstFocus() override;
	void Set(const FText& Left, const FText& Right, int32 LeftCost = -1, int32 RightCost = -1);
	/** true = right hand. bKeep: the left hand only flicks and the choice stays (as for changing the bottles). */
	TFunction<void(bool)> OnPick; bool bLeftKeeps = false;
	/** OnPressedRightFast: at the press itself; OnPick follows once the hand has closed. */
	TFunction<void()> OnFast;
private:
	bool bDone = false; void Side(bool bRight, const FText& T, int32 Cost); void Look(bool bRight, bool bOn); void Pressed(bool bRight);
};
UCLASS() class UDGRightHand : public UDGScreen { GENERATED_BODY() public: TFunction<void()> OnPick; virtual void Ready() override; void Again(); virtual void LanguageChanged() override; private: bool bDone = false; };
UCLASS() class UDGCardPanel : public UDGScreen { GENERATED_BODY() public: void SetCard(const FDGCard& C, int32 Cost = 0); void SetRule(const FText& Name, const FText& Body); };
UCLASS() class UDGCardView : public UDGScreen { GENERATED_BODY() public: FDGCard Card; void SetCard(const FDGCard& C); virtual void Tick1(float Dt) override;
	/** HandDiscardBurn: after .05 s it goes up in flames within .55 s, with sparks. */
	void BurnAway();
	/** BCS_AbilityTask_PlayCardUseAnim: the played card dips and shoots up, the others drop away. */
	float Use = -1; bool bUsed = false; protected: virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bOn) const override;
	private: struct FSpark { FVector2D P, V; float Age, Life, Base, Along; bool bStreak; }; TArray<FSpark> Sparks; TArray<float> When; float SparkDue = 0, Seed = 0;
	UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> Fire; UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> Flames; UPROPERTY() TObjectPtr<class UTexture2D> Map; UPROPERTY() FSlateBrush FlameBrush; UPROPERTY() FSlateBrush SparkBrush; UPROPERTY() FSlateBrush StreakBrush; float Burn = -1; bool bBase = false; FWidgetTransform Base; };
/** The fan of cards held during the player's turn. */
UCLASS() class UDGHand : public UDGScreen
{
	GENERATED_BODY()
public:
	virtual void Ready() override; virtual void OnBack() override; virtual UDGButton* FirstFocus() override;
	void SetCards(const TArray<FDGCard>& C, int32 Cost = 0);
	void UseCard(int32 I) { for (int32 K = 0; K < Shown.Num(); ++K) if (Shown[K].IsValid()) { Shown[K]->bUsed = K == I; Shown[K]->Use = 0; } Show(TEXT("WB_CommonDialogue"), false); Show(TEXT("WB_ChoiseHandItem_Right"), false); }
	TFunction<void(int32)> OnCard; TFunction<void()> OnPickGlass, Back;
	/** EnterDiscardMode: tick exactly this many cards, then confirm; they burn away. */
	void Discard(int32 Need, TFunction<void(TArray<int32>)> Done, TArray<int32> Kept = {}); /** cards that cannot be discarded (Bad Buzz) */ TArray<int32> Locked; bool bDiscard = false; TFunction<void()> Confirm; void Tick_(int32 I); int32 Ticked() const { return Ticks.Num(); }
private:
	TArray<int32> Ticks; int32 Must = 0; void Marks();
	TArray<TWeakObjectPtr<UDGCardView>> Shown; FTimerHandle Unused;
};
UCLASS() class UDGBonus : public UDGScreen { GENERATED_BODY() public: virtual void Ready() override; void Set(int32 Sum, int32 Specials, int32 SameType, int32 Coins); };
UCLASS() class UDGRound : public UDGScreen { GENERATED_BODY() public: void Set(int32 Level, int32 Round, int32 Turn); virtual void LanguageChanged() override; /** WB_MainGame_RountTurnCount FadeIn / FadeOut: the turn jumps to its new number .2 s after it has come in. */ void Slide(bool bIn); virtual void Tick1(float Dt) override; private: int32 A = 1, B = 1, C = 1, Shown = 1; float Wait = -1; bool bIn1 = false; };
UCLASS() class UDGRule : public UDGScreen { GENERATED_BODY() public: void Set(const FText& First, const FText& Second = FText()); /** Start In / Start Out */ void Slide(bool bIn); private: bool bAny = false, bIn1 = false; };
/** The active rule on its card, or the four levels of the card a soul raises, with OK below (BCS_FamTrickHelpDialogWidget, BCS_SoulTrickHelpDialogWidget). */
UCLASS() class UDGHelpPage : public UDGScreen { GENERATED_BODY() public: void Rule(int32 Id); void Tricks(const TArray<int32>& Cards); void Trick(int32 Num, class UVerticalBox* Box); virtual void Ready() override; virtual void OnBack() override; virtual void Tick1(float Dt) override; private: float Age = 0, Out = -1; bool bGone = false; };
UCLASS() class UDGHelp : public UDGScreen { GENERATED_BODY() public: virtual void Ready() override; };
UCLASS() class UDGScore : public UDGScreen { GENERATED_BODY() public: virtual void Ready() override; void Set(int32 V, int32 Max); virtual void Tick1(float Dt) override; /** WB_MainGame_Board_Score CountUp: one number after the other, each with its own sound and a knock on the board. */ TFunction<void()> OnStep; void Snap(int32 V, int32 Max); private: void Step(); int32 Value = 0, Goal = 0, Count = 0; float T = 0, Each = 0; };

/** Numbers on the chalk board behind the counter. */
UCLASS() class ADGBoard : public AActor
{
	GENERATED_BODY()
public:
	ADGBoard(); virtual void BeginPlay() override;
	void Set(int32 Fam, int32 FamMax, int32 You, int32 YouMax);
	virtual void Tick(float Dt) override;
	UPROPERTY() TObjectPtr<class UWidgetComponent> Face;
	/** BP_Board Show / Hide: slides in from 2 m above within half a second / speed. */
	void Slide(bool bIn, float Speed);
	/** FaceToCamera: the whole board turns from its 35 degrees to 10. */
	void Turn(bool bToCamera) { Yaw = bToCamera ? 10 : 35; if (bToCamera) Shake(); }
	/** BCS_Board::PlayTilt / ResetTilt: 15 degrees back within .18 s, a quarter past it on the way, with a thud; the reset is at once. */
	void Tilt(bool bOn);
	/** ShakeBoard: knocks the board and sends the drinks in the tubes swaying. */
	void Shake();
	/** BCS_MainGameRule GetAlcoholUpdateEffectDuration: how long the numbers take to count by this much. */
	static float CountTime(int32 By) { return .5f + .5f * FMath::Clamp((By - 1) / 4.f, 0.f, 1.f); }
	/** Half a turn to the back, which shows one drink; Front turns it round again. */
	void Drink(const FString& Picture, const FText& Name); void Front();
	UPROPERTY() TObjectPtr<class UWidgetComponent> Back;
	/** Drinks outside a match: the board shows 0, then 1, for both and one more eye, without touching the real values. -1 = the real ones again. */
	void Preview(int32 V);
	/** One step of the limits counting up (CountUpFamAlcoholMax, ShowBoardPlayerAlcoholMaxPreview): Femme's limit, or what you have drunk; the number and the tube follow at once. */
	void Count(int32 FamMax, int32 You);
	/** BCS_Board's FamTrickGlow: while Femme proposes a rule the room darkens, the eyes flare up and then pulse; they flare once more as the rule takes effect. */
	void GlowBegin(); void GlowActivate(); void GlowEnd(); void GlowChanged() { bGlowNew = true; }
	/** How much longer the panel waits for the eyes to have their moment. */
	float GlowDelay() const { return bGlow && !bGlowNew && !bGlowAct ? .1f : 0; }
	/** How dark the room is now, 0 to 1. */
	float Dim = 0; int32 EyesHold = -1;
private:
	bool bGlow = false, bGlowNew = false, bGlowAct = false, bFlared = false, bDimOut = false, bDimDone = true; float GlowT = 0, FlareT = -1, PulseT = -1, PulseNext = -1, GlowStop = -1, DimT = 0, DimFrom = 0; void Flare(float Strength); void GlowTick(float Dt); void DimStop();
	int32 Shown = -1, ShownYou = -1, Real[4] = { 0, 1, 0, 1 }; bool bAtOnce = false;
	float TiltT = -1; void Flip(); bool bFront = true; float Yaw = 35, Side = 0, SideFrom = 0, SideT = 1;
	struct FPart { TWeakObjectPtr<class AStaticMeshActor> A; FVector At; int32 Eye; FQuat Rot; FVector Scale = FVector::OneVector; float Size = 0; }; TArray<FPart> Parts; FVector Home; float Lift = 1, LiftTo = 1, LiftRate = 2; int32 Eyes = 0, EyeStep = 9; float EyeT = 9; struct FEye { bool bOn = false; float T = 9, Flare = 9, H = 9, T1 = .03f, T2 = .14f, T3 = .45f, Power = 12, Wide = 1; void Plain() { H = 0; T1 = .03f; T2 = .14f; T3 = .45f; Power = 12; Wide = 1; } }; FEye Eye3[3]; UPROPERTY() TObjectPtr<class UStaticMeshComponent> Halo[3]; UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> HaloMat[3]; UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> EyeMat[3]; void EyeTick(float Dt, const FQuat& Q);
	/** The two liquid columns; like the original they are scaled in height to drunk / limit. */
	UPROPERTY() TObjectPtr<class AStaticMeshActor> Liquid[2]; 
	/** BCS_Board's liquid: one spring for the level, one for the tilt of the surface, and how restless it is. */
	struct FLiquid { float X = 0, V = 0, Goal = 0, Dir = 0, Restless = 0, Turned = 0; FVector2D S = FVector2D::ZeroVector, SV = FVector2D::ZeroVector, Move = FVector2D::ZeroVector; FVector At = FVector::ZeroVector; FQuat Rot = FQuat::Identity; bool bKnown = false; void Snap(float F) { X = Goal = F; V = Dir = Restless = Turned = 0; S = SV = Move = FVector2D::ZeroVector; bKnown = false; } void Step(float Dt, const FVector& P, const FQuat& Q); };
	FLiquid Tube[2];
	/** NS_BoardLiquidBubbles: they climb the side of the glass that faces the camera and vanish just under the surface. */
	struct FBubble { float Z, U, Phase, Size, Rise, Wobble, Age; }; TArray<FBubble> Bub[2]; float BubDue[2] = { 0, 0 }, BurstLeft[2] = { 0, 0 }, BurstRate[2] = { 0, 0 }; void Bubbles(int32 I, float Dt, float Tall, const FQuat& Q, const FVector& Slope); UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> BubMesh;
	float ShakeT = 9, SloshSign = 1; double SloshLast = -9; UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> Mat[2];
};
