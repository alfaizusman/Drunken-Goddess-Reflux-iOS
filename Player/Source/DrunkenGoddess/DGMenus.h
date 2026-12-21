// Behaviour of each menu screen (the layouts themselves come from the original's data).
#pragma once
#include "CoreMinimal.h"
#include "Engine/DPICustomScalingRule.h"
#include "DGScreen.h"
#include "DGMenus.generated.h"

void DGRegisterMenus();

/** Same scale as the original: 1920x1080, whichever side is shorter. */
UCLASS() class UDGScalingRule : public UDPICustomScalingRule { GENERATED_BODY() public: virtual float GetDPIScaleBasedOnSize(FIntPoint S) const override { return S.X > 0 && S.Y > 0 ? FMath::Min(S.Y / 1080.f, S.X / 1920.f) : 1.f; } };

/** Subtitles: letters appear one by one, then the line fades. */
UCLASS() class UDGDialogue : public UDGScreen
{
	GENERATED_BODY()
public:
	virtual void Ready() override; virtual void Tick1(float Dt) override;
	/** Hold: seconds it stays after the last letter (-1: until Hide or the next line). */
	void Say(const FText& T, float Hold = 1.5f, TFunction<void()> Done = nullptr);
	void Hide(); void Complete(); /** @VoiceSyncDialogue: a letter every .1 s whatever the setting says, because the script times it to a recording. */ bool bStandard = false;
	bool Typing() const { return Shown < Len; } /** WB_MainGame_DialogueText, On FinishRead: the line counts as over a second after its last letter. */ bool Read() const { return Shown >= Len && T >= 1; }
private:
	FString Goal, L0, L1; int32 Shown = 0, Len = 0; float T = 0, Stay = 0; bool bOn = false, bTwo = false; TFunction<void()> OnDone;
	void Put();
};

UCLASS() class UDGLanguageSelect : public UDGScreen { GENERATED_BODY() public: virtual void Ready() override; virtual UDGButton* FirstFocus() override; private: int32 Chosen = 0; UPROPERTY() TArray<TObjectPtr<UDGScreen>> Choices; void Mark(); };
UCLASS() class UDGBoot : public UDGScreen { GENERATED_BODY() public: virtual void Ready() override; virtual bool OnKey(const FKey& K) override; private: int32 Phase = 0; void Logo(); void Finish(); };
UCLASS() class UDGTitle : public UDGScreen { GENERATED_BODY() public: virtual void Ready() override; virtual UDGButton* FirstFocus() override; virtual void LanguageChanged() override; virtual void Tick1(float Dt) override; private: void StartGame(bool bNew); TWeakObjectPtr<UDGScreen> Asking; };
UCLASS() class UDGConfirm : public UDGScreen { GENERATED_BODY() public: TFunction<void(bool)> Answer; virtual void Ready() override; virtual void OnBack() override { Give(false); } void Give(bool b); };
UCLASS() class UDGTutorial : public UDGScreen { GENERATED_BODY() public: TFunction<void()> Done; virtual void Ready() override; virtual void OnBack() override; virtual void Tick1(float Dt) override; private: float Out = -1; bool bGone = false; };

UCLASS() class UDGOptionRow : public UDGScreen { GENERATED_BODY() public: int32 Item = 0; TWeakObjectPtr<class UDGSettingMenu> Menu; void Bind(UDGSettingMenu* M); void Refresh(); };
UCLASS() class UDGVolumeRow : public UDGScreen
{
	GENERATED_BODY()
public:
	int32 Item = 5; float Min = 0, Max = 100, Step = 5; TWeakObjectPtr<class UDGSettingMenu> Menu;
	void Bind(UDGSettingMenu* M); void Refresh(); void Set(float V);
	UFUNCTION() void Slid(float V);
};
UCLASS() class UDGSettingMenu : public UDGScreen
{
	GENERATED_BODY()
public:
	TArray<int32> Pending; FString Lang; TFunction<void()> Closed;
	virtual void Ready() override; virtual void OnBack() override; virtual bool OnKey(const FKey& K) override; virtual void LanguageChanged() override;
	void SetTab(int32 T); void Changed(); bool Dirty() const;
	TArray<FText> Options(int32 Item) const;
	void Drop(UDGOptionRow* Row);
private:
	int32 Tab = 0; UPROPERTY() TArray<TObjectPtr<UDGScreen>> Rows; UPROPERTY() TArray<TObjectPtr<UDGScreen>> Langs;
	void Defaults();
};
UCLASS() class UDGOptionList : public UDGScreen { GENERATED_BODY() public: void Fill(UDGOptionRow* Row, const TArray<FText>& T, int32 Sel, TFunction<void(int32)> Pick); virtual void OnBack() override; virtual void Tick1(float Dt) override; private: TWeakObjectPtr<UDGOptionRow> At; };

UCLASS() class UDGCredits : public UDGScreen
{
	GENERATED_BODY()
public:
	virtual void Ready() override; virtual void Tick1(float Dt) override; virtual void OnBack() override;
	UFUNCTION() void Slid(float V);
protected:
	virtual FString Data() const { return TEXT("DA_StaffRoll"); }
	UPROPERTY() TObjectPtr<class UCanvasPanel> Area; UPROPERTY() TObjectPtr<class UVerticalBox> Roll; float Pos = 0, Wait = 1.5f; int32 Hold = 0;
};
/** The roll that runs by itself after an ending. */
UCLASS() class UDGStaffRoll : public UDGCredits { GENERATED_BODY() public: static inline FString Asset; virtual void Ready() override; virtual void Tick1(float Dt) override; virtual void OnBack() override; bool bDone = false; protected: virtual FString Data() const override { return Asset; } double Dur = 120, Hold1 = 3, Age = 0; };
UCLASS() class UDGGauge : public UDGScreen { GENERATED_BODY() public: void Init(int32 XP, int32 Level, int32 Difficulty); };
UCLASS() class UDGCoin : public UDGScreen { GENERATED_BODY() public: virtual void Ready() override; void Set(int32 N, bool bAnimate = false); /** WB_Coin Start / End: slides in from the left, and out again at twice the speed once the counting is over. */ void Slide(bool bIn); private: int32 Value = 0, Goal = 0, Step = 1; float T = 0; bool bShown = false, bEndAfter = false; virtual void Tick1(float Dt) override; };
/** Slides the coin panel of a screen in or out. */
void DGCoinPanel(UDGScreen* Host, bool bIn);
UCLASS() class UDGDifficulty : public UDGScreen { GENERATED_BODY() public: TFunction<void(int32)> Picked; virtual void Ready() override; virtual void OnBack() override; virtual UDGButton* FirstFocus() override; private: int32 Sel = 0; void Choose(int32 D); };
USTRUCT() struct FDGSoulShown { GENERATED_BODY() FText Name, Text; UPROPERTY() TArray<TObjectPtr<class UTexture2D>> Frames; };
/** A screen with your four values and the souls of the last search (the pause menu, and what a soul did). */
UCLASS() class UDGSoulScreen : public UDGScreen { GENERATED_BODY() public: virtual void Ready() override; virtual void Tick1(float Dt) override; UPROPERTY() TArray<FDGSoulShown> Souls; TArray<TWeakObjectPtr<UImage>> Ghosts; virtual UDGButton* FirstFocus() override; };
UCLASS() class UDGGameMenu : public UDGSoulScreen { GENERATED_BODY() public: virtual void Ready() override; virtual void OnBack() override; virtual UDGButton* FirstFocus() override; private: bool bLeaving = false; void Leave(TFunction<void()> Then); };
/** The ten cards; as WB_SoulTrickResult, after a soul that changed some: opened on the first of those (First), left with OK. */
UCLASS() class UDGTrickList : public UDGScreen { GENERATED_BODY() public: virtual void Ready() override; virtual void Tick1(float Dt) override; virtual UDGButton* FirstFocus() override; virtual void OnBack() override; int32 First = 1; private: struct FGrow { TWeakObjectPtr<UWidget> Body; float From = 1, End = 1, Now = 1, T = 0; void To(float V) { From = Now; End = V; T = 0; } }; FGrow Grow[10]; bool bResult = false; void Bars(); int32 OpenCard = 0; void Ranks(int32 Card); void CloseRanks(); };
UCLASS() class UDGTips : public UDGScreen { GENERATED_BODY() public: virtual void Ready() override; virtual UDGButton* FirstFocus() override; virtual void OnBack() override; virtual bool OnKey(const FKey& K) override; private: int32 Page = 0; void Fill(); int32 Pages() const; };
UCLASS() class UDGMainGame : public UDGScreen { GENERATED_BODY() public: virtual void Ready() override; virtual void OnBack() override; };
