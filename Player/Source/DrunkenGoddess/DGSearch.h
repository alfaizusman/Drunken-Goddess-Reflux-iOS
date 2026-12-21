// Looking for souls between two rounds: walking around the bar in first person and examining things.
#pragma once
#include "CoreMinimal.h"
#include "DGScreen.h"
#include "GameFramework/Character.h"
#include "DGSearch.generated.h"
class UDGDirector; class ADGSprite; class UAudioComponent;

void DGRegisterSearch();

/** The player on foot. Moves only while the director gives control; scenes place it. */
UCLASS() class ADGWalker : public ACharacter
{
	GENERATED_BODY()
public:
	ADGWalker();
	virtual void Tick(float Dt) override;
	FVector Eye() const; FRotator Aim() const { return View; }
	bool Key(const FKey& K);
	void Put(const FVector& P, bool bLoc, const FRotator& R, bool bRot);
	/** What is being looked at: index into the director's points, or -1. */
	int32 At = -1; bool bMoved = false, bLow = false;
	TWeakObjectPtr<UDGDirector> D; UPROPERTY() TObjectPtr<class UPointLightComponent> Lamp;
private:
	FRotator View = FRotator(0, -90, 0); float Step = 0; bool bLeft = false; FVector Last = FVector::ZeroVector;
};

UCLASS() class UDGSearchHud : public UDGScreen { GENERATED_BODY() public: virtual void OnBack() override; };
