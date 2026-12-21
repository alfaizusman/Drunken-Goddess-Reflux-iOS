#include "DGCrumb.h"
#include "DGPlatform.h"
#include "DGAssets.h"
#include "Containers/Ticker.h"
#include "DynamicRHI.h"
#include "HAL/PlatformMemory.h"
#include "Interfaces/IPluginManager.h"
#include "Misc/CoreDelegates.h"
#include "RHIGlobals.h"
#if PLATFORM_ANDROID
#include <android/log.h>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#endif

void DGCrumb(const FString& T)
{
#if PLATFORM_ANDROID
	__android_log_write(ANDROID_LOG_INFO, "Reflux", TCHAR_TO_UTF8(*T));
	// Also in a file of our own: on some phones the video hardware fills Android's log within seconds, and our lines are gone before the crash. Opened and closed for each line, so a crash loses nothing.
	if (const char* P = getenv("REFLUX_NOTES")) if (FILE* F = fopen(P, "a"))
	{
		char At[32]; const time_t Now = time(nullptr); tm L; localtime_r(&Now, &L); strftime(At, sizeof At, "%m-%d %H:%M:%S ", &L); fputs(At, F); fputs(TCHAR_TO_UTF8(*T), F); fputc('\n', F); fclose(F);
	}
#else
	UE_LOG(LogTemp, Display, TEXT("DG: note: %s"), *T);
#endif
}
static FString Memory()
{
	const FPlatformMemoryStats S = FPlatformMemory::GetStats(); const double M = 1. / (1 << 20);
	return FString::Printf(TEXT("%.0f MB used, %.0f MB at most, %.0f of %.0f MB free on the device; %s"), S.UsedPhysical * M, S.PeakUsedPhysical * M, S.AvailablePhysical * M, S.TotalPhysical * M, *FDGAssets::PicturesSay());
}
/** How far the start came, what draws the picture, and the memory every 10 s. */
static struct FDGCrumbs
{
	FDGCrumbs()
	{
#if !PLATFORM_ANDROID
		if (!FString(FCommandLine::IsInitialized() ? FCommandLine::Get() : TEXT("")).Contains(TEXT("DGNotes"))) { FCoreDelegates::GetOnPostEngineInit().AddLambda([] { if (FParse::Param(FCommandLine::Get(), TEXT("DGNotes"))) Watch(); }); return; }
#endif
		DGCrumb(TEXT("start: program loaded"));
		FCoreDelegates::TSConfigReadyForUse().AddLambda([]
		{
			DGCrumb(TEXT("start: settings read"));
			// "PostSplashScreen" comes before the graphics driver is started, "PreEarlyLoadingScreen" after it
			IPluginManager::Get().OnLoadingPhaseComplete().AddLambda([](ELoadingPhase::Type P, bool) { DGCrumb(FString(TEXT("start: phase ")) + ELoadingPhase::ToString(P) + (GDynamicRHI ? FString(TEXT(", drawing with ")) + GDynamicRHI->GetName() : FString())); });
		});
		FCoreDelegates::GetOnPostEngineInit().AddLambda([] { DGCrumb(FString::Printf(TEXT("start: engine ready, %s, %s, driver %s"), GDynamicRHI ? GDynamicRHI->GetName() : TEXT("no graphics"), *GRHIAdapterName, *GRHIAdapterUserDriverVersion)); Watch(); });
		FCoreDelegates::OnFEngineLoopInitComplete.AddLambda([] { DGCrumb(TEXT("start: finished")); });
		FCoreDelegates::OnEndFrame.AddLambda([] { static int32 N = 0; if (++N == 1 || N == 60) DGCrumb(FString::Printf(TEXT("picture %d drawn"), N)); });
	}
	static void Watch()
	{
		DGCrumb(TEXT("memory: ") + Memory());
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([](float)
		{
			DGCrumb(TEXT("memory: ") + Memory());
#if DG_PHONE
			// Nearly full: let go of every picture nothing shows, at most once a minute. (Not from FCoreDelegates::GetMemoryTrimDelegate: that is also sent after every clean-up, so it would call itself.)
			static double Last = -60; const double Now = FPlatformTime::Seconds();
			if (Now - Last > 60 && FPlatformMemory::GetStats().AvailablePhysical < 300ull << 20) { Last = Now; DGCrumb(TEXT("memory is short: letting pictures go")); FDGAssets::Tidy(true); }
#endif
			return true;
		}), 10.f);
	}
} GDGCrumbs;
