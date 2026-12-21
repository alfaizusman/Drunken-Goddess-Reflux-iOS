#include "DGStage.h"
#include "DGAssets.h"
#include "DGScreen.h"
#include "Components/WidgetComponent.h"
#include "DGUI.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Materials/MaterialInstanceDynamic.h"

ADGSprite::ADGSprite() { PrimaryActorTick.bCanEverTick = true; RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root")); }
ADGSprite* ADGSprite::Make(UWorld* W, const FVector& At, int32 InSort)
{
	ADGSprite* S = W->SpawnActor<ADGSprite>(At, FRotator::ZeroRotator); S->Sort = InSort; S->P0 = S->P1 = At; return S;
}
const TArray<TPair<FString, float>>& ADGSprite::Seq(const FString& N)
{
	static TMap<FString, TArray<TPair<FString, float>>> M;
	if (!M.Num())
	{
		const FJObj J = FDGData::LoadJson(TEXT("Seq.json"));
		if (J) for (const auto& KV : J->Values) { TArray<TPair<FString, float>>& L = M.Add(FString(*KV.Key)); for (const FJVal& V : KV.Value->AsArray()) L.Add({ V->AsArray()[0]->AsString(), (float)V->AsArray()[1]->AsNumber() }); }
	}
	static const TArray<TPair<FString, float>> None; const auto* F = M.Find(N.Replace(TEXT("-"), TEXT("_")));
	if (!F) UE_LOG(LogTemp, Warning, TEXT("DG: no animation %s"), *N);
	return F ? *F : None;
}
float ADGSprite::SeqLen(const FString& N) { const auto& S = Seq(N); return S.Num() ? S.Last().Value : 0; }
/** Drawings may be stored smaller than they were; their shape is the original's. */
static float Shape(const UTexture2D* T) { if (!T) return 1; const FIntPoint P = T->GetImportedSize(); return P.Y > 0 ? float(P.X) / P.Y : float(T->GetSizeX()) / FMath::Max(1, T->GetSizeY()); }
void ADGSprite::Plane(int32 I, UTexture2D* Tx, float X, float H, float Aspect)
{
	while (Planes.Num() <= I)
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this); C->SetupAttachment(RootComponent); C->RegisterComponent();
		C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"))); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(false);
		UMaterialInstanceDynamic* M = FDGAssets::Dyn(FDGAssets::Mat(TEXT("/Game/DG/Materials/M_DG_SpriteSoft.M_DG_SpriteSoft")), this);
		C->SetMaterial(0, M); C->SetTranslucentSortPriority(Sort); C->SetRenderCustomDepth(true); C->SetCustomDepthStencilValue(Sort >= 18 && Sort <= 24 ? 4 : 2); /* glasses, bottles and their labels: BP_Glass, BP_Drink */ Planes.Add(C); Mats.Add(M);
	}
	Planes[I]->SetRelativeLocationAndRotation(FVector(X, 0, 0), FRotator(0, 0, 90)); Planes[I]->SetRelativeScale3D(FVector(H * Aspect / 100, H / 100, 1)); Planes[I]->SetVisibility(Tx != nullptr);
	if (Tx) Mats[I]->SetTextureParameterValue(TEXT("Base"), Tx);
}
void ADGSprite::Mark(int32 V) { for (auto& P : Planes) if (P) P->SetCustomDepthStencilValue(V); if (Words) { Words->SetRenderCustomDepth(true); Words->SetCustomDepthStencilValue(V); } }
void ADGSprite::Solid()
{
	for (int32 I = 0; I < Planes.Num(); ++I)
	{
		UTexture* Tx = nullptr; if (!Mats[I]->GetTextureParameterValue(FName(TEXT("Base")), Tx) || !Tx) continue;
		UMaterialInstanceDynamic* M = FDGAssets::Dyn(FDGAssets::Mat(TEXT("/Game/DG/Materials/M_DG_Sprite.M_DG_Sprite")), this); if (!M) continue;
		M->SetTextureParameterValue(TEXT("Base"), Tx); Planes[I]->SetMaterial(0, M); Mats[I] = M;
	}
	Look();
}
void ADGSprite::Look() { for (auto& M : Mats) M->SetVectorParameterValue(TEXT("Tint"), FLinearColor(Color.R, Color.G, Color.B, Color.A * Opacity)); }
void ADGSprite::Picture(const FString& A, float H) { Picture(Cast<UTexture2D>(FDGData::Asset(A)), H); }
void ADGSprite::Picture(UTexture2D* Tx, float H) { Frames.Reset(); Ends.Reset(); for (int32 I = 1; I < Planes.Num(); ++I) Planes[I]->SetVisibility(false); Plane(0, Tx, 0, H, Shape(Tx)); Look(); }
void ADGSprite::Anim(const FString& N, float H, bool bL, bool bV, TFunction<void()> Done, float Speed)
{
	Frames.Reset(); Ends.Reset(); T = 0; Shown = -1; bLoop = bL; bVanish = bV; OnDone = MoveTemp(Done); Spd = Speed;
	for (const auto& F : Seq(N)) if (UTexture2D* X = Cast<UTexture2D>(FDGData::Asset(F.Key))) { Frames.Add(X); Ends.Add(F.Value); }
	if (Frames.Num()) { Plane(0, Frames[0], 0, H, Shape(Frames[0])); Shown = 0; } Look();
}
void ADGSprite::Number(int32 V, bool bUnknown, bool bRed, float H, float Step, float WideStep)
{
	TArray<int32> D; if (bUnknown) D = { 10 }; else { if (V < 0) D.Add(22); const int32 A = FMath::Abs(V); if (A > 9) D.Add(A / 10 % 10); D.Add(A % 10); }
	if (D.Num() > 2 && WideStep > 0) Step = WideStep;
	for (int32 I = 0; I < D.Num(); ++I) Plane(I, Cast<UTexture2D>(FDGData::Asset(FString::Printf(TEXT("/Game/DG/Num/T_Num_%02d"), D[I] == 22 ? (bRed ? 23 : 22) : D[I] + (bRed ? 11 : 0)))), (I - (D.Num() - 1) * .5f) * Step, H, .75f); // SM_DrinkPlane0/1: .13125 x .175
	for (int32 I = D.Num(); I < Planes.Num(); ++I) Planes[I]->SetVisibility(false);
	Look();
}
void ADGSprite::Label(const FText& Say, bool bFocus)
{
	for (auto& P : Planes) if (P) P->SetVisibility(false);
	if (!Words)
	{
		Words = NewObject<UWidgetComponent>(this); Words->SetupAttachment(GetRootComponent()); Words->SetDrawSize(FVector2D(480, 240)); Words->SetTwoSided(false); Words->SetBlendMode(EWidgetBlendMode::Transparent); Words->SetBackgroundColor(FLinearColor::Transparent);
		Words->SetCollisionEnabled(ECollisionEnabled::NoCollision); Words->SetCastShadow(false); Words->SetRelativeTransform(FTransform(FRotator(0, 90, 0), FVector(0, 0, 1.8), FVector(.063))); Words->SetTranslucentSortPriority(Sort + 1); Words->RegisterComponent();
		if (UMaterialInterface* M = FDGAssets::Mat(TEXT("/Game/DG/Materials/M_DG_Widget.M_DG_Widget"))) Words->SetMaterial(0, M); Words->SetWidget(UDGScreen::Make(GetGameInstance(), TEXT("WB_GlassLabel")));
	}
	UDGScreen* S = Cast<UDGScreen>(Words->GetWidget()); if (!S) return; const FString D = Say.ToString(); const bool bDigit = D.Len() == 1 && FChar::IsDigit(D[0]);
	S->SetText(TEXT("LabelText"), Say); S->Show(TEXT("LabelText"), !bDigit); S->Show(TEXT("DigitBox"), bDigit);
	if (bDigit) S->SetImage(TEXT("DigitImage"), FString(TEXT("/Game/Bacchus/Art/UI/Common/Number/")) + (bFocus ? TEXT("N3_") : TEXT("N2_")) + D + (bFocus ? TEXT("_Number_focus") : TEXT("_Number_blackborder")));
}
void ADGSprite::Effect(const FString& A, float W, float H, float Seed)
{
	Plane(0, UTexture2D::CreateTransient(1, 1), 0, H, W / FMath::Max(H, 1.f)); UMaterialInterface* Mt = Cast<UMaterialInterface>(FDGData::Asset(A)); if (!Mt) { Planes[0]->SetVisibility(false); return; }
	Mats[0] = FDGAssets::Dyn(Mt, this); Mats[0]->SetScalarParameterValue(TEXT("Seed"), Seed); Planes[0]->SetMaterial(0, Mats[0]); Planes[0]->SetRenderCustomDepth(false); Look();
}
void ADGSprite::Tint(const FLinearColor& C) { Color = C; Look(); }
void ADGSprite::MoveTo(const FVector& P, float S) { P0 = GetActorLocation(); P1 = P; PT = 0; PL = S; if (S <= 0) SetActorLocation(P); }
void ADGSprite::ScaleTo(float S, float Sec, float From) { if (From >= 0) Size = From; S0 = Size; S1 = S; ST = 0; SL = Sec; if (Sec <= 0) Size = S; SetActorScale3D(FVector(FMath::Max(Size, .001f))); }
void ADGSprite::Fade(float To, float S, bool bD) { O0 = Opacity; O1 = To; OT = 0; OL = FMath::Max(S, .001f); bDie = bD; }
void ADGSprite::Tick(float Dt)
{
	Super::Tick(Dt); Clock += Dt;
	if (PL > 0) { PT += Dt; const float A = FMath::Clamp(PT / PL, 0.f, 1.f); SetActorLocation(FMath::Lerp(P0, P1, A * A * (3 - 2 * A))); if (A >= 1) PL = 0; }
	else if (Bob > 0) SetActorLocation(P1 + FVector(0, 0, FMath::Sin(Clock * 2) * Bob));
	if (SL > 0) { ST += Dt; const float A = FMath::Clamp(ST / SL, 0.f, 1.f); Size = FMath::Lerp(S0, S1, 1 - FMath::Square(1 - A)); SetActorScale3D(FVector(FMath::Max(Size, .001f))); if (A >= 1) SL = 0; }
	if (OL > 0) { OT += Dt; const float A = FMath::Clamp(OT / OL, 0.f, 1.f); Opacity = FMath::Lerp(O0, O1, A); Look(); if (A >= 1) { OL = 0; if (bDie) { Destroy(); return; } } }
	if (bFaceCamera) if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) if (PC->PlayerCameraManager) { const FVector D = PC->PlayerCameraManager->GetCameraLocation() - GetActorLocation(); if (bFaceFully) SetActorRotation(FRotationMatrix::MakeFromYZ(D, FVector::UpVector).Rotator()); else SetActorRotation(FRotator(Tilt, FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X)) - 90, 0)); }
	if (Frames.Num())
	{
		T += Dt * Spd; const float L = Ends.Last(); const bool bEnd = T >= L; if (bEnd && bLoop) T = FMath::Fmod(T, L);
		int32 F = 0; while (F < Frames.Num() - 1 && T >= Ends[F]) ++F;
		if (F != Shown) { Shown = F; Mats[0]->SetTextureParameterValue(TEXT("Base"), Frames[F]); }
		if (bEnd && !bLoop) { TFunction<void()> X = MoveTemp(OnDone); OnDone = nullptr; const bool bV = bVanish; Frames.Reset(); Ends.Reset(); if (X) X(); if (bV) Destroy(); }
	}
}

// ---------------------------------------------------------------- choosing things in the world
static FString SpotName(int32 I) { return FString::Printf(TEXT("B%d"), I); }
void UDGPick::Ready()
{
	FSlateBrush None; None.DrawAs = ESlateBrushDrawType::NoDrawType; FButtonStyle S; S.SetNormal(None).SetHovered(None).SetPressed(None).SetDisabled(None);
	for (int32 I = 0; I < 12; ++I) if (UDGButton* B = W<UDGButton>(*SpotName(I)))
	{
		B->SetBase(S); B->SoundFocus = TEXT("FocusGlass"); B->bDrops = true; // the mouse leaves: no longer red
		B->OnPress = [this, I] { if (OnPick && Spots.IsValidIndex(I)) { auto F = OnPick; F(Spots[I].Id); } };
		B->OnFocusGained = [this, I] { if (OnHover && Spots.IsValidIndex(I)) OnHover(Spots[I].Id); }; B->OnFocusLost = [this, I] { if (OnLeave && Spots.IsValidIndex(I)) OnLeave(Spots[I].Id); };
	}
	Set({});
}
void UDGPick::Set(const TArray<FSpot>& S) { Spots = S; for (int32 I = 0; I < 12; ++I) Show(*SpotName(I), I < S.Num(), ESlateVisibility::Visible); Tick1(0); }
void UDGPick::OnBack() { if (Back) { auto F = Back; F(); } else UI()->Open(TEXT("WB_GameMenu"), 50); }
void UDGPick::Tick1(float)
{
	APlayerController* PC = GetGameInstance()->GetFirstLocalPlayerController(); if (!PC || !PC->PlayerCameraManager) return;
	const FVector R = FRotationMatrix(PC->PlayerCameraManager->GetCameraRotation()).GetScaledAxis(EAxis::Y);
	for (int32 I = 0; I < Spots.Num() && I < 12; ++I)
	{
		UWidget* B = W(*SpotName(I)); UCanvasPanelSlot* Sl = B ? Cast<UCanvasPanelSlot>(B->Slot) : nullptr; if (!Sl) continue;
		FVector2D A, C; const bool b = UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC, Spots[I].At - R * Spots[I].W / 2 + FVector(0, 0, Spots[I].H / 2), A, false) && UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC, Spots[I].At + R * Spots[I].W / 2 - FVector(0, 0, Spots[I].H / 2), C, false);
		Sl->SetPosition(b ? A : FVector2D(-9999)); Sl->SetSize(FVector2D::Max(C - A, FVector2D(4)));
	}
}
