// Things standing on the counter and in the bar during play: drawn pictures, numbers, effects, and the invisible buttons over them.
#pragma once
#include "CoreMinimal.h"
#include "DGScreen.h"
#include "GameFramework/Actor.h"
#include "DGStage.generated.h"
class UStaticMeshComponent; class UMaterialInstanceDynamic; class UTexture2D;

/** A drawn picture in the world: still, frame by frame, or a number. Sizes in cm; the location is the picture's middle. */
UCLASS() class ADGSprite : public AActor
{
	GENERATED_BODY()
public:
	ADGSprite(); virtual void Tick(float Dt) override;
	static ADGSprite* Make(UWorld* W, const FVector& At, int32 Sort = 0);
	void Picture(const FString& Asset, float Height);
	void Picture(UTexture2D* T, float Height);
	/** Frames of a drawn animation, e.g. "PF_GLASS_A_TYPEA_LOOP". Done is called once at the end; without loop it stays on the last frame, or disappears. */
	void Anim(const FString& Seq, float Height, bool bLoop, bool bVanish = false, TFunction<void()> Done = nullptr, float Speed = 1);
	/** Digits like the original's labels; "?" while unknown. */
	void Number(int32 V, bool bUnknown, bool bRed, float Height, float Step, float WideStep = 0); /* Step: from digit to digit; WideStep: the same with three signs */
	/** Words (or a digit) floating over a glass instead of its number: BP_Glass LabelWidget, 480 x 240 at .105 under a holder at .6. */
	void Label(const FText& T, bool bFocus);
	/** One plane with a material of its own (parameters Tint and Seed). */
	void Effect(const FString& Material, float W, float H, float Seed);
	/** Custom stencil of all its planes, which the level's colours go by. */
	void Mark(int32 Stencil);
	void Tint(const FLinearColor& C);
	/** A cut-out with hard edges that leaves its own depth, for big pictures on phones: there the soft sprites are drawn before the screen effects,
	    which then go by the depth and surface of what stands behind (the window's bars showed through Femme, issue #8). The soft look stays elsewhere. */
	void Solid();
	void MoveTo(const FVector& P, float Sec); void ScaleTo(float S, float Sec, float From = -1); void Fade(float To, float Sec, bool bThenDestroy = false);
	float Size = 1, Opacity = 1; FLinearColor Color = FLinearColor::White; bool bFaceCamera = false, bFaceFully = false; /* up and down as well */ float Bob = 0, Tilt = 0; /* leaning in its own plane, degrees */
	static const TArray<TPair<FString, float>>& Seq(const FString& Name); static float SeqLen(const FString& Name);
private:
	UPROPERTY() TObjectPtr<class UWidgetComponent> Words;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Planes; UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> Mats; UPROPERTY() TArray<TObjectPtr<UTexture2D>> Frames;
	TArray<float> Ends; float T = 0, Spd = 1; int32 Shown = -1; bool bLoop = false, bVanish = false; TFunction<void()> OnDone;
	FVector P0, P1; float PT = 0, PL = 0, S1 = 1, S0 = 1, ST = 0, SL = 0, O0 = 1, O1 = 1, OT = 0, OL = 0, Clock = 0; bool bDie = false; int32 Sort = 0;
	void Plane(int32 I, UTexture2D* Tx, float X, float H, float Aspect); void Look();
};

/** A picture by its file name alone, wherever it lies. */
UObject* DGFindTexture(const FString& Name);

/** Invisible buttons laid over things in the world, so mouse, keys and pad can all choose them. */
UCLASS() class UDGPick : public UDGScreen
{
	GENERATED_BODY()
public:
	struct FSpot { FVector At; float W, H; int32 Id; };
	virtual void Ready() override; virtual void Tick1(float Dt) override; virtual void OnBack() override;
	void Set(const TArray<FSpot>& S);
	TFunction<void(int32)> OnPick, OnHover, OnLeave; TFunction<void()> Back;
private:
	TArray<FSpot> Spots;
};
