#pragma once
#include "GameFramework/Actor.h"
#include "DGFemme.generated.h"
class UMediaPlayer; class UMediaTexture; class UStaticMeshComponent; class UMaterialInstanceDynamic; class UTexture2D;
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDGFemmeMovieEnded, FName, Movie);

struct FDGMouthShape { TArray<TObjectPtr<UTexture2D>> Tex; FLinearColor Rect; TArray<float> Off; TArray<int32> Var; }; struct FDGMouthClip { int32 N = 1; float Rate = 24; FDGMouthShape S[2]; };
struct FDGFemMove { FVector Off = FVector::ZeroVector, NearOff = FVector::ZeroVector; float From = 0, To = 0, Sec = 0, NearAt = -1, NearScale = 1, NearBy = 0; };

/** Femme: her green-screen movies played on a plane behind the counter. Two players, so one movie takes over from the last without a gap. */
UCLASS()
class ADGFemme : public AActor
{
	GENERATED_BODY()
public:
	ADGFemme();
	/** Play a movie from Content/Movies/Fam, e.g. "T_FAM_YES_A_TYPEA". Its last picture stays until the next movie, as in the original. */
	UFUNCTION(BlueprintCallable, Category = "Femme") void Play(FName Movie, bool bLoop = false, float Hold = 0);
	/** PlayFamAnim HoldFirstFrame: how long the next and this film stay on the first picture. */
	float HoldNext = 0, HoldT = 0, LetGo = 0; int32 Wait = 0, StartIn = 0;
	UFUNCTION(BlueprintCallable, Category = "Femme") void Standby();
	/** How loud she speaks right now, 0 to 1 of the loudest moment of that line. */
	void Speak(float L) { Loud = L; }
	/** How she moves during the movie asked for last (its AnimationObjects); keeps on until another movie shows. */
	void SetMove(const TArray<double>& Off, const TArray<double>& Slide, const TArray<double>& Near);
	/** The movie asked for has run to its end. */
	bool Finished() const { return !bPending && (bStandby || bEnded); }
	/** The movie asked for has not shown its first picture yet. */
	bool Pending() const { return bPending; }
	UPROPERTY(BlueprintAssignable, Category = "Femme") FDGFemmeMovieEnded OnMovieEnded;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Femme") TObjectPtr<UStaticMeshComponent> Plane;
	/** Standby movies, one picked at random each time. */
	UPROPERTY(EditAnywhere, Category = "Femme") TArray<FString> StandbyMovies;
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	/** Where she stands, without the little moves of a movie. */
	FVector Spot() const { return Home; }
private:
	UPROPERTY() TObjectPtr<UMediaPlayer> Players[2];
	UPROPERTY() TObjectPtr<UMediaTexture> Textures[2];
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Mat;
	int32 Front = 0; bool bPending = false; bool bEnded = false; bool bStandby = true; bool bLooping = false; int32 Ready = 0; double Asked = 0; bool bBackEnded = false;
	void NewTexture(int32 I); FName Current;
	 TMap<FName, FDGMouthClip> Clips; UPROPERTY() TArray<TObjectPtr<UTexture2D>> MouthKeep;
	int32 Mouth = 0; double MouthT = 0; float Loud = 0; FName Shown; void MouthTick();
	FDGFemMove Move, NextMove, StandMove; FVector Home = FVector::ZeroVector; float MoveT = 0; void Pose();
	void Open(const FString& Rel, bool bLoop);
	UFUNCTION() void Ended0() { Ended(0); }
	UFUNCTION() void Ended1() { Ended(1); }
	void Ended(int32 I);
};
