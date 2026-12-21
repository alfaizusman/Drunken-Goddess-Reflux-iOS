// Runs the game's screens: boot, title, menus. Also sound, settings and the save.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/SaveGame.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "DGScreen.h"
#include "DGUI.generated.h"

class UAudioComponent; class UMediaSoundComponent; class UMediaPlayer;

/** Numbers of the settings rows, as in the original. */
enum class EDGSet : uint8 { Quality, WindowMode, Resolution, FrameRate, TextSpeed, VolMaster, VolBGM, VolSE, VolVoice, Language, LookSensitivity, LookInvert, Keyboard, SpecialEffect, SearchFOV, SearchSpeed, Num };

UCLASS()
class UDGSettings : public USaveGame
{
	GENERATED_BODY()
public:
	UPROPERTY() TArray<int32> V;
	UPROPERTY() FString Language;
	/** 1: a phone's settings got the lighter defaults of 2026-12-15 once. */
	UPROPERTY() int32 PhoneTune = 0;
	/** Reflux iOS: 2 once an iPhone or iPad got the iOS defaults (60 a second; high quality and 1080 lines unless it has 4 GB or less). 1: from builds whose low-memory test misread iOS. */
	UPROPERTY() int32 IosTune = 0;
	/** The low-memory mode (FDGAssets::Low): 0 by itself, 1 on, 2 off; and 1 once it has set the lighter resolution. */
	UPROPERTY() int32 LowMemory = 0; UPROPERTY() int32 LowTune = 0;
	/** The test menu's saves: their names, and which one is in "Progress" (being played). The others wait in "Progress_<name>". */
	UPROPERTY() TArray<FString> Saves;
	UPROPERTY() FString ActiveSave;
	/** The test menu's safe mode: nothing is saved while it is on. */
	UPROPERTY() bool bModSafe = false;
	/** The warning before the first Lua script was seen. */
	UPROPERTY() bool bLuaWarned = false;
	static TArray<int32> Defaults();
};

/** Everything that is kept between sessions. */
UCLASS()
class UDGProgress : public USaveGame
{
	GENERATED_BODY()
public:
	UPROPERTY() bool bStarted = false;
	UPROPERTY() int32 Difficulty = 0;
	UPROPERTY() int32 Level = 1;
	UPROPERTY() int32 TotalXP = 0;
	UPROPERTY() int32 Coins = 0;
	UPROPERTY() int32 GameLevel = 1;
	UPROPERTY() int32 Round = 1;
	UPROPERTY() bool bChallengeUnlocked = false;
	UPROPERTY() bool bChallengeSeen = false;
	UPROPERTY() TMap<int32, int32> SeenRanks;   // card number -> how many of its ranks have been looked at
	/** The rules of the toast have been explained once. */
	UPROPERTY() bool bFirstHelp = false;
	UPROPERTY() TArray<FString> Tips;
	UPROPERTY() TArray<FString> ReadTips;
	UPROPERTY() TArray<FString> Souls;
	UPROPERTY() TArray<int32> Endings;
	/** The running game (game_t), and the run of 99 rounds beside it. */
	UPROPERTY() TArray<uint8> Run;
	UPROPERTY() TArray<uint8> RunChallenge;
	int32 Stat(const TCHAR* Column, int32 AtLevel = 0) const;
	static int32 MaxLevel();
	/** XP needed in total to reach a level. */
	static int32 XPFor(int32 Level, int32 Difficulty);
	static int32 LevelAt(int32 XP, int32 Difficulty);
};

UCLASS()
class UDGUI : public UGameInstanceSubsystem
{
	GENERATED_BODY()
public:
	virtual void Initialize(FSubsystemCollectionBase& C) override;
	virtual void Deinitialize() override;
	/** The level is up: show the first screen (or the one asked for with -DGScreen=). */
	void Begin();

	// screens
	UDGScreen* Open(const FString& Name, int32 Z = 0, const FJObj& Vars = nullptr);
	void Close(UDGScreen* S);
	UDGScreen* Front() const { return Stack.Num() ? Stack.Last().Get() : nullptr; } /** A screen that stays to fade away but is no longer the one in front. */ void Unstack(UDGScreen* S) { Stack.Remove(S); }
	void CloseAll();
	void Confirm(const FString& Table, const FString& Key, TFunction<void(bool)> Answer);
	void Tutorial(const FText& Title, const FText& Body, TFunction<void()> Done = nullptr);
	void LockInput(bool b) { bLocked = b; }
	/** Keys held down and sticks, for walking. */
	TSet<FKey> Held; TMap<FKey, float> Sticks; float Axis(const FKey& K) const { const float V = Sticks.FindRef(K); return FMath::Abs(V) < .15f ? 0 : V; }
	/** Hides and captures the mouse while walking. */
	void Mouse(); double CaptureT = 0; FVector2D Moved = FVector2D::ZeroVector; /* mouse travel since the walker last took it */ bool Captured() const { return bCaptured; }
	class UDGDirector* Director() const;
	bool InputLocked() const { return bLocked; }
	bool HandleKey(const FKey& K, bool bRepeat);
	void After(float Sec, TFunction<void()> Fn);
	/** Hide the bar while a full screen covers it. */
	void ShowWorld(bool b);

	// flow
	void GoLanguage(); void GoBoot(); void GoTitle(); void GoBar(); void Play(bool bNew);

	// sound
	void SE(const TCHAR* Name, float Volume = 1);
	void SE(const FString& Name, float Volume = 1) { SE(*Name, Volume); }
	/** Music as in BCS_AudioSubsystem: a base tune (title, search, match) and above it an event tune that a script plays; when that one goes, the base tune comes back.
	    BGM: a new base tune and no event tune. bKeep: it takes over at the place where the last one was (the three match tunes of a level fit on each other). */
	void BGM(const TCHAR* Name, float FadeIn = 1); void BaseBGM(const FString& Name, float FadeIn, float FadeOut, bool bKeep);
	void EventBGM(const FString& Name, float FadeIn, float FadeOut, bool bLoop, uint32 Owner); void EventBGMEnd(float FadeOut, uint32 Owner = 0);
	/** Both tunes. */
	void StopBGM(float Fade = 3); void MusicLevel(float Vol, float Dur = .3f, uint32 Owner = 0);
	/** A script has ended: its tune and its volume go back by themselves. */
	void ScriptEnds(uint32 Owner);
	void MovieSound(UMediaPlayer* P, bool bOn);
	float Vol(EDGSet Which) const;
	void ApplyVolumes();

	// settings
	int32 Get(EDGSet S) const { return Settings->V[(int32)S]; }
	void ApplySettings(const TArray<int32>& New, const FString& Lang);
	void SaveSettings();
	/** Reflux iOS: the launcher's graphics choices into the settings, once Play was pressed (DGLauncher.h). */
	void FromLauncher();
	static const TArray<TPair<FString, FString>>& Languages(); // code, text key of its name
	static TArray<FIntPoint> Resolutions();
private:
	/** Window size and mode; the window is checked again after macOS has finished its full screen animation. */
	void ApplyWindow(int32 Try); FIntVector3 Shown = FIntVector3(-1, -1, -1); int32 WindowNo = 0; int32 SizedFor = 0; /* the screen height the room's size was worked out for */
public:

	bool HasSave() const { return Progress && Progress->bStarted; }
	void Save(); void ReloadProgress(); /** Saves even after the test menu changed the game (its "Save now"). */ bool SaveForced();
	/** Test menu saves: switching puts the save being played away and makes another one the save being played. */
	TArray<FString> SaveNames(); FString ActiveSave(); FString SaveInfo(const FString& Name); bool SaveSwitch(const FString& Name); FString SaveAdd(bool bCopy); bool SaveRemove(const FString& Name);
	bool bChallenge = false;
	void NewGame(int32 Difficulty);

	/** Key or pad button for an action: 0 menu, 1 confirm, 2 select, 3 interact, 4 move, 5 back. */
	static FString Glyph(int32 Action);
	static bool bPad;

	/** Score board numbers; made when the bar is entered. */
	class ADGBoard* Board();
	UPROPERTY() TObjectPtr<UDGSettings> Settings;
	UPROPERTY() TObjectPtr<UDGProgress> Progress;
private:
	UPROPERTY() TArray<TObjectPtr<UDGScreen>> Stack;
	UPROPERTY() TObjectPtr<UAudioComponent> Music;
	UPROPERTY() TObjectPtr<UMediaSoundComponent> MovieSnd;
	UPROPERTY() TObjectPtr<class ADGBoard> BoardActor;
	struct FTune { FString N; float In = 1, Out = 1; bool bKeep = false, bLoop = true; }; FTune Base, Event; uint32 EventOwner = 0, LevelOwner = 0; float LevelDur = 0; double MusicT0 = 0;
	FString MusicName; void Tune(float Out);
	void Demo(const FString& Which);
	bool bLocked = false, bBegun = false, bCaptured = false, bHeld = false; double RetakeT = 0; float Level = 1;
	TSharedPtr<class FDGKeys> Keys;
};

UCLASS()
class ADGGameMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	ADGGameMode();
	virtual void StartPlay() override;
};
