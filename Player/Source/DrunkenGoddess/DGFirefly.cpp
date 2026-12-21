#include "DGFirefly.h"
#include "DGAssets.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "Math/Float16.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

// The effect's own settings (User.*)
static const FLinearColor FlyColor(10, 10, 55, .3f);
static constexpr float FlyCount = 10, FlyLife0 = 2, FlyLife1 = 5, FlySize0 = 2, FlySize1 = 5, TrailCount = 7, TrailLife0 = 1, TrailLife1 = 3, TrailSize0 = 1, TrailSize1 = 3;
/** How a trail dot swells and shrinks over its life (the curve's baked values). */
static float TrailSize(float X)
{
	static const float C[46] = { 0,.216309f,.44553f,.662931f,.843784f,.963359f,.996926f,.947741f,.893828f,.841774f,.791554f,.743144f,.69652f,.651657f,.608531f,.567117f,.527391f,.489329f,.452906f,.418097f,.38488f,.353228f,.323118f,
		.294526f,.267426f,.241795f,.217608f,.194841f,.173469f,.153468f,.134813f,.117481f,.101446f,.086685f,.073173f,.060886f,.049799f,.039887f,.031127f,.023495f,.016964f,.011512f,.007114f,.003746f,.001383f,0 };
	const float F = FMath::Clamp(X, 0.f, 1.f) * 45; const int32 I = FMath::Min(44, FMath::FloorToInt32(F)); return FMath::Lerp(C[I], C[I + 1], F - I);
}
/** TilingCurl32, the engine's swirling field: 32 x 32 x 32 directions, repeating every 160 cm here. */
static FVector3f Curl(const FVector3f& P)
{
	static TArray<uint8> D; static bool bRead = false; if (!bRead) { bRead = true; FFileHelper::LoadFileToArray(D, *FDGAssets::DataFile(TEXT("Curl32.bin"))); }
	if (D.Num() != 32 * 32 * 32 * 3) return FVector3f::ZeroVector;
	const FVector3f Q = P * (32.f / 160.f); const int32 X = FMath::FloorToInt32(Q.X), Y = FMath::FloorToInt32(Q.Y), Z = FMath::FloorToInt32(Q.Z); const FVector3f F(Q.X - X, Q.Y - Y, Q.Z - Z);
	auto At = [&](int32 A, int32 B, int32 C) { const int32 I = (((Z + C) & 31) * 1024 + ((Y + B) & 31) * 32 + ((X + A) & 31)) * 3; const int8* S = reinterpret_cast<const int8*>(D.GetData() + I); return FVector3f(S[0], S[1], S[2]) / 127.f; };
	auto Row = [&](int32 B, int32 C) { return FMath::Lerp(At(0, B, C), At(1, B, C), F.X); };
	return FMath::Lerp(FMath::Lerp(Row(0, 0), Row(1, 0), F.Y), FMath::Lerp(Row(0, 1), Row(1, 1), F.Y), F.Z);
}
ADGFirefly::ADGFirefly()
{
	PrimaryActorTick.bCanEverTick = true; Dots = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Dots")); RootComponent = Dots;
	Dots->SetCollisionEnabled(ECollisionEnabled::NoCollision); Dots->SetCastShadow(false); Dots->SetMobility(EComponentMobility::Movable); Dots->NumCustomDataFloats = 4; Dots->TranslucencySortPriority = 22;
	Shift = FVector3f(FMath::FRandRange(0.f, 160.f), FMath::FRandRange(0.f, 160.f), FMath::FRandRange(0.f, 160.f));
}
void ADGFirefly::Tick(float Dt)
{
	Super::Tick(Dt); Dt = FMath::Min(Dt, .1f); if (Dt <= 0) return;
	if (!Dots->GetStaticMesh()) { Dots->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"))); Dots->SetMaterial(0, FDGAssets::Mat(TEXT("/Game/DG/Materials/M_DG_Firefly.M_DG_Firefly"))); }
	if (bOn)
	{
		// ten a second, anywhere in a ball of 10 cm, going up at 30 cm/s
		Rest += FlyCount * Dt; for (; Rest >= 1; Rest -= 1) { FDGFly& F = Flies.AddDefaulted_GetRef(); F.P = FVector3f(FMath::VRand()) * FMath::Pow(FMath::FRand(), 1 / 3.f) * 10; F.V = FVector3f(0, 0, 30); F.Life = FMath::FRandRange(FlyLife0, FlyLife1); F.Size = FMath::FRandRange(FlySize0, FlySize1); }
		RestTrail += TrailCount * Dt; for (; RestTrail >= 1; RestTrail -= 1) for (const FDGFly& A : Flies) { FDGFly& F = Trail.AddDefaulted_GetRef(); F.P = A.P; F.Life = FMath::FRandRange(TrailLife0, TrailLife1); F.Size = FMath::FRandRange(TrailSize0, TrailSize1); }
	}
	for (FDGFly& F : Flies)
	{
		// they circle the middle, and slow down in the second half of their life
		F.Age += Dt; const float X = FMath::Clamp(F.Age / F.Life, 0.f, 1.f); const FVector3f D = F.P.SizeSquared() < 1e-10f ? FVector3f(0, 1, 0) : -F.P.GetSafeNormal();
		const float Push = 100 * FMath::Lerp(.6f, 1.f, FMath::Min(1.f, X * 2)), Drag = FMath::Clamp((X - .5f) * 5, 0.f, 1.f); F.V = (F.V + FVector3f(D.Y, -D.X, 0) * Push * Dt) / (1 + Drag * Dt); F.P += F.V * Dt;
	}
	for (FDGFly& F : Trail) { F.Age += Dt; F.V += Curl(F.P + Shift) * FMath::FRandRange(3.f, 9.f) * Dt; F.P += F.V * Dt; }
	auto Old = [](const FDGFly& F) { return F.Age >= F.Life; }; Flies.RemoveAllSwap(Old); Trail.RemoveAllSwap(Old);
	if (!bOn && !Flies.Num() && !Trail.Num()) { Destroy(); return; }
	const APlayerController* C = GetWorld()->GetFirstPlayerController(); if (!C || !C->PlayerCameraManager) return; const FRotationMatrix View(C->PlayerCameraManager->GetCameraRotation());
	const FQuat Face = FRotationMatrix::MakeFromZX(-View.GetScaledAxis(EAxis::X), View.GetScaledAxis(EAxis::Z)).ToQuat(); const int32 N = Flies.Num() + Trail.Num(), Have = Dots->GetInstanceCount();
	if (Have < N) { TArray<FTransform> More; More.Init(FTransform(FQuat::Identity, FVector::ZeroVector, FVector(.0001f)), N - Have + 64); Dots->AddInstances(More, false); }
	TArray<FTransform> Tr; Tr.Reserve(Dots->GetInstanceCount()); int32 I = 0;
	auto Put = [&](const FDGFly& F, float Size, float Bright, float Alpha) { Tr.Emplace(Face, FVector(F.P), FVector(FMath::Max(.0001f, Size / 100))); const float V[4] = { FlyColor.R * Bright, FlyColor.G * Bright, FlyColor.B * Bright, FlyColor.A * Alpha }; Dots->SetCustomData(I++, MakeArrayView(V, 4), false); };
	for (const FDGFly& F : Flies) { const float X = F.Age / F.Life, U = FMath::Clamp((X - .3f) / .7f, 0.f, 1.f); Put(F, F.Size * (1 - U * U * (3 - 2 * U)), FMath::FRandRange(.8f, 1.2f), 1 - FMath::Clamp(X * 2 - 1, 0.f, 1.f)); }
	for (const FDGFly& F : Trail) Put(F, F.Size * TrailSize(F.Age / F.Life), 1, 1);
	while (Tr.Num() < Dots->GetInstanceCount()) Tr.Emplace(Face, FVector::ZeroVector, FVector(.0001f));
	Dots->BatchUpdateInstancesTransforms(0, Tr, false, true, true);
}
