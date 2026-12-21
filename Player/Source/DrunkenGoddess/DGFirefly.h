// The swarm of lights around Femme when she vanishes: NS_Firefly_Fam, worked out from its particle programs.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DGFirefly.generated.h"
class UInstancedStaticMeshComponent;

struct FDGFly { FVector3f P = FVector3f::ZeroVector, V = FVector3f::ZeroVector; float Age = 0, Life = 1, Size = 1; };

UCLASS() class ADGFirefly : public AActor
{
	GENERATED_BODY()
public:
	ADGFirefly(); virtual void Tick(float Dt) override;
	/** No new lights; the ones in the air live out their time. */
	void Stop() { bOn = false; }
private:
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Dots;
	TArray<FDGFly> Flies, Trail; float Rest = 0, RestTrail = 0; bool bOn = true; FVector3f Shift;
};
