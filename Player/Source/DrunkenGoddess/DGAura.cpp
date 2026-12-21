#include "DGAura.h"
#include "DGAssets.h"
#include "DGData.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"

// the system's user parameters
static constexpr int32 N = 64; static constexpr float W = 256, H = 500, SpawnRate = 200, Size = 20, ParticleIntensity = 10, MasterIntensity = 30, Damping = 10, FlowZ = 100, Margin = .2f;
/** How strong a point is over its life (NiagaraDataInterfaceCurve_0) */
static const float Fade[] = { 1.011f, 1.01f, 1.004f, 0.995f, 0.979f, 0.963f, 0.943f, 0.92f, 0.893f, 0.863f, 0.821f, 0.783f, 0.743f, 0.699f, 0.652f, 0.589f, 0.5f, 0.363f, 0.243f, 0.12f, 0.002f };

ADGAura::ADGAura()
{
	PrimaryActorTick.bCanEverTick = true; Plane = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Plane")); RootComponent = Plane; Plane->SetCollisionEnabled(ECollisionEnabled::NoCollision); Plane->SetCastShadow(false); Plane->SetTranslucentSortPriority(3);
}
ADGAura* ADGAura::Make(UStaticMeshComponent* On, const FVector& O)
{
	static FJObj All = FDGData::LoadJson(TEXT("AuraPoints.json")); const TArray<FJVal>* L = nullptr;
	if (!On || !On->GetStaticMesh() || !All || !All->TryGetArrayField(On->GetStaticMesh()->GetName(), L) || L->Num() < 3) return nullptr;
	FTransform S = On->GetComponentTransform(); const FVector3f Sc(S.GetScale3D()); S.SetScale3D(FVector::OneVector); S.SetLocation(S.TransformPosition(O)); // attached, but at its own size
	ADGAura* A = On->GetWorld()->SpawnActor<ADGAura>(S.GetLocation(), FRotator::ZeroRotator); if (!A) return nullptr; A->Space = S;
	for (int32 I = 0; I + 2 < L->Num(); I += 3) A->Surface.Add(FVector3f((*L)[I]->AsNumber(), (*L)[I + 1]->AsNumber(), (*L)[I + 2]->AsNumber()) * Sc - FVector3f(O));
	A->Field.SetNumZeroed(N * N); A->Next.SetNumZeroed(N * N);
	A->Tex = UTexture2D::CreateTransient(N, N, PF_FloatRGBA); A->Tex->SRGB = false; A->Tex->Filter = TF_Bilinear; A->Tex->AddressX = A->Tex->AddressY = TA_Clamp; A->Tex->NeverStream = true; A->Tex->UpdateResource();
	A->Plane->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")));
	A->Mat = FDGAssets::Dyn(FDGAssets::Mat(TEXT("/Game/DG/Materials/M_DG_AuraSim.M_DG_AuraSim")), A); A->Mat->SetTextureParameterValue(TEXT("Field"), A->Tex); A->Plane->SetMaterial(0, A->Mat);
	A->SetActorScale3D(FVector(W / 100, H / 100, 1));
	return A;
}
void ADGAura::Tick(float Dt)
{
	Super::Tick(Dt); Dt = FMath::Min(Dt, .1f); if (!bOn && (Off += Dt) > 2) { Destroy(); return; }
	const APlayerController* PC = GetWorld()->GetFirstPlayerController(); if (!PC || !PC->PlayerCameraManager) return;
	const FVector Eye = PC->PlayerCameraManager->GetCameraLocation(); const FRotationMatrix View(PC->PlayerCameraManager->GetCameraRotation()); const FVector F = View.GetScaledAxis(EAxis::X), R = View.GetScaledAxis(EAxis::Y), U = View.GetScaledAxis(EAxis::Z), At = Space.GetLocation();
	// the plane looks at the camera, upright in its picture (its texture's top is at -Y)
	SetActorRotation(FRotationMatrix::MakeFromXY(R, -U).ToQuat());

	// points: born anywhere on the surface, drawn towards the upright axis of the thing, half a second to one second old at most
	if (bOn) Due += Dt * SpawnRate; 
	for (; Due >= 1; Due -= 1) { const FVector3f& P = Surface[FMath::RandRange(0, Surface.Num() - 1)]; Dots.Add({ FVector(P), FVector::ZeroVector, 0, FMath::FRandRange(.5f, 1.f), FMath::FRandRange(.75f, 1.25f) }); }
	for (int32 I = Dots.Num() - 1; I >= 0; --I)
	{
		FDot& D = Dots[I]; D.Age += Dt; if (D.Age >= D.Life) { Dots.RemoveAtSwap(I); continue; }
		const FVector To = D.P - FVector(0, 0, FMath::Clamp(D.P.Z, -200., 500.)) + FVector(0, 0, 1e-5); D.V = (D.V - To.GetSafeNormal() * 40 / D.Mass * Dt) / (1 + .25f * Dt); D.P += D.V * Dt;
	}

	// NM_ParticlesToScalarField: each point is a soft spot, as large as its distance from the camera makes it
	TArray<float, TInlineAllocator<N * N>> In; In.SetNumZeroed(N * N); const double Mid = FVector::DotProduct(F, At - Eye);
	if (Mid > 1) for (const FDot& D : Dots)
	{
		const FVector P = Space.TransformPosition(D.P) - Eye; const double Z = FVector::DotProduct(F, P); if (Z < 1) continue; const double K = FMath::Clamp(Mid / Z, .5, 2.); const FVector Q = Eye + P * K - At;
		const float X = FVector::DotProduct(R, Q), Y = -FVector::DotProduct(U, Q), Rad = Size * K; const float C = FMath::Clamp(D.Age / D.Life, 0.f, 1.f) * 20; const int32 C0 = FMath::Min((int32)C, 19); const float A = FMath::Lerp(Fade[C0], Fade[C0 + 1], C - C0);
		const int32 X0 = FMath::Max(0, FMath::FloorToInt(((X - Rad) / W + .5f) * N - .5f)), X1 = FMath::Min(N - 1, FMath::CeilToInt(((X + Rad) / W + .5f) * N - .5f)), Y0 = FMath::Max(0, FMath::FloorToInt(((Y - Rad) / H + .5f) * N - .5f)), Y1 = FMath::Min(N - 1, FMath::CeilToInt(((Y + Rad) / H + .5f) * N - .5f));
		for (int32 J = Y0; J <= Y1; ++J) for (int32 I = X0; I <= X1; ++I)
		{
			const float S = FMath::Max(1 - FMath::Sqrt(FMath::Square(X - ((I + .5f) / N - .5f) * W) + FMath::Square(Y - ((J + .5f) / N - .5f) * H)) / Rad, 0.f); In[J * N + I] += S * S * S * S * A * ParticleIntensity;
		}
	}
	// NM_Update: what was there moves with the flow and fades
	const FVector Flow = FVector(0, 0, FlowZ) * Dt; const float FX = FVector::DotProduct(R, Flow) / W * N, FY = -FVector::DotProduct(U, Flow) / H * N, Keep = 1 - FMath::Clamp(Damping * Dt, 0.f, 1.f);
	auto Old = [this](float X, float Y)
	{
		X = FMath::Clamp(X, 0.f, N - 1.f); Y = FMath::Clamp(Y, 0.f, N - 1.f); const int32 I = FMath::Min((int32)X, N - 2), J = FMath::Min((int32)Y, N - 2); const float A = X - I, B = Y - J;
		return FMath::Lerp(FMath::Lerp(Field[J * N + I], Field[J * N + I + 1], A), FMath::Lerp(Field[J * N + N + I], Field[J * N + N + I + 1], A), B);
	};
	FFloat16Color* Out = new FFloat16Color[N * N];
	for (int32 J = 0; J < N; ++J) for (int32 I = 0; I < N; ++I)
	{
		const float V = In[J * N + I] * MasterIntensity * Dt + Old(I - FX, J - FY) * Keep; Next[J * N + I] = V;
		// NM_FillResultTexture: nothing reaches the edge of the plane
		const float M = FMath::Clamp(FMath::Min(1 - 2 * FMath::Abs((I + .5f) / N - .5f), 1 - 2 * FMath::Abs((J + .5f) / N - .5f)) / Margin, 0.f, 1.f); Out[J * N + I] = FFloat16Color(FLinearColor(V * M, 0, 0, 1));
	}
	Swap(Field, Next);
	FUpdateTextureRegion2D* Rg = new FUpdateTextureRegion2D(0, 0, 0, 0, N, N);
	Tex->UpdateTextureRegions(0, 1, Rg, N * sizeof(FFloat16Color), sizeof(FFloat16Color), (uint8*)Out, [](uint8* D, const FUpdateTextureRegion2D* G) { delete[] (FFloat16Color*)D; delete G; });
}
