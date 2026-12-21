#include "DGMatchUI.h"
#include "DGAssets.h"
#include "Rendering/DrawElements.h"
#include "Engine/Texture2D.h"
#include "DGRules.h"
#include "DGMenus.h"
#include "DGUI.h"
#include "DGDirector.h"
#include "Components/VerticalBox.h"
#include "Components/HorizontalBox.h"
#include "Components/ScaleBox.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/WidgetComponent.h"
#include "Components/WidgetSwitcher.h"

void DGRegisterMatchUI()
{
	auto R = [](const TCHAR* N, UClass* C) { UDGScreen::Register(N, C); };
	R(TEXT("WB_PlayerAnimation"), UDGHandAnim::StaticClass()); R(TEXT("WB_Choise"), UDGChoice::StaticClass()); R(TEXT("WB_ChoiseHandItem_Right"), UDGRightHand::StaticClass());
	R(TEXT("WB_CommonDialogue"), UDGCardPanel::StaticClass()); R(TEXT("WB_MainGame_SkillCard"), UDGCardView::StaticClass()); R(TEXT("WB_MainGame_BeforeStart_V2"), UDGHand::StaticClass());
	R(TEXT("WB_MainGame_DrinkDeckBonus"), UDGBonus::StaticClass()); R(TEXT("WB_MainGame_RountTurnCount"), UDGRound::StaticClass()); R(TEXT("WB_MainGame_CurrentFamRule"), UDGRule::StaticClass());
	R(TEXT("WB_Guide_Button"), UDGHelp::StaticClass()); R(TEXT("WB_MainGame_FamTrickHelpDialog"), UDGHelpPage::StaticClass()); R(TEXT("WB_SoulTrickHelpDialog"), UDGHelpPage::StaticClass()); R(TEXT("WB_MainGame_Board_Score"), UDGScore::StaticClass());
}
static FText UIText(const TCHAR* K) { return FDGData::Text(TEXT("UI"), K); }

// ---------------------------------------------------------------- cards
static FJObj CardData(const FDGCard& C) { return FDGData::LoadJson(FString::Printf(TEXT("Game/Gameplay/MainGame/SkillItem/DA_SkillItemV2_%04d.json"), C.Num > 100 ? C.Num + C.Rank : C.Num)); }
FString FDGCard::Icon() const
{
	const FJObj D = CardData(*this); const FJObj *M, *A; const TArray<FJVal>* I; FString S;
	if (!bFaceDown && D && D->TryGetObjectField(TEXT("SkillDataMap"), M) && ((*M)->TryGetObjectField(TEXT("ActiveSkill"), A) || (*M)->TryGetObjectField(TEXT("BuffDebuff"), A)) && (*A)->TryGetArrayField(TEXT("Icons"), I) && I->Num())
		S = (*I)[FMath::Min(Rank, I->Num() - 1)]->AsString();
	else if (!bFaceDown && D) D->TryGetStringField(TEXT("Icon"), S);
	return TEXT("/Game/Bacchus/Art/Prop/Card/") + (S.IsEmpty() ? TEXT("T_CARD_I_99_Background") : S);
}
FText FDGCard::Title() const
{
	if (Num > 100) return FDGData::Text(TEXT("Trick"), FString::Printf(TEXT("SYS_00TRK_%d_00_%02d"), Num, Rank + 1));
	return FText::FromString(FDGData::Text(TEXT("Trick"), FString::Printf(TEXT("SYS_00TRK_%02d_00"), Num)).ToString() + TEXT(" ") + FDGData::Text(TEXT("Trick"), FString::Printf(TEXT("SYS_00TRK_00_%02d"), Rank + 1)).ToString());
}
FText FDGCard::Text() const { return FDGData::Text(TEXT("Trick"), FString::Printf(TEXT("SYS_00TRK_%02d_%02d"), Num, Rank + 1)); }
int32 FDGCard::Need() const
{
	const FJObj D = CardData(*this); const TArray<FJVal>* R;
	return D && D->TryGetArrayField(TEXT("RankRequiredAlcohol"), R) && R->IsValidIndex(Rank) ? dgr::card_need(Num - 1, Rank) : MIN_int32;
}

/** BCS_HandCardsWidget: DiscardBurnDelay, DiscardBurnSeconds */
static constexpr float BurnDelay = .05f, BurnSeconds = .55f;

void UDGCardView::SetCard(const FDGCard& C)
{
	Card = C; SetImage(TEXT("Image"), C.Icon());
	if (UImage* I = W<UImage>(TEXT("Image"))) { const float V = C.bUsable ? 1 : C.Deny == 3 ? .5f : .2f; I->SetColorAndOpacity(FLinearColor(V, V, V)); } // not drunk enough yet is only half dark
	if (UWidget* N = W(TEXT("NavButton"))) N->SetRenderTransformAngle(VarF(TEXT("Angle")));
	const TArray<FJVal>* A; if (FJVal V = Var(TEXT("Init Translation"))) if (V->TryGetArray(A) && A->Num() == 2) if (UWidget* O = W(TEXT("Overlay_13"))) O->SetRenderTranslation(FVector2D((*A)[0]->AsNumber(), (*A)[1]->AsNumber()));
	Play(TEXT("Start"));
}
void UDGCardView::Tick1(float Dt)
{
	for (const TCHAR* N : { TEXT("Image"), TEXT("DiscardShade") }) if (UWidget* I = W(N)) I->SetRenderTransformAngle(VarF(TEXT("Angle")));
	if (Use >= 0)
	{
		Use = FMath::Min(Use + Dt, .3f); const float A = FMath::Clamp(Use * 7, 0.f, 1.f); FWidgetTransform F;
		if (!bUsed) F.Translation.Y = A * A * A * 120;
		else if (Use <= .047857f) { float K = FMath::Clamp(Use * 20.8955f, 0.f, 1.f); K *= K * K; F.Scale = FVector2D(1 + .09f * K, 1 - .09f * K); F.Translation.Y = 9 * K; }
		else { const float L = Use - .047857f; float K = 1 - FMath::Clamp(L * 4.947f, 0.f, 1.f); K = 1 - K * K; F.Scale = FVector2D(1.09f - .18f * K, .91f + .14f * K); F.Translation.Y = 9 - 115 * K; const float O = 1 - FMath::Clamp(L * 3.966f, 0.f, 1.f); SetRenderOpacity(O * O); }
		if (!bBase) { bBase = true; Base = GetRenderTransform(); } F.Translation += Base.Translation; F.Scale *= Base.Scale; F.Angle = Base.Angle; SetRenderTransform(F);
	}
	if (Burn < 0) return;
	// 144e72a50: what burns when
	Burn += Dt; const float T = Burn - BurnDelay, X = FMath::Clamp(T / BurnSeconds, 0.f, 1.f), D = X < .82f ? FMath::Pow(X, 1.1f) : X < .94f ? (X - .82f) * 1.3843f + .8039f : (X - .94f) * .5f + .97f;
	if (Fire) { Fire->SetScalarParameterValue(TEXT("Dissolve"), D); Fire->SetScalarParameterValue(TEXT("Preheat"), .04f * (T < 0 ? Burn / BurnDelay : FMath::Clamp(1 - T * 5.8824f, 0.f, 1.f))); }
	if (Flames)
	{
		Flames->SetScalarParameterValue(TEXT("Dissolve"), T > BurnSeconds ? 1 + .25f * FMath::Min((T - BurnSeconds) * 8.3333f, 1.f) : D); Flames->SetScalarParameterValue(TEXT("FireTime"), Burn);
		if (UWidget* I = W(TEXT("Image"))) { const FVector2D R = TransformVector(I->GetPaintSpaceGeometry().GetAccumulatedRenderTransform(), FVector2D(1, 0)); Flames->SetScalarParameterValue(TEXT("FlameAngle"), FMath::RadiansToDegrees(FMath::Atan2(R.Y, R.X))); }
	}
	// NS_CardBurnFX: a hundred tries a second, and a spark wherever the edge of the fire is just passing
	if (D > 0 && D < 1) SparkDue += Dt * 100;
	for (; SparkDue >= 1; SparkDue -= 1)
	{
		const float U = FMath::FRand(), V = FMath::FRand(), P = When[FMath::Min((int32)(V * 200), 199) * 113 + FMath::Min((int32)(U * 113), 112)], F = FMath::Lerp(-.14f, .98f, D); if (P < F || P > F + .035f) continue;
		FSpark S; S.bStreak = FMath::FRand() < .15f; S.Along = FMath::FRandRange(-1.f, 1.f); S.Age = 0; S.Base = FMath::FRandRange(.75f, 1.5f); S.Life = FMath::FRandRange(.3f, .6f);
		S.P = FVector2D((U - .5f) * 225, (V - .5f) * 400); S.V = S.bStreak ? FVector2D(S.Along * 15, -FMath::FRandRange(140.f, 240.f)) : FVector2D(FMath::FRandRange(-50.f, 50.f), -FMath::FRandRange(140.f, 240.f)); Sparks.Add(S);
	}
	for (int32 K = Sparks.Num() - 1; K >= 0; --K)
	{
		FSpark& S = Sparks[K]; S.Age += Dt; if (S.Age >= S.Life) { Sparks.RemoveAtSwap(K); continue; }
		S.V.X += FMath::Sin(S.Age * 14 + S.Along * 20) * 180 * Dt; S.V.Y -= 60 * Dt; S.V /= 1 + 1.5 * Dt; S.P += S.V * Dt;
	}
}
int32 UDGCardView::NativePaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bOn) const
{
	Layer = Super::NativePaint(Args, G, Cull, Out, Layer, Style, bOn); const UWidget* I = Burn >= 0 ? W(TEXT("Image")) : nullptr; if (!I) return Layer;
	const FGeometry& C = I->GetPaintSpaceGeometry(); const FVector2D Z = C.GetLocalSize(); if (Z.X < 1 || Z.Y < 1) return Layer; const FVector2D K(Z.X / 225, Z.Y / 400);
	auto Box = [&](const FVector2D& Mid, const FVector2D& S, const FSlateBrush& B, const FLinearColor& Col, float Angle)
	{
		const FGeometry Q = C.MakeChild(FVector2f(S * K), FSlateLayoutTransform(FVector2f((Mid + FVector2D(112.5, 200) - S / 2) * K)), FSlateRenderTransform(FQuat2f(Angle)), FVector2f(.5f, .5f));
		FSlateDrawElement::MakeBox(Out, Layer + 1, Q.ToPaintGeometry(), &B, ESlateDrawEffect::None, Col);
	};
	if (Flames && Burn < BurnDelay + BurnSeconds + .4f) Box(FVector2D::ZeroVector, FVector2D(337.5, 560), FlameBrush, FLinearColor::White, 0);
	++Layer;
	for (const FSpark& S : Sparks)
	{
		const float N = S.Age / S.Life, L = 1 - N * N, Q = FMath::Clamp((S.Base - .75f) / .75f, 0.f, 1.f);
		if (S.bStreak) Box(S.P, FVector2D(FMath::Lerp(.75f, 1.25f, Q), FMath::Lerp(3.f, 6.f, Q)) * L, StreakBrush, FLinearColor(1, .6f, .15f, .6f), FMath::Atan2(S.V.X, -S.V.Y));
		else Box(S.P, FVector2D(S.Base * L), SparkBrush, FLinearColor(1, FMath::Lerp(.8f, .3f, N), FMath::Lerp(.35f, .05f, N), .7f + .3f * FMath::Sin(S.Age * 45 + S.Along * 60)), 0);
	}
	return Layer + 1;
}
void UDGCardView::BurnAway()
{
	Show(TEXT("DiscardShade"), false); Show(TEXT("DiscardCheck"), false); UImage* I = W<UImage>(TEXT("Image")); auto Mat = [](const TCHAR* N) { return FDGAssets::Mat(*FString::Printf(TEXT("/Game/DG/Materials/%s.%s"), N, N)); };
	UMaterialInterface* M = Mat(TEXT("M_DG_CardBurn")); if (!I || !M) return;
	// M_BurnPBake: when each place catches fire. From the edges inwards, broken up by noise.
	Seed = FMath::FRand() * 100; constexpr int32 BW = 113, BH = 200; When.SetNumUninitialized(BW * BH);
	auto Hash = [](float X, float Y) { const float A = FMath::Frac(X * .1031f), B = FMath::Frac(Y * .1031f), D = A * (B + 33.33f) + B * (A + 33.33f) + A * (A + 33.33f); return FMath::Frac((A + D + B + D) * (A + D)); };
	auto Place = [&](float U, float V)
	{
		float X = U * 3.5f + Seed * 13.7f, Y = V * 3.5f + Seed * 7.3f, A = .5f, N = 0;
		for (int32 O = 0; O < 5; ++O) { const float IX = FMath::FloorToFloat(X), IY = FMath::FloorToFloat(Y); float FX = X - IX, FY = Y - IY; FX *= FX * (3 - 2 * FX); FY *= FY * (3 - 2 * FY); N += A * FMath::Lerp(FMath::Lerp(Hash(IX, IY), Hash(IX + 1, IY), FX), FMath::Lerp(Hash(IX, IY + 1), Hash(IX + 1, IY + 1), FX), FY); X = X * 2.03f + 17.1f; Y = Y * 2.03f + 9.7f; A *= .5f; }
		const float E = FMath::Clamp(2 * FMath::Min(FMath::Min(U, 1 - U), FMath::Min(V, 1 - V)), 0.f, 1.f), R = (N / .96875f - .5f) * 3.5f + .5f, Nc = FMath::Clamp(R, -.2f, 1.2f), P = FMath::Min(Nc * .3f + E * 2.5f, FMath::Lerp(E, Nc, .68f));
		return P < .98f ? P : FMath::Max(FMath::Min(R * .3f + E * 2.5f, FMath::Lerp(E, R, .68f)), .98f);
	};
	for (int32 Y = 0; Y < BH; ++Y) for (int32 X = 0; X < BW; ++X) When[Y * BW + X] = Place((X + .5f) / BW, (Y + .5f) / BH);
	Map = UTexture2D::CreateTransient(BW, BH, PF_FloatRGBA); Map->SRGB = false; Map->Filter = TF_Bilinear; Map->AddressX = Map->AddressY = TA_Clamp; Map->NeverStream = true;
	FFloat16Color* Px = (FFloat16Color*)Map->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE);
	for (int32 Y = 0; Y < BH; ++Y) for (int32 X = 0; X < BW; ++X)
	{
		const float U = (X + .5f) / BW, V = (Y + .5f) / BH; constexpr float GX = 3.f / 225, GY = 3.f / 400; // GradHalf 3: the slope per pixel of a 225 x 400 card
		Px[Y * BW + X] = FFloat16Color(FLinearColor(When[Y * BW + X] + .25f, Place(U + GX, V) - Place(U - GX, V) + .5f, Place(U, V + GY) - Place(U, V - GY) + .5f, 1));
	}
	Map->GetPlatformData()->Mips[0].BulkData.Unlock(); Map->UpdateResource();
	Fire = FDGAssets::Dyn(M, this); Fire->SetTextureParameterValue(TEXT("Card"), Cast<UTexture>(FDGData::Asset(Card.Icon()))); Fire->SetTextureParameterValue(TEXT("PTex"), Map); Fire->SetScalarParameterValue(TEXT("Seed"), Seed); FSlateBrush B = I->GetBrush(); B.SetResourceObject(Fire); I->SetBrush(B);
	if (UMaterialInterface* F = Mat(TEXT("M_DG_BurnFire"))) { Flames = FDGAssets::Dyn(F, this); Flames->SetTextureParameterValue(TEXT("PTex"), Map); Flames->SetScalarParameterValue(TEXT("Seed"), Seed); FlameBrush.SetResourceObject(Flames); }
	SparkBrush.SetResourceObject(Mat(TEXT("M_DG_BurnSpark"))); StreakBrush.SetResourceObject(Mat(TEXT("M_DG_BurnStreak"))); Sparks.Reset(); SparkDue = 0; Burn = 0;
}

void UDGCardPanel::SetCard(const FDGCard& C, int32 Cost)
{
	const FLinearColor Green(0, 1, .305f);
	SetImage(TEXT("DialogueBox_Obi"), TEXT("/Game/Bacchus/Art/UI/Daialogue/Bacchus_GUI_01_DaialogueBASE-01_psd/Bacchus_GUI_01_DaialogueBASE-01_DialogueBox_Obi"));
	SetLoc(TEXT("Text_Type"), TEXT("UI"), TEXT("SYS_05BTN_ING_020")); SetText(TEXT("Text_Heading"), C.Title()); SetText(TEXT("00_Text_Main"), C.Text());
	if (UTextBlock* B = W<UTextBlock>(TEXT("00_Text_Main"))) B->SetColorAndOpacity(Green);
	const int32 N = C.Need(); Show(TEXT("WidgetSwitcher_Bottom"), true);
	if (UWidgetSwitcher* S = W<UWidgetSwitcher>(TEXT("WidgetSwitcher_Bottom"))) S->SetActiveWidgetIndex(N == MIN_int32 || C.Deny > 3 ? 1 : 0); SetColorAndOpacity(!C.Deny ? FLinearColor::White : C.Deny == 3 ? FLinearColor(.5f, .5f, .5f) : FLinearColor(.2f, .2f, .2f));
	if (N != MIN_int32) SetText(TEXT("00_Text_NeedValue_01"), FString::Printf(TEXT(" : %d"), N));
	for (const TCHAR* T : { TEXT("00_Text_NeedValue_00"), TEXT("00_Text_NeedValue_01"), TEXT("00_Text_NeedValue") }) if (UTextBlock* B = W<UTextBlock>(T)) B->SetColorAndOpacity(C.Deny == 3 ? FLinearColor::Red : FLinearColor::White);
	Show(TEXT("HelpButton_FamTrick"), false); Show(TEXT("HelpButton_DrunkTrick"), true);
	Show(TEXT("HorizontalBox_TrickCost"), Cost > 0); SetText(TEXT("Text_TrickCost"), FString::FromInt(Cost));
}
void UDGCardPanel::SetRule(const FText& N, const FText& Body)
{
	SetColorAndOpacity(FLinearColor::White); SetImage(TEXT("DialogueBox_Obi"), TEXT("/Game/Bacchus/Art/UI/Daialogue/Bacchus_GUI_01_DaialogueBASE-02_psd/Bacchus_GUI_01_DaialogueBASE-02_Fam_Obi"));
	SetLoc(TEXT("Text_Type"), TEXT("UI"), TEXT("SYS_05BTN_ING_040")); SetText(TEXT("Text_Heading"), N); SetText(TEXT("00_Text_Main"), Body);
	if (UTextBlock* B = W<UTextBlock>(TEXT("00_Text_Main"))) B->SetColorAndOpacity(FLinearColor(1, 0, .102f));
	Show(TEXT("WidgetSwitcher_Bottom"), false); Show(TEXT("HelpButton_FamTrick"), true); Show(TEXT("HelpButton_DrunkTrick"), false); Show(TEXT("HorizontalBox_TrickCost"), false);
}

// ---------------------------------------------------------------- hands
void UDGHandAnim::Ready()
{
	FString A; if (FJVal V = Var(TEXT("Texture2DArray"))) V->TryGetString(A);
	A = FPaths::GetBaseFilename(A); A.RemoveFromStart(TEXT("T2DArray_")); Change(A, VarB(TEXT("Loop")));
}
void UDGHandAnim::Both(bool bTwo, float Offset)
{
	if (UImage* I = W<UImage>(TEXT("Image"))) I->SetRenderTranslation(FVector2D(Offset, 0)); Last = -1;
	if (UImage* I = W<UImage>(TEXT("Image_Reverse"))) { I->SetRenderTranslation(FVector2D(-Offset, 0)); I->SetVisibility(bTwo ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed); }
}
void UDGHandAnim::Change(const FString& A, bool bLoop, TFunction<void()> Done)
{
	// BCS_TextureArrayFrameMap: which picture each 24th of a second shows; the callers stop at MaxFrame (Choise_No 32, the others at the end)
	static const TMap<FString, TArray<int32>> Maps = {
		{ TEXT("Choise_No"), { 0,0,0,1,1,1,2,2,2,3,3,3,3,4,4,4,5,5,5,0,0,0,0,1,1,1,2,2,2,3,3,3 } }, { TEXT("Choise_Wait"), { 0,0,0,0,0,0,1,1,1,1,1,1,2,2,2,2,2,2,3,3,3,3,3,3,3 } },
		{ TEXT("Choise_Yes"), { 0,0,0,1,1,1,2,2,3,3,4,4,4,4,4 } }, { TEXT("Player_Cheer"), { 0,0,0,1,1,1,2,2,2,3,3,4,4,5,5,5,6,6,6,6,6,6,6,6 } },
		{ TEXT("Player_Drink"), { 0,0,1,1,1,2,2,2,3,3,3,3,4,4,4,5,5,5,6,6,6,7,7,7,8,8,8,9,9,9,10,10,11,11,11 } }, { TEXT("Player_WaitCheer"), { 0 } } };
	Map = Maps.FindRef(A); Frames.Reset(); T = 0; Last = -1; bLoops = bLoop; OnDone = MoveTemp(Done);
	for (int32 I = 0, N = Map.Num() ? FMath::Max(Map) + 1 : 0; I < N; ++I) Frames.Add(Cast<UTexture2D>(FDGData::Asset(FString::Printf(TEXT("/Game/Bacchus/Art/Character/Player/Hands/T_%s_%02d"), *A, I))));
	Tick1(0);
}
void UDGHandAnim::Tick1(float Dt)
{
	if (!Frames.Num()) return;
	T += Dt * Rate; int32 F = FMath::FloorToInt(T * 24); const bool bEnd = F >= Map.Num();
	F = Map[bLoops ? F % Map.Num() : FMath::Min(F, Map.Num() - 1)];
	if (F != Last) for (const TCHAR* N : { TEXT("Image"), TEXT("Image_Reverse") }) if (UImage* I = W<UImage>(N)) { Last = F; FSlateBrush B; B.SetResourceObject(Frames[F]); B.ImageSize = FVector2f(1920, 1080); B.DrawAs = ESlateBrushDrawType::Image; I->SetBrush(B); }
	if (bEnd && !bLoops && OnDone) { TFunction<void()> X = MoveTemp(OnDone); OnDone = nullptr; X(); }
}

static const TCHAR* Obi = TEXT("/Game/Bacchus/Art/UI/Daialogue/Bacchus_GUI_06_HandUI_OK-Cancel");
void UDGChoice::Ready()
{
	for (bool R : { false, true })
	{
		UDGButton* B = Btn(R ? TEXT("NavButtonRight") : TEXT("NavButtonLeft")); if (!B) continue;
		B->OnPress = [this, R] { Pressed(R); }; B->SoundClick = TEXT("ClickHand"); B->SoundFocus = TEXT("FocusHand"); B->bDrops = true;
		B->OnFocusGained = [this, R] { Look(R, true); }; B->OnFocusLost = [this, R] { Look(R, false); };
	}
	Show(TEXT("HandCheckButton"), false);
	Play(TEXT("FadeIn"));
}
void UDGChoice::Set(const FText& L, const FText& R, int32 LC, int32 RC) { Side(false, L, LC); Side(true, R, RC); }
void UDGChoice::Side(bool R, const FText& T, int32 Cost)
{
	const TCHAR* S = R ? TEXT("Right") : TEXT("Left"); auto N = [S](const TCHAR* F) { return FString::Printf(TEXT("%s%s"), F, S); };
	const bool bOn = !T.IsEmpty(); Show(*N(TEXT("Root_Hand_")), bOn); Show(R ? TEXT("Hand_R") : TEXT("Hand_L"), bOn, ESlateVisibility::HitTestInvisible); if (!bOn) return;
	TArray<FString> Ln; const int32 Lines = T.ToString().ParseIntoArray(Ln, TEXT("\n"));
	if (UWidgetSwitcher* W1 = W<UWidgetSwitcher>(*N(TEXT("WidgetSwitcher_Image_")))) W1->SetActiveWidgetIndex(Cost >= 0 ? 1 : FMath::Clamp(Lines - 1, 0, 2));
	if (UWidgetSwitcher* W2 = W<UWidgetSwitcher>(*N(TEXT("WidgetSwitcher_Text_")))) W2->SetActiveWidgetIndex(Cost >= 0 ? 1 : 0);
	SetText(*N(TEXT("TextBox_")), T); SetText(*(N(TEXT("TextBox_UseCoin_")) + TEXT("_00")), T); SetText(*(N(TEXT("TextBox_UseCoin_")) + TEXT("_01")), FString::FromInt(FMath::Max(Cost, 0)));
	const bool bCan = Cost < 0 || UI()->Progress->Coins >= Cost;
	if (UDGButton* B = Btn(R ? TEXT("NavButtonRight") : TEXT("NavButtonLeft"))) B->SetIsEnabled(bCan);
	for (const TCHAR* X : { TEXT("WidgetSwitcher_Text_"), TEXT("WidgetSwitcher_Image_") }) if (UWidget* P = W(*N(X))) P->SetRenderOpacity(bCan ? 1 : .7f);
}
void UDGChoice::Look(bool R, bool bOn)
{
	if (bDone) return;
	const TCHAR* S = R ? TEXT("Right") : TEXT("Left");
	Play(FString(TEXT("Focus_Hand")) + S, nullptr, 1, !bOn);
	for (int32 I = 1; I <= 2; ++I)
		SetImage(*FString::Printf(TEXT("Obi_%s_%dW"), S, I), bOn ? FString::Printf(TEXT("%s-02_Focus_psd/Bacchus_GUI_06_HandUI_OK-Cancel-02_Focus_Hand_focus_obi_%dW_Dup"), Obi, I) : FString::Printf(TEXT("%s-01_normal_psd/Bacchus_GUI_06_HandUI_OK-Cancel-01_normal_Hand_normal_obi_%dW_Dup"), Obi, I));
	if (UTextBlock* B = W<UTextBlock>(*FString::Printf(TEXT("TextBox_UseCoin_%s_01"), S))) B->SetColorAndOpacity(bOn ? FLinearColor(.0097f, .007f, .0097f) : FLinearColor(1, 0, .1022f));
}
void UDGChoice::Pressed(bool R)
{
	if (bDone) return;
	UDGUI* U = UI(); UDGHandAnim* H = W<UDGHandAnim>(R ? TEXT("Hand_R") : TEXT("Hand_L"));
	if (R)
	{
		bDone = true; H->Change(TEXT("Choise_Yes"), false); Play(TEXT("Yes")); if (OnFast) { auto F = OnFast; F(); }
		U->After(.3f, [U] { U->SE(TEXT("ClickRightHand2")); });
		U->After(.8f, [this, W = TWeakObjectPtr<UDGChoice>(this)] { if (W.IsValid() && OnPick) { auto F = OnPick; F(true); } });
		return;
	}
	U->After(.25f, [U] { U->SE(TEXT("ClickLeftHand2")); });
	H->SetRenderScale(FVector2D(1, 1));
	TWeakObjectPtr<UDGChoice> Me(this);
	if (bLeftKeeps)
	{
		Play(TEXT("No_Loop")); if (OnPick) { auto F = OnPick; F(false); }
		H->Change(TEXT("Choise_No"), false, [Me, H] { if (!Me.IsValid()) return; H->SetRenderScale(FVector2D(-1, 1)); H->Change(TEXT("Choise_Wait"), true); });
	}
	else
	{
		bDone = true; Play(TEXT("No")); H->Change(TEXT("Choise_No"), false);
		U->After(.8f, [Me] { if (Me.IsValid() && Me->OnPick) { auto F = Me->OnPick; F(false); } });
	}
}
UDGButton* UDGChoice::FirstFocus() { return Btn(TEXT("NavButtonRight")); }

void UDGRightHand::Ready()
{
	LanguageChanged(); Play(TEXT("FadeIn"));
	UDGButton* B = Btn(TEXT("NavButton")); if (!B) return;
	B->SoundClick = TEXT("ClickHand"); B->SoundFocus = TEXT("FocusHand"); B->bDrops = true;
	auto Look = [this](bool b) { SetImage(TEXT("Obi_Right_1W"), b ? FString(Obi) + TEXT("-02_Focus_psd/Bacchus_GUI_06_HandUI_OK-Cancel-02_Focus_Hand_focus_obi_1W_Dup") : FString(Obi) + TEXT("-01_normal_psd/Bacchus_GUI_06_HandUI_OK-Cancel-01_normal_Hand_normal_obi_1W_Dup")); Play(TEXT("Focus"), nullptr, 1, !b); };
	B->OnFocusGained = [Look] { Look(true); }; B->OnFocusLost = [this, Look] { if (!bDone) Look(false); };
	B->OnPress = [this]
	{
		if (bDone) return; bDone = true;
		if (UDGHandAnim* H = W<UDGHandAnim>(TEXT("Hand_R"))) H->Change(TEXT("Choise_Yes"), false);
		Play(TEXT("Yes")); UDGUI* U = UI(); TWeakObjectPtr<UDGRightHand> Me(this);
		U->After(.3f, [U] { U->SE(TEXT("ClickRightHand2")); }); U->After(.8f, [Me] { if (Me.IsValid() && Me->OnPick) { auto F = Me->OnPick; F(); } });
	};
}
void UDGRightHand::Again() { bDone = false; if (UDGHandAnim* H = W<UDGHandAnim>(TEXT("Hand_R"))) H->Change(TEXT("Choise_Wait"), true); Play(TEXT("Yes"), nullptr, 1, true); }
void UDGRightHand::LanguageChanged() { if (FJVal V = Var(TEXT("Text_Right"))) SetText(TEXT("TextBox_Right"), FDGData::TextOf(V)); }

// ---------------------------------------------------------------- card fan
void UDGHand::Ready()
{
	Show(TEXT("WB_CommonDialogue"), false); Show(TEXT("CurrentFamRule"), false); if (UWidget* V = W(TEXT("StatusCheckButton"))) if (UCanvasPanelSlot* Sl = Cast<UCanvasPanelSlot>(V->Slot)) Sl->SetZOrder(1); // before the frame, not behind it
	if (UDGRightHand* H = W<UDGRightHand>(TEXT("WB_ChoiseHandItem_Right"))) H->OnPick = [this] { if (bDiscard) { if (Confirm) { auto F = Confirm; F(); } return; } if (OnPickGlass) { auto F = OnPickGlass; F(); } };
	OnClick(TEXT("GameMenuOpenButton"), [this] { OnBack(); });
	SetCards({});
}
void UDGHand::OnBack() { if (Back) { auto F = Back; F(); return; } UI()->Open(TEXT("WB_GameMenu"), 50); }
UDGButton* UDGHand::FirstFocus() { return Shown.Num() && Shown[0].IsValid() ? Shown[0]->Btn() : Btn(TEXT("WB_ChoiseHandItem_Right")); }
void UDGHand::SetCards(const TArray<FDGCard>& C, int32 Cost)
{
	UWidgetSwitcher* S = W<UWidgetSwitcher>(TEXT("WidgetSwitcher")); if (!S) return;
	Shown.Reset(); Show(TEXT("WB_CommonDialogue"), false);
	const int32 Page = C.Num() < S->GetNumWidgets() - 1 ? C.Num() : S->GetNumWidgets() - 1;
	S->SetActiveWidgetIndex(Page);
	UPanelWidget* P = Cast<UPanelWidget>(S->GetWidgetAtIndex(Page)); if (!P) return;
	if (Page == S->GetNumWidgets() - 1)
	{
		P->ClearChildren();
		for (int32 I = 0; I < C.Num(); ++I)
		{
			const float X = 2.f * I / (C.Num() - 1) - 1; FJObj V = MakeShared<FJsonObject>(); V->SetNumberField(TEXT("Angle"), FMath::Lerp(-25.f, 30.f, (X + 1) / 2));
			UDGScreen* K = UDGScreen::Make(this, TEXT("WB_MainGame_SkillCard"), V); P->AddChild(K); K->SetRenderTranslation(FVector2D(X * 600, X * X * 125));
		}
	}
	for (int32 I = 0; I < C.Num(); ++I)
	{
		UDGCardView* K = Cast<UDGCardView>(P->GetChildAt(I)); if (!K) continue;
		K->SetVisibility(ESlateVisibility::SelfHitTestInvisible); K->SetCard(C[I]); Shown.Add(K);
		UDGButton* B = K->Btn(); B->SoundFocus = TEXT("FocusHand");
		B->OnFocusGained = [this, K, Cost]
		{
			K->Stop(TEXT("UnFocus")); K->Play(TEXT("Focus"));
			if (UDGCardPanel* D = W<UDGCardPanel>(TEXT("WB_CommonDialogue"))) { D->SetCard(K->Card, Cost); Show(TEXT("WB_CommonDialogue"), true); D->Play(TEXT("In")); UI()->SE(TEXT("OpenInfoPanel")); }
		};
		B->OnFocusLost = [this, K] { K->Stop(TEXT("Focus")); K->Play(TEXT("UnFocus")); }; // the last card's description stays
		B->OnPress = [this, K, I] { if (bDiscard) { Tick_(I); return; } if (!K->Card.bUsable) { UI()->SE(TEXT("TrickCardError")); K->Play(TEXT("Error")); } else if (OnCard) { auto F = OnCard; F(I); } };
	}
}

void UDGHand::Discard(int32 Need, TFunction<void(TArray<int32>)> Done, TArray<int32> Kept)
{
	Locked = MoveTemp(Kept); bDiscard = true; Must = Need; Ticks.Reset(); Show(TEXT("DiscardMessageBox"), true); SetText(TEXT("DiscardMessageText"), UIText(TEXT("SYS_05BTN_ING_080"))); Show(TEXT("WB_ChoiseHandItem_Right"), true, ESlateVisibility::SelfHitTestInvisible);
	if (UDGScreen* R = Sub(TEXT("WB_ChoiseHandItem_Right"))) { R->Play(TEXT("FadeIn")); R->SetText(TEXT("TextBox_Right"), UIText(TEXT("SYS_05BTN_ING_081"))); }
	Confirm = [this, Done]
	{
		// a card let go again while the hand was still closing: the hand can be pressed once more
		if (Ticks.Num() != Must) { if (UDGRightHand* R = W<UDGRightHand>(TEXT("WB_ChoiseHandItem_Right"))) R->Again(); return; } Confirm = nullptr; TArray<int32> L = Ticks; L.Sort([](int32 A, int32 B) { return A > B; }); UDGUI* U = UI(); Show(TEXT("DiscardMessageBox"), false); Show(TEXT("WB_ChoiseHandItem_Right"), false); Show(TEXT("WB_CommonDialogue"), false);
		U->SE(TEXT("TrickCard_Lost")); for (int32 I : L) if (Shown.IsValidIndex(I) && Shown[I].IsValid()) Shown[I]->BurnAway(); Done(L);
	};
	Marks();
}
void UDGHand::Tick_(int32 I)
{
	if (!Confirm) return; if (Locked.Contains(I)) { UI()->SE(TEXT("TrickCardError")); if (Shown.IsValidIndex(I) && Shown[I].IsValid()) Shown[I]->Play(TEXT("Error")); return; } if (Ticks.Contains(I)) Ticks.Remove(I); else if (Ticks.Num() < Must) Ticks.Add(I); else { UI()->SE(TEXT("TrickCardError")); return; } UI()->SE(TEXT("SelectGlass")); Marks();
}
void UDGHand::Marks()
{
	const bool bFull = Ticks.Num() >= Must; for (int32 I = 0; I < Shown.Num(); ++I) if (Shown[I].IsValid()) { const bool b = Ticks.Contains(I); Shown[I]->Show(TEXT("DiscardShade"), b); Shown[I]->Show(TEXT("DiscardCheck"), b); Shown[I]->SetRenderOpacity(bFull && !b ? .5f : 1.f); }
	// BCS_HandCardsWidget: TextBox_Right is "{DiscardButtonLabel}\n({chosen}/{needed})"
	if (UDGScreen* R = Sub(TEXT("WB_ChoiseHandItem_Right"))) R->SetText(TEXT("TextBox_Right"), FText::Format(INVTEXT("{0}\n({1}/{2})"), UIText(TEXT("SYS_05BTN_ING_081")), FText::AsNumber(Ticks.Num()), FText::AsNumber(Must)));
	if (UDGScreen* R = Sub(TEXT("WB_ChoiseHandItem_Right"))) { R->SetRenderOpacity(bFull ? 1 : .5f); if (UDGButton* B = R->Btn(TEXT("NavButton"))) B->SetIsEnabled(bFull); }
}

// ---------------------------------------------------------------- panels
void UDGBonus::Ready() { Play(TEXT("FadeIn")); UI()->SE(TEXT("OpenInfoPanel")); }
void UDGBonus::Set(int32 Sum, int32 Sp, int32 Same, int32 Coins)
{
	auto L = [&](const TCHAR* N, const TCHAR* K, const FString& V) { SetText(N, UIText(K).ToString() + TEXT(" : ") + V); };
	L(TEXT("TextBlock_Basic"), TEXT("SYS_05BTN_ING_011"), FString::FromInt(Sum)); L(TEXT("TextBlock_Special"), TEXT("SYS_05BTN_ING_013"), FString::FromInt(Sp * 5));
	L(TEXT("TextBlock_SameAlcohol"), TEXT("SYS_05BTN_ING_012"), Same >= 3 ? TEXT("× 2") : Same == 2 ? TEXT("× 1.5") : TEXT("0")); SetText(TEXT("TextBlock_CoinBonus"), FString::Printf(TEXT("+ %d"), Coins));
	if (Same >= 3) UI()->SE(TEXT("ChallengeBonus"));
}
void UDGRound::Set(int32 L, int32 R, int32 T) { A = L; B = R; C = T; LanguageChanged(); }
void UDGRound::LanguageChanged() { SetText(TEXT("TextBlock_Level"), FText::Format(UIText(TEXT("SYS_05BTN_TURN_000")), A)); SetText(TEXT("TextBlock_Round"), FText::Format(UIText(TEXT("SYS_05BTN_TURN_010")), B)); SetText(TEXT("TextBlock_Turn_Count"), FString::FromInt(bIn1 ? Shown : C)); }
void UDGRule::Set(const FText& F, const FText& S)
{
	bAny = !F.IsEmpty(); if (!bAny) { SetVisibility(ESlateVisibility::Collapsed); bIn1 = false; }
	SetText(TEXT("TextBlock_SkillName"), F); SetText(TEXT("TextBlock_SkillName2"), S); Show(TEXT("Overlay_Name2"), !S.IsEmpty());
	for (const TCHAR* I : { TEXT("ImageBar"), TEXT("ImageBar2") }) if (UImage* M = W<UImage>(I)) M->SetColorAndOpacity(FLinearColor(.92f, 0, .31f)); // image tints are not colour-converted
}
void UDGRule::Slide(bool b)
{
	if (b) { if (!bAny) return; bIn1 = true; Stop(TEXT("Out")); SetVisibility(ESlateVisibility::SelfHitTestInvisible); Play(TEXT("In")); }
	else if (bIn1) { bIn1 = false; Stop(TEXT("In")); Play(TEXT("Out"), [this] { if (!bIn1) SetVisibility(ESlateVisibility::Collapsed); }); }
}
void UDGRound::Slide(bool b)
{
	if (b) { bIn1 = true; Stop(TEXT("Out")); SetVisibility(ESlateVisibility::SelfHitTestInvisible); if (C < Shown) Shown = C; LanguageChanged(); Play(TEXT("In"), [this] { Wait = .2f; }); UI()->SE(TEXT("RoundStart")); }
	else if (bIn1) { bIn1 = false; Play(TEXT("Out"), [this] { if (!bIn1) SetVisibility(ESlateVisibility::Collapsed); }); }
}
void UDGRound::Tick1(float Dt) { if (Wait < 0) return; Wait -= Dt; if (Wait < 0) { Shown = C; LanguageChanged(); Play(TEXT("RoundUp")); UI()->SE(TEXT("RoundCountUp")); } }
void UDGHelp::Ready()
{
	static const TCHAR* Page[] = { TEXT("010"), TEXT("040"), TEXT("000"), TEXT("030"), TEXT("020"), TEXT("040"), TEXT("050"), TEXT("050"), TEXT("060") };
	const int32 Kind = VarF(TEXT("HelpKind"), 1), Idx = VarF(TEXT("FamTrickIndex")); const FString K = FString(TEXT("HELP_")) + Page[FMath::Clamp(Kind, 0, 8)];
	if (Kind == 5 || Kind == 9)
	{
		if (UDGButton* B = Btn()) { B->bNavigable = false; B->OnPress = [this, Kind, Idx] {
			UDGDirector* D = UI()->Director(); const int32 Id = Kind == 5 ? D->ActiveRule(Idx) : D->SoulCards().Num();
			if (Kind == 9 && !Id) { if (!UI()->Front() || UI()->Front()->Name != TEXT("WB_TutorialDialog")) D->SoulHelp(); return; }
			if (!Id || Cast<UDGHelpPage>(UI()->Front())) return;
			if (UDGHelpPage* P = Cast<UDGHelpPage>(UI()->Open(Kind == 5 ? TEXT("WB_MainGame_FamTrickHelpDialog") : TEXT("WB_SoulTrickHelpDialog"), 130))) { if (Kind == 5) P->Rule(Id); else P->Tricks(D->SoulCards()); } }; }
		return;
	}
	if (UDGButton* B = Btn()) { B->bNavigable = false; B->OnPress = [this, K] { UI()->Tutorial(FDGData::Text(TEXT("Help"), K + TEXT("_TITLE")), FDGData::Text(TEXT("Help"), K + TEXT("_TEXT"))); }; }
}

void UDGHelpPage::Ready() { UI()->SE(TEXT("OpenInfoPanel")); SetRenderOpacity(0); OnClick(TEXT("OkButton"), [this] { OnBack(); }); Focus(Btn(TEXT("OkButton")), true); }
void UDGHelpPage::OnBack() { if (Out >= 0 || Age < .2f) return; Out = 0; } // no answer before it has faded in
void UDGHelpPage::Rule(int32 Id)
{
	UDGScreen* F = Sub(TEXT("SuggestFamRule")); UDGCardPanel* P = F ? F->W<UDGCardPanel>(TEXT("Dialogue")) : nullptr; if (!P) return;
	P->SetRule(FDGData::Text(TEXT("FamRule"), FString::Printf(TEXT("SYS_01RUL_%02d_00"), Id)), FDGData::Text(TEXT("FamRule"), FString::Printf(TEXT("SYS_01RUL_%02d_01"), Id))); P->Show(TEXT("HelpButton_FamTrick"), false);
}
/** What every level of these cards does: a column of four for each card, side by side and as large as fits. */
void UDGHelpPage::Tricks(const TArray<int32>& Cards)
{
	UVerticalBox* Box = W<UVerticalBox>(TEXT("RankPanelBox")); if (!Box || !Cards.Num()) return; Box->ClearChildren(); UHorizontalBox* Row = NewObject<UHorizontalBox>(this); Box->AddChildToVerticalBox(Row);
	if (UScaleBox* Sc = W<UScaleBox>(TEXT("RankPanelScale"))) Sc->SetUserSpecifiedScale(FMath::Min(1.25f, 1840.f / (789 * Cards.Num())));
	for (int32 Num : Cards) { UVerticalBox* Col = NewObject<UVerticalBox>(this); Row->AddChildToHorizontalBox(Col); Trick(Num, Col); }
}
void UDGHelpPage::Trick(int32 Num, UVerticalBox* Box)
{
	for (int32 R = 0; R < 4; ++R)
	{
		UDGScreen* S = UDGScreen::Make(this, TEXT("WB_TrickList_RankPanel")); if (!S) return; Box->AddChildToVerticalBox(S); FDGCard C; C.Num = Num; C.Rank = R; S->Show(TEXT("NewBadge"), false);
		S->SetText(TEXT("NameText"), FText::Format(INVTEXT("{0} {1}"), FDGData::Text(TEXT("Trick"), FString::Printf(TEXT("SYS_00TRK_%02d_00"), Num)), FDGData::Text(TEXT("Trick"), FString::Printf(TEXT("SYS_00TRK_00_%02d"), R + 1))));
		S->SetText(TEXT("DescriptionText"), FDGData::Text(TEXT("Trick"), FString::Printf(TEXT("SYS_00TRK_%02d_%02d"), Num, R + 1))); S->SetText(TEXT("RequiredAlcoholText"), FText::Format(UIText(TEXT("SYS_05BTN_MNU_051")), FText::AsNumber(C.Need())));
	}
}
void UDGHelpPage::Tick1(float Dt)
{
	if (Age < .2f) { Age += Dt; SetRenderOpacity(FMath::Min(Age / .2f, 1.f)); }
	if (Out >= 0) { Out += Dt; SetRenderOpacity(FMath::Max(0.f, 1 - Out / .2f)); if (Out >= .2f && !bGone) { bGone = true; UI()->Close(this); return; } }
	// the rule's card and OK stand in the middle of the screen together, 24 apart
	UDGScreen* F = Sub(TEXT("SuggestFamRule")), * Ok = Sub(TEXT("OkButton")); UWidget* P = F ? F->W(TEXT("Dialogue")) : nullptr; if (!P || !Ok) return;
	UCanvasPanelSlot* A = Cast<UCanvasPanelSlot>(F->Slot), * B = Cast<UCanvasPanelSlot>(Ok->Slot), * C = Cast<UCanvasPanelSlot>(P->Slot); const float H = P->GetDesiredSize().Y, K = Ok->GetDesiredSize().Y; if (!A || !B || !C || H <= 0 || K <= 0) return;
	const float Half = H / 2 + 12 + K / 2, Up = C->GetPosition().Y - H * C->GetAlignment().Y + Half; FMargin M = A->GetOffsets(); if (FMath::Abs(M.Top + Up) > .5f) { M.Top = -Up; M.Bottom = Up; A->SetOffsets(M); }
	const float Y = K * B->GetAlignment().Y + H - Half + 24; FVector2D Q = B->GetPosition(); if (FMath::Abs(Q.Y - Y) > .5f) { Q.Y = Y; B->SetPosition(Q); }
}

// ---------------------------------------------------------------- score board
void UDGScore::Ready() { if (FJVal V = Var(TEXT("Name"))) SetText(TEXT("TextBlock_Name"), FDGData::TextOf(V)); if (UTextBlock* B = W<UTextBlock>(TEXT("TextBlock_Score"))) B->SetColorAndOpacity(FLinearColor::White); Snap(0, 0); }
void UDGScore::Snap(int32 V, int32 Max) { Value = Goal = V; Each = 0; SetText(TEXT("TextBlock_MAX"), FString::FromInt(Max)); SetText(TEXT("TextBlock_Score"), FString::FromInt(V)); }
void UDGScore::Set(int32 V, int32 Max)
{
	SetText(TEXT("TextBlock_MAX"), FString::FromInt(Max)); if (V == Goal) return;
	Value = Goal; Goal = V; Count = 1; const int32 N = FMath::Abs(Goal - Value); Each = ADGBoard::CountTime(N) / N; Step();
}
void UDGScore::Step()
{
	const bool bUp = Goal > Value; Value += bUp ? 1 : -1; T = 0;
	if (UDGUI* U = GetGameInstance() ? GetGameInstance()->GetSubsystem<UDGUI>() : nullptr) U->SE(*FString::Printf(TEXT("Baccuhs_Number%s_%d"), bUp ? TEXT("Up") : TEXT("Down"), FMath::Min(Count, 9))); ++Count;
	if (OnStep) OnStep(); SetText(TEXT("TextBlock_Score"), FString::FromInt(Value)); if (HasAnim(TEXT("Change"))) Play(TEXT("Change"), nullptr, .50002f / FMath::Max(Each, .01f));
}
void UDGScore::Tick1(float Dt) { if (Each <= 0) return; T += Dt; if (T < Each) return; if (Value == Goal) Each = 0; else Step(); }
ADGBoard::ADGBoard()
{
	PrimaryActorTick.bCanEverTick = true;
	Face = CreateDefaultSubobject<UWidgetComponent>(TEXT("Face")); RootComponent = Face; Face->SetDrawSize(FVector2D(500, 500));
	Face->SetTwoSided(false); Face->SetBlendMode(EWidgetBlendMode::Transparent); Face->SetBackgroundColor(FLinearColor::Transparent); Face->SetCollisionEnabled(ECollisionEnabled::NoCollision); Face->SetCastShadow(false);
	Back = CreateDefaultSubobject<UWidgetComponent>(TEXT("Back")); Back->SetupAttachment(Face); Back->SetAbsolute(true, true, true); Back->SetDrawSize(FVector2D(664, 604));
	Back->SetTwoSided(false); Back->SetBlendMode(EWidgetBlendMode::Transparent); Back->SetBackgroundColor(FLinearColor::Transparent); Back->SetCollisionEnabled(ECollisionEnabled::NoCollision); Back->SetCastShadow(false);
}
void ADGBoard::BeginPlay()
{
	Super::BeginPlay(); if (UMaterialInterface* M = FDGAssets::Mat(TEXT("/Game/DG/Materials/M_DG_Widget.M_DG_Widget"))) { Face->SetMaterial(0, M); Back->SetMaterial(0, M); } Face->SetWidget(UDGScreen::Make(GetGameInstance(), TEXT("WB_MainGame_Board")));
	UDGScreen* B = UDGScreen::Make(GetGameInstance(), TEXT("WB_MainGame_Board_Back")); Back->SetWidget(B);
	if (UDGScreen* D = B ? B->Sub(TEXT("WB_MainGame_Board_Drink")) : nullptr) { D->SetText(TEXT("TextBlock_Name"), FText()); D->SetText(TEXT("TextBlock_Plus"), FText()); }
}
void ADGBoard::Count(int32 FamMax, int32 You) { bAtOnce = true; if (You >= 0) ShownYou = You; Set(Real[0], FamMax >= 0 ? FamMax : Real[1], Real[2], Real[3]); bAtOnce = false; }
void ADGBoard::Preview(int32 V) { Shown = V; ShownYou = -1; Set(Real[0], Real[1], Real[2], Real[3]); }
void ADGBoard::Set(int32 F, int32 FM, int32 Y, int32 YM)
{
	// a board nobody sees, and a fresh start at zero, change at once
	const bool bSnap = IsHidden() || !HasActorBegunPlay() || (F == 0 && Y == 0) || Shown == 0 || bAtOnce;
	Real[0] = F; Real[1] = FM; Real[2] = Y; Real[3] = YM; if (Shown >= 0) F = Y = Shown; if (ShownYou >= 0) Y = ShownYou;
	if (UDGScreen* S = Cast<UDGScreen>(Face->GetWidget())) for (int32 I = 0; I < 2; ++I) if (UDGScore* A = S->W<UDGScore>(I ? TEXT("Score_Player") : TEXT("Score_Fam")))
	{
		if (!A->OnStep) A->OnStep = [W = TWeakObjectPtr<ADGBoard>(this)] { if (W.IsValid()) W->Shake(); };
		if (bSnap) A->Snap(I ? Y : F, I ? YM : FM); else A->Set(I ? Y : F, I ? YM : FM);
	}
	const float P[2] = { FM > 0 ? FMath::Clamp((float)F / FM, 0.f, 1.f) : 0, YM > 0 ? FMath::Clamp((float)Y / YM, 0.f, 1.f) : 0 };
	for (int32 I = 0; I < 2; ++I) if (bSnap) Tube[I].Snap(P[I]); else if (Tube[I].Goal != P[I]) { if (P[I] > Tube[I].Goal) { BurstRate[I] = FMath::Min(BurstRate[I] * FMath::Max(BurstLeft[I], 0.f) + 12, 30.f) / .3f; BurstLeft[I] = .3f; Tube[I].V += .02f; } /* OnLiquidAlcoholByDrink */ Tube[I].Goal = P[I]; Tube[I].Dir = FMath::Sign(Tube[I].X - P[I]); }
}
/** BCS_Board::SloshLiquids: pushes the surface sideways as the camera sees it, every time the other way; knocks in quick succession count a little less. */
void ADGBoard::Shake()
{
	ShakeT = 0; if (!GetWorld()) return; const double Now = GetWorld()->GetTimeSeconds(); FVector Right(-FMath::Sin(.6), FMath::Cos(.6), 0);
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) if (PC->PlayerCameraManager) Right = FRotationMatrix(PC->PlayerCameraManager->GetCameraRotation()).GetUnitAxis(EAxis::Y);
	const FVector2D D = FVector2D(Right.X, Right.Y).GetSafeNormal() * (1.9f * (Now - SloshLast < .5 ? .8f : 1.f) * SloshSign); SloshSign = -SloshSign; SloshLast = Now; for (FLiquid& L : Tube) L.SV += D;
}
void ADGBoard::FLiquid::Step(float Dt, const FVector& P, const FQuat& Q)
{
	if (Dt <= 0) return; FVector2D Want = FVector2D::ZeroVector; float Spin = 0;
	if (bKnown && Dt <= .2f && FVector::Dist(P, At) <= 20 && FMath::RadiansToDegrees(Q.AngularDistance(Rot)) <= 30)
	{
		const FVector2D Was = Move; Move += (FVector2D(P.X - At.X, P.Y - At.Y) / Dt - Move) * (1 - FMath::Exp(-Dt / .07f)); Want = -(Move - Was) / Dt / 981; Spin = Q.AngularDistance(Rot) / Dt;
		if (Want.Size() > .35) Want = Want.GetSafeNormal() * .35;
	}
	else Move = FVector2D::ZeroVector;
	At = P; Rot = Q; bKnown = true; const int32 N = FMath::Clamp(FMath::CeilToInt(Dt * 240), 1, 48); const float H = FMath::Min(Dt, .2f) / N; const float Wf = 2 * PI * 2.5f, Wt = 2 * PI * 1.6f;
	for (int32 I = 0; I < N; ++I)
	{
		const float X0 = X; const FVector2D S0 = S; V += (Wf * Wf * (Goal - X) - 2 * .7f * Wf * V) * H; X += V * H;
		const float O = X - Goal, Cap = .3f / 39.47f; if (FMath::Abs(O) > Cap && (Dir != 0 ? O * Dir < 0 : O * V > 0)) { X = Goal + FMath::Sign(O) * Cap; V = 0; }
		SV += (Wt * Wt * (Want - S) - 2 * .25f * Wt * SV) * H; S += SV * H; if (S.Size() > .35) { S = S.GetSafeNormal() * .35; SV = FVector2D::ZeroVector; }
		Restless = FMath::Clamp(Restless * FMath::Exp(-H / .8f) + ((float)(S - S0).Size() + FMath::Abs(X - X0)), 0.f, 1.f);
	}
	Turned = FMath::Clamp(Turned * FMath::Exp(-Dt / .25f) + Spin * Dt, 0.f, .35f);
}
void ADGBoard::Slide(bool bIn, float Speed) { if (bIn) { SetActorHiddenInGame(false); if (LiftTo < 1) Lift = 0; } LiftTo = bIn; LiftRate = FMath::Max(Speed, .1f) * 2; }
void ADGBoard::Drink(const FString& Picture, const FText& Name)
{
	if (UDGScreen* B = Cast<UDGScreen>(Back->GetWidget())) if (UDGScreen* D = B->Sub(TEXT("WB_MainGame_Board_Drink"))) { D->SetImage(TEXT("Image_67"), Picture); D->SetText(TEXT("TextBlock_Name"), Name); }
	if (!bFront) Flip(); Flip(); // BP_Drink: Front, then the drink, so it goes round again from one bottle to the next
}
void ADGBoard::Tilt(bool bOn) { TiltT = bOn ? 0 : -1; if (bOn && GetGameInstance()) if (UDGUI* U = GetGameInstance()->GetSubsystem<UDGUI>()) U->SE(TEXT("Bodyfall")); }
void ADGBoard::Front() { if (!bFront) Flip(); }
/** BP_Board Rotate: 180 degrees further within a quarter of a second; a turn still under way is finished at once, with its sound. */
void ADGBoard::Flip()
{
	bFront = !bFront; if (SideT < 1) { Side = SideFrom + 180; if (UDGUI* U = GetGameInstance()->GetSubsystem<UDGUI>()) U->SE(TEXT("RotateBoard")); }
	SideFrom = FMath::Fmod(Side, 360.f); Side = SideFrom; SideT = 0;
}
/** BCS_FamTrickGlowSettings as its constructor has them. */
void ADGBoard::GlowBegin()
{
	GlowEnd(); bGlowAct = false; if (Eyes <= 0) return; for (FEye& E : Eye3) E.Wide = 1; bGlow = true; bGlowNew = bFlared = bDimOut = bDimDone = false; GlowT = 0; FlareT = PulseT = PulseNext = GlowStop = -1; Dim = 0;
}
void ADGBoard::Flare(float Strength)
{
	for (FEye& E : Eye3) if (E.bOn) { E.T = E.Flare = E.H = 0; E.T1 = .05f; E.T2 = .35f; E.T3 = 1.15f; E.Power = Strength; E.Wide = .75f; }
	FlareT = 0; PulseT = -1; GlowStop = 1.2f;
}
void ADGBoard::DimStop() { if (bDimDone || bDimOut) return; bDimOut = true; DimT = 0; DimFrom = Dim; if (Dim <= 0) bDimDone = true; }
void ADGBoard::GlowActivate() { if (!bGlow) return; bGlowAct = bFlared = true; PulseNext = -1; Flare(20); DimStop(); }
void ADGBoard::GlowEnd()
{
	if (!bGlow) return; bGlow = false; PulseT = PulseNext = -1; if (!bGlowAct) { GlowStop = FlareT = -1; for (FEye& E : Eye3) E.H = 9; } DimStop();
}
void ADGBoard::GlowTick(float Dt)
{
	if (GlowStop >= 0) GlowStop -= Dt; if (FlareT >= 0 && (FlareT += Dt) >= 1.15f) FlareT = -1; if (PulseT >= 0) PulseT += Dt;
	if (bGlow)
	{
		GlowT += Dt; if (!bFlared && GlowT >= .35f) { bFlared = true; Flare(33); PulseNext = 1.2f; if (UDGUI* U = GetGameInstance()->GetSubsystem<UDGUI>()) U->SE(TEXT("GainTP")); }
		if (PulseNext >= 0 && !bGlowAct && (PulseNext -= Dt) <= 0) { for (FEye& E : Eye3) if (E.bOn) { E.H = 0; E.T1 = .5f; E.T2 = .6f; E.T3 = 1.35f; E.Power = 4; } PulseT = 0; PulseNext = 1.4f; }
	}
	if (bDimDone) return; auto Ease = [](float X) { X = FMath::Clamp(X, 0.f, 1.f); return X * X * (3 - 2 * X); };
	if (bDimOut) { DimT += Dt; Dim = DimFrom * (1 - Ease(DimT / .3f)); if (DimT >= .3f) { Dim = 0; bDimDone = true; } }
	else if (bGlow) { Dim = Ease(GlowT / .2f); if (GlowT >= 1.2f) DimStop(); }
}
/** BP_Board Update Eye Mesh: one eye after another (.1, .3, .5 s) with the sound; each lights up with a halo, and all three together flare once the gauge is full. */
void ADGBoard::EyeTick(float Dt, const FQuat& Q)
{
	GlowTick(Dt); const float Boost = (FlareT >= 0 ? 1 + 1.3f * FMath::Pow(1 - FMath::Min(FlareT / 1.15f, 1.f), 1.5f) : 1) * (bGlow && !bGlowAct && PulseT >= 0 ? 1 + .3f * (1 - FMath::Cos(2 * PI * FMath::Min(PulseT / 1.4f, 1.f))) : 1);
	const int32 Max = EyesHold >= 0 ? EyesHold : FMath::Clamp(dgr::G.gauge + FMath::Max(Shown, 0), 0, 3); if (Max != Eyes) { Eyes = Max; EyeT = 0; EyeStep = 0; } EyeT += Dt;
	for (; EyeStep < 3 && EyeT >= .1f + .2f * EyeStep; ++EyeStep) if (FEye& E = Eye3[EyeStep]; E.bOn != (Eyes > EyeStep))
	{
		E.bOn = !E.bOn; E.T = 0; E.Flare = 9; E.Plain(); if (!IsHidden()) if (UDGUI* U = GetGameInstance()->GetSubsystem<UDGUI>()) U->SE(TEXT("GainTP"));
		if (Eye3[0].bOn && Eye3[1].bOn && Eye3[2].bOn) for (FEye& X : Eye3) { X.T = X.Flare = 0; X.Plain(); }
	}
	APlayerController* PC = GetWorld()->GetFirstPlayerController(); const FVector Eyep = PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector;
	for (FPart& P : Parts) if (P.A.IsValid() && P.Eye >= 0)
	{
		FEye& E = Eye3[P.Eye]; E.T += Dt; E.Flare += Dt; E.H += Dt; if (P.Size <= 0) { P.Scale = P.A->GetActorScale3D(); P.Size = P.A->GetStaticMeshComponent()->Bounds.BoxExtent.X * 2; }
		// M_BoardEye_Stylized: lighting up swells (.85, 1.2, 1.05, 1) and shines (3, 3, 2.5, 1) over .03, .1 and .45 s; going out takes .12 s
		auto Rise = [&E](const float (&V)[4]) { if (E.T < .03f) return FMath::Lerp(V[0], V[1], 1 - FMath::Cube(1 - E.T / .03f)); if (E.T < .1f) return FMath::Lerp(V[1], V[2], (1 - FMath::Exp(-4 * (E.T - .03f) / .07f)) * 1.018657f); if (E.T < .45f) return FMath::Lerp(V[2], V[3], 1 - FMath::Square(1 - (E.T - .1f) / .35f)); return V[3]; };
		static const float Sz[4] = { .85f, 1.2f, 1.05f, 1 }, Em[4] = { 3, 3, 2.5f, 1 }, Wh[4] = { .1f, .05f, .05f, 0 }; float K, Glow = 1, White = 0;
		if (E.bOn) { K = Rise(Sz); Glow = Rise(Em); White = Rise(Wh); }
		else { const float X = FMath::Min(E.T / .12f, 1.f); K = X < .3333f ? 1 - .1f * FMath::Square(3 * X) : .9f - .9f * FMath::Square((X - .3333f) * 1.5f); Glow = X < .3333f ? 1 - .45f * FMath::Square(3 * X) : .55f - .55f * FMath::Square((X - .3333f) * 1.5f); }
		if (!EyeMat[P.Eye]) EyeMat[P.Eye] = FDGAssets::Fill(P.A->GetStaticMeshComponent()->CreateAndSetMaterialInstanceDynamic(0));
		if (EyeMat[P.Eye]) { EyeMat[P.Eye]->SetScalarParameterValue(TEXT("Emis"), Glow * Boost); EyeMat[P.Eye]->SetScalarParameterValue(TEXT("White"), White); }
		P.A->SetActorHiddenInGame(IsHidden() || K <= .01f); P.A->SetActorScale3D(P.Scale * FMath::Max(K, .01f));
		TObjectPtr<UStaticMeshComponent>& H = Halo[P.Eye];
		if (!H)
		{
			H = NewObject<UStaticMeshComponent>(this); H->SetupAttachment(RootComponent); H->SetAbsolute(true, true, true); H->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"))); H->SetCollisionEnabled(ECollisionEnabled::NoCollision); H->SetCastShadow(false); H->RegisterComponent();
			if (UMaterialInterface* M = FDGAssets::Mat(TEXT("/Game/DG/Materials/M_DG_EyeHalo.M_DG_EyeHalo"))) { H->SetMaterial(0, M); HaloMat[P.Eye] = FDGAssets::Fill(H->CreateAndSetMaterialInstanceDynamic(0)); }
		}
		const bool bShow = !IsHidden() && E.bOn && HaloMat[P.Eye] && (E.H < E.T3 + .05f || E.Flare < .5f); H->SetVisibility(bShow); if (!bShow) continue;
		const FVector At = P.A->GetActorLocation(), Dir = (Eyep - At).GetSafeNormal(); H->SetWorldLocationAndRotation(At + Dir * 6, FRotationMatrix::MakeFromZY(Dir, FVector::UpVector).ToQuat()); H->SetWorldScale3D(FVector(P.Size * 25 * E.Wide / 100));
		HaloMat[P.Eye]->SetScalarParameterValue(TEXT("Age"), E.H); HaloMat[P.Eye]->SetScalarParameterValue(TEXT("T1"), E.T1); HaloMat[P.Eye]->SetScalarParameterValue(TEXT("T2"), E.T2); HaloMat[P.Eye]->SetScalarParameterValue(TEXT("T3"), E.T3); HaloMat[P.Eye]->SetScalarParameterValue(TEXT("Power"), E.Power); HaloMat[P.Eye]->SetScalarParameterValue(TEXT("Flare"), E.Flare);
	}
}
/** One a second and four more for a full tube; every drink adds twelve (30 at most) within .3 s. */
void ADGBoard::Bubbles(int32 I, float Dt, float Tall, const FQuat& Q, const FVector& Slope)
{
	static const int32 Max = 48; const float Fill = Tall / 39.47f; TArray<FBubble>& B = Bub[I]; const FVector O = Liquid[I]->GetActorLocation(); FVector2D Vw(1, 0);
	if (const APlayerController* PC = GetWorld()->GetFirstPlayerController()) if (PC->PlayerCameraManager) { const FVector V = Q.UnrotateVector(PC->PlayerCameraManager->GetCameraLocation() - O); Vw = FVector2D(V.X + 1e-5, V.Y).GetSafeNormal(); }
	if (Tall <= .05f) { B.Reset(); BurstLeft[I] = 0; } else { BubDue[I] += Dt * (1 + 4 * Fill); if (BurstLeft[I] > 0) { BurstLeft[I] -= Dt; BubDue[I] += Dt * BurstRate[I]; } }
	auto Rnd = [](float L, float H) { return FMath::FRandRange(L, H); };
	for (; BubDue[I] >= 1; --BubDue[I]) if (B.Num() < Max && Tall > .05f)
	{
		const bool bBurst = BurstLeft[I] > 0; B.Add({ bBurst ? Rnd(.3f, FMath::Min(2.5f, FMath::Max(Tall - .6f, .3f))) : Rnd(.2f, FMath::Max(Tall - .4f, .2f)), bBurst ? Rnd(-.5f, .5f) : Rnd(-.6f, .6f), Rnd(0, 6.2832f), bBurst ? Rnd(.46f, .56f) : Rnd(.36f, .44f), bBurst ? Rnd(7, 11) : Rnd(3, 6), Rnd(12.566f, 18.85f), 0 });
	}
	while (BubMesh.Num() < Max * 2)
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this); C->SetupAttachment(RootComponent); C->SetUsingAbsoluteLocation(true); C->SetUsingAbsoluteRotation(true); C->SetUsingAbsoluteScale(true); C->RegisterComponent(); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(false);
		C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"))); C->SetMaterial(0, FDGAssets::Mat(TEXT("/Game/DG/Materials/M_DG_Bubble.M_DG_Bubble"))); C->SetVisibility(false); BubMesh.Add(C);
	}
	const FQuat Turned = FRotationMatrix::MakeFromZX(Q.RotateVector(FVector(Vw.X, Vw.Y, 0)), Q.GetUpVector()).ToQuat();
	for (int32 K = 0; K < B.Num();)
	{
		FBubble& X = B[K]; X.Age += Dt; X.Z += X.Rise * Dt; const float U = FMath::Clamp(.04f * FMath::Sin(X.Wobble * X.Age + X.Phase) + X.U, -.95f, .95f), S = FMath::Sqrt(1 - U * U), R = 1.06f; const FVector2D P(R * (S * Vw.X - U * Vw.Y), R * (S * Vw.Y + U * Vw.X));
		if (X.Age > 20 || X.Z > Slope.X * P.X + Slope.Y * P.Y + Tall - .45f) { B.RemoveAt(K); continue; }
		UStaticMeshComponent* C = BubMesh[I * Max + K]; C->SetWorldLocationAndRotation(O + Q.RotateVector(FVector(P.X + .2f * Vw.X, P.Y + .2f * Vw.Y, X.Z)), Turned); C->SetWorldScale3D(FVector(X.Size * (1 + .05f * FMath::Min(X.Age * .25f, 1.f)) / 100)); C->SetVisibility(true); ++K;
	}
	for (int32 K = B.Num(); K < Max; ++K) if (BubMesh[I * Max + K]->IsVisible()) BubMesh[I * Max + K]->SetVisibility(false);
}
void ADGBoard::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!Parts.Num())
	{
		Home = GetActorLocation(); static const TCHAR* E[] = { TEXT("Eye.Right"), TEXT("Eye.Left"), TEXT("Eye.Center") };
		for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It) if (It->ActorHasTag(TEXT("BoardPart"))) { int32 Eye = -1; for (int32 I = 0; I < 3; ++I) if (It->ActorHasTag(E[I])) Eye = I; Parts.Add({ *It, It->GetActorLocation(), Eye, It->GetActorQuat() }); }
	}
	Lift = FMath::FInterpConstantTo(Lift, LiftTo, Dt, LiftRate); if (Lift <= 0 && LiftTo <= 0 && !IsHidden()) SetActorHiddenInGame(true);
	const float L = FMath::Clamp(Lift, 0.f, 1.f), Es = L < .5f ? 2 * L * L : 1 - 2 * (1 - L) * (1 - L); const FVector Up(0, 0, 200 * (1 - Es)); if (SideT < 1) { SideT = FMath::Min(1.f, SideT + Dt * 4); Side = SideFrom + 180 * SideT; }
	// everything hangs on the board itself and turns around its middle; a knock lifts it a little and nods it three times
	ShakeT += Dt; const float Nod = ShakeT <= .4f ? -3 * FMath::Max(FMath::Sin(47.1239f * ShakeT), 0.f) : 0; float Hop = 0;
	{ static const float K[4][2] = { { 0, 0 }, { .0823f, .1851f }, { .1191f, -.0890f }, { .2f, 0 } }; for (int32 I = 0; I < 3; ++I) if (ShakeT >= K[I][0] && ShakeT < K[I + 1][0]) Hop = FMath::Lerp(K[I][1], K[I + 1][1], (ShakeT - K[I][0]) / (K[I + 1][0] - K[I][0])); }
	float Lean = 0; if (TiltT >= 0) { TiltT += Dt; const float K = FMath::Clamp(TiltT / .18f, 0.f, 1.f); Lean = -15 * (K >= 1 ? 1 : FMath::Sin(K * PI) * .25f * K + 1 - (1 - K) * (1 - K) * (1 - K)); }
	const FVector Pivot(71.064, -170.884, 170); const FQuat Full = FRotator(0, Yaw + Side, 0).Quaternion() * FRotator(Nod + Lean, 0, 0).Quaternion(), Q = Full * FRotator(0, -35, 0).Quaternion(); auto Place = [&](const FVector& At) { return Pivot + Q.RotateVector(At - Pivot) + Up + FVector(0, 0, Hop); };
	SetActorLocationAndRotation(Place(Home), Q * FRotator(0, 125, 0).Quaternion()); Back->SetWorldLocationAndRotation(Place(FVector(72.211, -172.522, 170)), Q * FRotator(0, -55, 0).Quaternion()); Back->SetWorldScale3D(FVector(.046875));
	for (FPart& P : Parts) if (P.A.IsValid()) { P.A->SetActorLocationAndRotation(Place(P.At), Q * P.Rot); P.A->SetActorHiddenInGame(IsHidden()); }
	EyeTick(Dt, Q);
	for (int32 I = 0; I < 2; ++I)
	{
		if (!IsValid(Liquid[I]))
		{
			for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It) if (It->ActorHasTag(I ? TEXT("Liquid.You") : TEXT("Liquid.Femme"))) Liquid[I] = *It;
			if (!IsValid(Liquid[I])) continue; Mat[I] = FDGAssets::Fill(Liquid[I]->GetStaticMeshComponent()->CreateAndSetMaterialInstanceDynamic(0));
		}
		if (IsHidden()) Tube[I].Snap(Tube[I].Goal); const FQuat LQ = Liquid[I]->GetActorQuat(); Tube[I].Step(Dt, Liquid[I]->GetActorLocation() + LQ.RotateVector(FVector(0, 0, 19.735)), LQ);
		const float Tall = FMath::Clamp(Tube[I].X * 39.47f, 0.f, 40.97f), Low = FMath::Clamp(Tall * .5f, 0.f, 1.f); Liquid[I]->SetActorHiddenInGame(IsHidden() || Tall <= .05f);
		if (!Mat[I]) continue; const FVector Nl = LQ.UnrotateVector(FVector(-Tube[I].S.X, -Tube[I].S.Y, 1).GetSafeNormal()); const double K = Low / FMath::Max(Nl.Z, .3);
		Mat[I]->SetScalarParameterValue(TEXT("Surf"), Tall); Mat[I]->SetScalarParameterValue(TEXT("Wave"), FMath::Lerp(.04f, .14f, FMath::Max(Tube[I].Restless, Tube[I].Turned))); Mat[I]->SetScalarParameterValue(TEXT("SlopeX"), -Nl.X / FMath::Max(Nl.Z, .3)); Mat[I]->SetScalarParameterValue(TEXT("SlopeY"), -Nl.Y / FMath::Max(Nl.Z, .3)); Bubbles(I, Dt, IsHidden() ? 0 : Tall, LQ, FVector(-Nl.X * K, -Nl.Y * K, 0));
	}
}
