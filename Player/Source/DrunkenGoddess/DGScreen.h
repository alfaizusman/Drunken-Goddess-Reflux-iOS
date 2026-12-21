// One of the original game's screens, built at run time from its own layout data (Content/Data/UI/WB_*.json).
#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "DGData.h"
#include "DGScreen.generated.h"

class UDGScreen; class UDGUI; class UMediaPlayer; class UMediaTexture; class UImage; class UMaterialInstanceDynamic;

/** Button that knows its screen; "navigated" = chosen with keys, pad or mouse, drawn in its hovered look. */
UCLASS()
class UDGButton : public UButton
{
	GENERATED_BODY()
public:
	TWeakObjectPtr<UDGScreen> Screen;
	TFunction<void()> OnPress, OnFocusGained, OnFocusLost;
	/** Left/right while this is chosen; return true if used. */
	TFunction<bool(int32)> OnStep;
	bool bNavigable = true, bNavigated = false;
	/** Hands and cards: no longer chosen once the mouse has left them. */
	bool bDrops = false;
	FString SoundClick, SoundFocus;
	void Setup(UDGScreen* S);
	void SetBase(const FButtonStyle& S);
	void SetNavigated(bool b);
	const FButtonStyle& Base() const { return BaseStyle; }
	void Press();
private:
	UPROPERTY() FButtonStyle BaseStyle; bool bBase = false; // a UPROPERTY, or its pictures are cleaned away after a minute
	UFUNCTION() void HClicked();
	UFUNCTION() void HHovered();
	UFUNCTION() void HUnhovered();
};

/** Text that shrinks to the room it has (the original's BCS_FitTextBlock). */
UCLASS()
class UDGFitText : public UTextBlock
{
	GENERATED_BODY()
public:
	UPROPERTY() float MinScale = 0.5f;
	UPROPERTY() float NoWrapMinScale = 0.5f;
	UPROPERTY() TArray<FString> NoWrapPreferredLanguages;
	float FullSize = 0;
	void Fit();
};

/** The key or pad button for an action, drawn with the original's prompt font. */
UCLASS()
class UDGGlyph : public UTextBlock
{
	GENERATED_BODY()
public:
	UPROPERTY() int32 Action = 0;
	void Refresh();
};

USTRUCT()
struct FDGMovie
{
	GENERATED_BODY()
	UPROPERTY() TObjectPtr<UMediaPlayer> Player;
	UPROPERTY() TObjectPtr<UMediaTexture> Texture;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Mat;
	UPROPERTY() TObjectPtr<UImage> Image;
	float Age = 0; bool bEnded = false; TFunction<void()> OnEnd;
};

UCLASS()
class UDGScreen : public UUserWidget
{
	GENERATED_BODY()
public:
	/** Make a screen; the right C++ class for it is picked by name. */
	static UDGScreen* Make(UObject* Owner, const FString& Name, const FJObj& Overrides = nullptr);
	static void Register(const FString& Name, UClass* C);

	FString Name;
	/** Values the original's Blueprint had, with this copy's own values on top. */
	FJObj Vars;
	FJVal Var(const FString& N) const { return Vars ? Vars->TryGetField(N) : nullptr; }
	float VarF(const FString& N, float Def = 0) const { double d = Def; if (FJVal V = Var(N)) V->TryGetNumber(d); return d; }
	bool VarB(const FString& N, bool Def = false) const { FJVal V = Var(N); if (!V) return Def; bool b; return V->TryGetBool(b) ? b : V->AsNumber() != 0; }

	template<class T = UWidget> T* W(const TCHAR* N) const { const TObjectPtr<UWidget>* F = ByName.Find(N); return F ? Cast<T>(F->Get()) : nullptr; }
	UDGScreen* Sub(const TCHAR* N) const { return W<UDGScreen>(N); }
	void SetText(const TCHAR* N, const FText& T);
	void SetText(const TCHAR* N, const FString& T) { SetText(N, FText::FromString(T)); }
	void SetLoc(UTextBlock* B, const FString& Table, const FString& Key);
	void SetLoc(const TCHAR* N, const FString& Table, const FString& Key) { SetLoc(W<UTextBlock>(N), Table, Key); }
	void Show(const TCHAR* N, bool b, ESlateVisibility On = ESlateVisibility::SelfHitTestInvisible);
	void SetImage(const TCHAR* N, const FString& AssetPath, bool bKeepSize = true);

	/** The button of a button-like screen (WB_UINavButton_..., rows), or the named button / button-like child. */
	UDGButton* Btn(const TCHAR* N = nullptr) const;
	void OnClick(const TCHAR* N, TFunction<void()> Fn);

	// animations
	void Play(const FString& Anim, TFunction<void()> Done = nullptr, float Speed = 1, bool bReverse = false, int32 Loops = 1);
	void Stop(const FString& Anim);
	/** Moves a running animation to a later second. */
	void From(const FString& Anim, float Sec) { for (FPlay& P : Playing) if (P.Name == Anim) P.T = Sec; }
	bool HasAnim(const FString& Anim) const { return Anims.Contains(Anim); }
	/** Put the screen in the state an animation has at a time. */
	void Pose(const FString& Anim, float T);

	// movies shown on one of the pictures
	FDGMovie* Movie(const TCHAR* ImageName, const FString& FileUnderMovies, bool bLoop, bool bChroma = false, TFunction<void()> OnEnd = nullptr);
	void StopMovies();

	// keyboard / pad
	virtual bool OnKey(const FKey& K) { return false; }
	virtual void OnBack() {}
	void Buttons(TArray<UDGButton*>& Out) const;
	void Navigate(int32 DX, int32 DY);
	void Focus(UDGButton* B, bool bQuiet = false);
	UDGButton* Focused() const { return Current.Get(); }
	virtual UDGButton* FirstFocus() { return nullptr; }

	/** Called once everything is built. */
	virtual void Ready() {}
	virtual void Tick1(float Dt) {}
	virtual void LanguageChanged() {}
	void RefreshTexts();
	UDGUI* UI() const;
	UDGScreen* Top();
	/** Make a screen and put it into one of this screen's panels. */
	UDGScreen* AddScreen(const TCHAR* Panel, const FString& Name);
	/** Build a widget described in layout data, into Parent (null: as the root). */
	UWidget* Add(const FJObj& Node, UPanelWidget* Parent);
	float Age = 0;
protected:
	virtual void NativeTick(const FGeometry& G, float Dt) override;
	virtual void NativeDestruct() override;
private:
	void Build(const FString& InName, const FJObj& Overrides);
	void BlueprintSetup();
	void Register(UWidget* X, const FJObj& Props);
	struct FPlay { FString Name; float T, Len, Speed; bool bRev; int32 Loops; TFunction<void()> Done; };
	TArray<FPlay> Playing;
	TMap<FString, FJObj> Anims;
	struct FLoc { TWeakObjectPtr<UTextBlock> B; FString T, K; };
	TArray<FLoc> Locs;
	TWeakObjectPtr<UDGButton> Current;
	UPROPERTY() TMap<FString, TObjectPtr<UWidget>> ByName;
	UPROPERTY() TArray<TObjectPtr<UDGScreen>> Children;
	UPROPERTY() TArray<FDGMovie> Movies;
	TArray<TWeakObjectPtr<UDGFitText>> Fits;
	friend class UDGUI; friend class UDGOptionList; friend class UDGTips;
};
