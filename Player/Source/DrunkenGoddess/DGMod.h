// The test menu (M or F1): flying, walking through walls, jumping to any part of the game and changing its state.
#pragma once
#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "Containers/Ticker.h"
class UDGDirector; class UDGUI; class SWidget; class SVerticalBox;

struct FDGMod
{
	static FDGMod& Get();
	void Init(UDGUI* U); void Exit();
	/** A key pressed; true if it was used here. */
	bool Key(const FKey& K, bool bRepeat);
	bool Wheel(float Delta);
	bool Open() const { return Panel.IsValid(); }
	bool FreeCam() const { return bCam; }
	/** The game itself gets no keys and no clicks. */
	bool Busy() const { return Open() || bCam; }
	/** Which way the movement keys point, 0 to 1 long; the walker and the free camera both fly with it. */
	FVector Drive(const FRotator& View) const;

	bool bFly = false, bNoclip = false, bCam = false; float FlySpeed = 400; FVector CamAt = FVector::ZeroVector; FRotator CamRot = FRotator::ZeroRotator;
	/** Something was changed here that did not happen in play (it is saved like the rest unless safe mode is on). */
	bool bDirty = false;
	/** Safe mode (in the settings save): nothing is saved, so changes made here stay out of the save; "Save now" still saves. */
	bool bSafe = false; void Safe(bool b);
	bool bSober = false, bReveal = false, bHideHud = false, bInfo = false, bLook = true, bCel = true, bFog = true, bDrunk = true; int32 LookLevel = 0;
	/** 1 you win, 2 you lose, 3 a draw, 4 you win with an overkill: the next match is over before it begins. */
	int32 Result = 0; bool bScript = false;
	/** "Remove test menu": gone (keys, T button) until the app starts again. */
	static float Scale(); bool bKilled = false;
private:
	TWeakObjectPtr<UDGUI> UI; TSharedPtr<SWidget> Panel, Info; FTSTicker::FDelegateHandle Ticker; int32 Tab = 0, CardRank = 0; float Time = 1, Fps = 60; FString Note;
	UDGDirector* D() const;
	bool Tick(float Dt); void Show(bool b); void Build(); void Frozen(float T);
	/** Makes sure there is a game to change, then the part of it named by Next (UDGDirector::ENext) starts. */
	void Ready(); void Start(int32 Next); void Walk(bool bWin); void Script(const FString& Name); void Place(const FVector& At, float Yaw, bool bRoom); void Changed(); void OwnSave(); void SaveNow();
	void PageMove(TSharedRef<SVerticalBox> B); void PageMatch(TSharedRef<SVerticalBox> B); void PageItems(TSharedRef<SVerticalBox> B); void PageStory(TSharedRef<SVerticalBox> B); void PageLook(TSharedRef<SVerticalBox> B); void PageSaves(TSharedRef<SVerticalBox> B); FString Doomed;
	void PageScripts(TSharedRef<SVerticalBox> B); bool LuaOk(); FString Code; bool bLuaWarnShown = false; TWeakPtr<class SScrollBox> LuaOut; /* weak: a widget kept past the end of Slate hangs the app as it quits */
};
