// Testing aid: -DGShot=<file> saves one picture after -DGShotAt=<seconds> (default 6) and quits.
#include "Subsystems/WorldSubsystem.h"
#include "HighResScreenshot.h"
#include "UnrealClient.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/App.h"
#include "Misc/Paths.h"
#include "Misc/CoreDelegates.h"
#include "ShaderCompiler.h"
#if 1 // also in Shipping: only does something when started with -DGShot=
struct FDGShot
{
	FString File; float At = 6.f, T = 0.f, Every = 0; int32 N = 1, K = 0; bool bTaken = false; FTSTicker::FDelegateHandle H;
	FDGShot() { FCoreDelegates::GetOnPostEngineInit().AddRaw(this, &FDGShot::Init); }
	void Init()
	{
		if (!FParse::Value(FCommandLine::Get(), TEXT("DGShot="), File)) return;
		FParse::Value(FCommandLine::Get(), TEXT("DGShotAt="), At);
		FParse::Value(FCommandLine::Get(), TEXT("DGEvery="), Every); FParse::Value(FCommandLine::Get(), TEXT("DGCount="), N);
		H = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FDGShot::Tick));
	}
	bool Tick(float Dt)
	{
		{ static const bool bMute = FParse::Param(FCommandLine::Get(), TEXT("DGMute")); if (bMute) FApp::SetVolumeMultiplier(0); } // with the sound device on, but silent
#if WITH_EDITOR
		if (!bTaken && T < 3 && GShaderCompilingManager && GShaderCompilingManager->IsCompiling()) { T = FMath::Min(T, 1.f); return true; }
#endif
		T += Dt;
		if (Every > 0 && K < N && T > At + K * Every) { ++K; FScreenshotRequest::RequestScreenshot(FPaths::GetBaseFilename(File, false) + FString::Printf(TEXT("_%02d.png"), K), true, false); if (K >= N) { bTaken = true; At = T; } return true; }
		if (Every <= 0 && !bTaken && T > At) { bTaken = true; FScreenshotRequest::RequestScreenshot(File, true, false); }
		if (bTaken && T > At + 1.f) { FPlatformMisc::RequestExit(false); return false; }
		return true;
	}
};
static FDGShot GDGShot;
#endif
