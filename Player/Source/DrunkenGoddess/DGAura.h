#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DGAura.generated.h"

/** The blue flame behind a thing with a soul in it (NS_AnimeAura_Noise_Hard_Blue): points on the thing's own surface feed a
    64 x 64 field as the camera sees them; the field rises, fades and is drawn by M_DG_AuraSim. */
UCLASS() class ADGAura : public AActor
{
	GENERATED_BODY()
public:
	ADGAura(); virtual void Tick(float Dt) override;
	static ADGAura* Make(class UStaticMeshComponent* On, const FVector& LocalOffset);
	/** No new points; the field dies down by itself. */
	void Stop() { bOn = false; Off = 0; }
private:
	struct FDot { FVector P, V; float Age, Life, Mass; }; TArray<FDot> Dots; TArray<FVector3f> Surface; TArray<float> Field, Next; float Due = 0, Off = 0; bool bOn = true; FTransform Space;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Plane; UPROPERTY() TObjectPtr<class UTexture2D> Tex; UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> Mat;
};
