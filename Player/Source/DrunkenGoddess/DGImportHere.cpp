#include "DGImportHere.h"
#include "DGAssets.h"
#include "Async/Async.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Misc/ScopeLock.h"

#if PLATFORM_ANDROID || PLATFORM_MAC || PLATFORM_IOS
#if PLATFORM_ANDROID
#include "Android/AndroidJNI.h"
#include "Android/AndroidJavaEnv.h"
#include "Android/AndroidApplication.h"
#include <android/log.h>
#define DG_SYSLOG(...) __android_log_print(ANDROID_LOG_INFO, "RefluxImport", __VA_ARGS__)
#elif PLATFORM_IOS
#include "IOS/DGImportIOS.h"
#define DG_SYSLOG(...) do {} while (0)
#else
#include "Mac/CocoaThread.h"
#include <AppKit/AppKit.h>
#define DG_SYSLOG(...) do {} while (0)
#endif
#include <dlfcn.h>
#include <stdlib.h>

namespace
{
	using FLog = void (*)(const char*);
	using FImport = int (*)(const char*, const char*, const char*, const char*, FLog);
	using FUnzip = int (*)(const char*, const char*, FLog);
	using FProgress = void (*)(char*, int, int*, int*, int*, int*);
	using FSetVideo = void (*)(void*, void*, void*, void*);
	FImport Import = nullptr; FUnzip Unzip = nullptr; FProgress Progress = nullptr;

	std::atomic<FDGImportHere::EState> GState{ FDGImportHere::EState::Idle };
	FCriticalSection GLock; FString GProblem, GLastFailed; // under GLock
	TFuture<void> GWork;

#if PLATFORM_ANDROID
	jmethodID Method(JNIEnv* Env, const char* Name, const char* Sig) { return FJavaWrapper::FindMethod(Env, FJavaWrapper::GameActivityClassID, Name, Sig, false); }
	const TCHAR* Device = TEXT("This phone");
#else
	FString GPicked; // the Mac's and iOS's pickers answer here (under GLock): as the Android activity's string
	const TCHAR* Device = PLATFORM_IOS ? TEXT("This device") : TEXT("This Mac");
#endif

	FILE* GLogFile = nullptr; // import.log in the app's folder: every line of the last run, for reports (release builds keep no log)
	void OnLog(const char* Line)
	{
		const FString L = UTF8_TO_TCHAR(Line); UE_LOG(LogTemp, Display, TEXT("DG import: %s"), *L);
		DG_SYSLOG("%s", Line);
		if (GLogFile) { fprintf(GLogFile, "%s\n", Line); fflush(GLogFile); }
		FScopeLock Lock(&GLock);
		if (L.StartsWith(TEXT("PROBLEM: "))) GProblem = L.RightChop(9);
		else if (L.StartsWith(TEXT("FAILED"))) GLastFailed = L;
	}
	void Fail(const FString& Why) { { FScopeLock Lock(&GLock); GProblem = Why; } GState = FDGImportHere::EState::Failed; }

	bool Load()
	{
		static int32 Ok = -1; if (Ok >= 0) return Ok == 1;
#if PLATFORM_ANDROID
		void* L = dlopen("libRefluxImporter.so", RTLD_NOW); void* V = dlopen("libreflux_video.so", RTLD_NOW);
		const TCHAR* Astc = TEXT("libreflux_astc.so");
#elif PLATFORM_IOS
		// in the app's Frameworks (Tools/package_ios.sh, public app); films are made with Apple's own encoder (IOS/DGImportIOS.mm)
		const FString Dir = DGImportIOS::Libraries();
		void* L = dlopen(TCHAR_TO_UTF8(*(Dir / TEXT("libRefluxImporter.dylib"))), RTLD_NOW); void* V = L;
		const TCHAR* Astc = TEXT("libreflux_astc.dylib");
#else
		// in the app's Contents/Frameworks (Tools/package_public.sh); films are made with macOS's own avconvert
		const FString Dir = FPaths::ConvertRelativePathToFull(FPaths::GetPath(FPlatformProcess::ExecutablePath()) / TEXT("../Frameworks"));
		void* L = dlopen(TCHAR_TO_UTF8(*(Dir / TEXT("libRefluxImporter.dylib"))), RTLD_NOW); void* V = L;
		const TCHAR* Astc = TEXT("libreflux_astc.dylib");
#endif
		// the picture encoder sits beside the importer; its full path, before the importer's runtime starts (it reads the environment once)
		Dl_info I; if (L && dladdr(dlsym(L, "reflux_import"), &I) && I.dli_fname) { setenv("REFLUX_ASTC", TCHAR_TO_UTF8(*(FPaths::GetPath(UTF8_TO_TCHAR(I.dli_fname)) / Astc)), 1); DG_SYSLOG("libraries in %s", I.dli_fname); }
		Import = L ? (FImport)dlsym(L, "reflux_import") : nullptr; Unzip = L ? (FUnzip)dlsym(L, "reflux_unzip_game") : nullptr; Progress = L ? (FProgress)dlsym(L, "reflux_progress") : nullptr;
		FSetVideo SetVideo = L ? (FSetVideo)dlsym(L, "reflux_set_video") : nullptr;
		Ok = Import && Unzip && Progress && SetVideo && V;
#if PLATFORM_IOS
		if (Ok) SetVideo((void*)&DGImportIOS::VideoBegin, (void*)&DGImportIOS::VideoPush, (void*)&DGImportIOS::VideoEnd, (void*)&DGImportIOS::VideoShrink);
#endif
#if PLATFORM_ANDROID
		if (Ok) SetVideo(dlsym(V, "reflux_video_begin"), dlsym(V, "reflux_video_push"), dlsym(V, "reflux_video_end"), dlsym(V, "reflux_video_shrink"));
#endif
		if (!Ok) UE_LOG(LogTemp, Warning, TEXT("DG: the importer libraries are not in this app (%hs)"), dlerror());
		return Ok == 1;
	}

	/** Beside the pack: the game unpacked from a zip while the pack is made, and the last run's log. */
	FString Beside(const TCHAR* Name) { return FPaths::ConvertRelativePathToFull(FPaths::GetPath(FDGAssets::PackHome()) / Name); }
	FString UnzipDir() { return Beside(TEXT("GameFromZip")); }

	void Release()
	{
#if PLATFORM_ANDROID
		if (JNIEnv* Env = AndroidJavaEnv::GetJavaEnv()) FJavaWrapper::CallVoidMethod(Env, FJavaWrapper::GameActivityThis, Method(Env, "AndroidThunkJava_RefluxRelease", "()V"));
#elif PLATFORM_IOS
		DGImportIOS::EndPick();
#endif
		IFileManager::Get().DeleteDirectory(*UnzipDir(), false, true);
		FPlatformApplicationMisc::ControlScreensaver(FGenericPlatformApplicationMisc::Enable);
	}

	/** Starts the work for what the picker gave: "zip\n<path or fd:N>" or "dir\n<Paks folder>\n<exe>". */
	void Start(const FString& Picked)
	{
		TArray<FString> P; Picked.ParseIntoArray(P, TEXT("\n"));
		const bool bZip = P[0] == TEXT("zip"); const FString Pack = FPaths::ConvertRelativePathToFull(FDGAssets::PackHome());
		IFileManager::Get().MakeDirectory(*FPaths::GetPath(Pack), true);
		uint64 Total = 0, Free = 0; FPlatformMisc::GetDiskTotalAndFreeSpace(FPaths::GetPath(Pack), Total, Free);
		const uint64 Need = (bZip ? 2900ull : 1800ull) << 20; // the pack (about 1.3 GB) while it is made, plus the unpacked game for a zip
		if (Free && Free < Need) { Fail(FString::Printf(TEXT("%s needs about %.1f GB free to make the pack (it has %.1f GB). Free some space and try again."), Device, Need / 1073741824.0, Free / 1073741824.0)); Release(); return; }
		{ FScopeLock Lock(&GLock); GProblem.Empty(); GLastFailed.Empty(); }
		if (GLogFile) fclose(GLogFile);
		GLogFile = fopen(TCHAR_TO_UTF8(*Beside(TEXT("import.log"))), "w");
		FPlatformApplicationMisc::ControlScreensaver(FGenericPlatformApplicationMisc::Disable); // the screen stays on while it works
		GState = bZip ? FDGImportHere::EState::Unzipping : FDGImportHere::EState::Making;
		GWork = Async(EAsyncExecution::Thread, [P, bZip, Pack]
		{
			FString Paks = P.IsValidIndex(1) ? P[1] : FString(), Exe = P.IsValidIndex(2) ? P[2] : FString();
			if (bZip)
			{
				const FString Dir = UnzipDir();
				const int R = Unzip(TCHAR_TO_UTF8(*P[1]), TCHAR_TO_UTF8(*Dir), OnLog);
				if (R != 0) { if (R < 0) { FScopeLock Lock(&GLock); if (GProblem.IsEmpty()) GProblem = TEXT("That zip couldn't be read. ") + GLastFailed; } GState = FDGImportHere::EState::Failed; return; }
				Paks = Dir / TEXT("Paks"); Exe = Dir / TEXT("game.exe"); GState = FDGImportHere::EState::Making;
			}
			const double T = FPlatformTime::Seconds();
			const int R = Import(TCHAR_TO_UTF8(*Paks), TCHAR_TO_UTF8(*Exe), TCHAR_TO_UTF8(*Pack), "", OnLog);
			UE_LOG(LogTemp, Display, TEXT("DG import: finished with %d in %.0f s"), R, FPlatformTime::Seconds() - T);
			if (R == 0) { GState = FDGImportHere::EState::Done; return; }
			{ FScopeLock Lock(&GLock); if (GProblem.IsEmpty()) GProblem = FString::Printf(TEXT("The pack couldn't be made (%d parts failed). Is the game complete? %s"), FMath::Max(R, 1), *GLastFailed); }
			GState = FDGImportHere::EState::Failed;
		});
	}
}

bool FDGImportHere::Available() { return Load(); }

void FDGImportHere::Choose(bool bZip)
{
	if (!Load() || GState == EState::Unzipping || GState == EState::Making) return;
	{ FScopeLock Lock(&GLock); GProblem.Empty(); }
	GState = EState::Choosing;
#if PLATFORM_ANDROID
	if (JNIEnv* Env = AndroidJavaEnv::GetJavaEnv()) FJavaWrapper::CallVoidMethod(Env, FJavaWrapper::GameActivityThis, Method(Env, "AndroidThunkJava_RefluxPick", "(Z)V"), (jboolean)bZip);
#elif PLATFORM_IOS
	{ FScopeLock Lock(&GLock); GPicked = TEXT("?"); }
	DGImportIOS::Pick([](const FString& Got) { FScopeLock Lock(&GLock); GPicked = Got.IsEmpty() ? FString() : TEXT("=") + Got; });
#else
	{ FScopeLock Lock(&GLock); GPicked = TEXT("?"); }
	MainThreadCall(^{
		NSOpenPanel* P = [NSOpenPanel openPanel];
		P.canChooseDirectories = YES; P.canChooseFiles = YES; P.allowsMultipleSelection = NO;
		P.message = @"Choose the folder your copy of Drunken Goddess Reflux is in, or the game's zip file.";
		P.prompt = @"Make the pack";
		const FString Got = [P runModal] == NSModalResponseOK && P.URL ? FString(P.URL.path) : FString();
		FScopeLock Lock(&GLock); GPicked = Got.IsEmpty() ? FString() : TEXT("=") + Got;
	}, false, NSDefaultRunLoopMode);
#endif
}

#if PLATFORM_MAC || PLATFORM_IOS
/** What the Mac's or iOS's picker chose, as Start() takes it: a zip, or the game's Paks folder and program found in or around the folder. */
static FString Resolve(const FString& Path)
{
	IFileManager& F = IFileManager::Get();
	if (!F.DirectoryExists(*Path)) return Path.EndsWith(TEXT(".zip"), ESearchCase::IgnoreCase) ? TEXT("zip\n") + Path : TEXT("!That isn't a folder or a zip file. Choose the folder your game is in, or its zip.");
	const TCHAR* Inner = TEXT("PUKEY_GODDESS_SHOT_TRICK");
	auto Has = [&](const FString& Root) { return F.DirectoryExists(*(Root / Inner / TEXT("Content/Paks"))); };
	FString Root;
	for (FString D = Path; !D.IsEmpty() && Root.IsEmpty(); ) { if (Has(D)) Root = D; const FString Up = FPaths::GetPath(D); if (Up == D) break; D = Up; } // it, or a folder inside the game
	if (Root.IsEmpty()) { TArray<FString> Subs; F.FindFiles(Subs, *(Path / TEXT("*")), false, true); for (const FString& S : Subs) if (Has(Path / S)) { Root = Path / S; break; } } // the folder above
	if (Root.IsEmpty()) return TEXT("!That folder doesn't hold the game (no ") + FString(Inner) + TEXT("/Content/Paks in it). Choose the folder your game is installed in.");
	const FString Exe = Root / Inner / TEXT("Binaries/Win64") / Inner + TEXT("-Win64-Shipping.exe");
	if (!F.FileExists(*Exe)) return TEXT("!The game's program is missing: ") + Exe;
	return TEXT("dir\n") + Root / Inner / TEXT("Content/Paks") + TEXT("\n") + Exe;
}
#endif

void FDGImportHere::Tick()
{
	static EState Was = EState::Idle;
#if PLATFORM_MAC || PLATFORM_IOS
	// -DGImportFrom=<folder or zip>: as if chosen in the picker (hidden test runs; on iOS a path in the app's Documents, "~/" for it)
	static bool bFromFlag = false; FString From;
	if (!bFromFlag && GState == EState::Idle && FParse::Value(FCommandLine::Get(), TEXT("DGImportFrom="), From) && Load()) { bFromFlag = true; FScopeLock Lock(&GLock); GPicked = TEXT("=") + (From.StartsWith(TEXT("~/")) ? FPaths::Combine(FPlatformProcess::UserDir(), From.RightChop(2)) : From); GState = EState::Choosing; }
#endif
	const EState S = GState;
	if (S == EState::Choosing)
	{
#if PLATFORM_ANDROID
		JNIEnv* Env = AndroidJavaEnv::GetJavaEnv(); if (!Env) return;
		const FString Picked = FJavaHelper::FStringFromLocalRef(Env, (jstring)FJavaWrapper::CallObjectMethod(Env, FJavaWrapper::GameActivityThis, Method(Env, "AndroidThunkJava_RefluxPicked", "()Ljava/lang/String;")));
#else
		FString Picked; { FScopeLock Lock(&GLock); Picked = GPicked; }
		if (Picked.StartsWith(TEXT("="))) Picked = Resolve(Picked.RightChop(1));
#endif
		if (Picked == TEXT("?")) return;                                   // still choosing, or looking through the folder
		if (Picked.IsEmpty()) GState = EState::Idle;                          // the player went back
		else if (Picked.StartsWith(TEXT("!"))) { Fail(Picked.RightChop(1)); Release(); }
		else Start(Picked);
	}
	if ((S == EState::Done || S == EState::Failed) && Was != S && GWork.IsValid()) { GWork.Wait(); GWork = {}; Release(); if (GLogFile) { fclose(GLogFile); GLogFile = nullptr; } }
	Was = S;
}

FDGImportHere::EState FDGImportHere::State() { return GState; }

static FString StepName(const FString& S)
{
	static const TMap<FString, FString> N = { { TEXT("layouts"), TEXT("Reading the game's program") }, { TEXT("tex"), TEXT("Pictures") }, { TEXT("snd"), TEXT("Sounds") },
		{ TEXT("mesh"), TEXT("Models") }, { TEXT("films-copy"), TEXT("Films") }, { TEXT("films-draw"), TEXT("Drawing the animations") },
		{ TEXT("films-shrink"), TEXT("Making films smaller for this device") }, { TEXT("films-loop"), TEXT("Film loops") }, { TEXT("data"), TEXT("Game data") }, { TEXT("unzip"), TEXT("Unpacking the zip") } };
	const FString* F = N.Find(S); return F ? *F : S;
}

FText FDGImportHere::Status()
{
	switch (GState.load())
	{
	case EState::Choosing: return INVTEXT("Choose your game in the window that opened.");
	case EState::Done: return INVTEXT("The pack is made.");
	case EState::Failed: { FScopeLock Lock(&GLock); return FText::FromString(GProblem); }
	case EState::Unzipping: case EState::Making:
	{
		char Step[64] = {}; int Done = 0, Total = 0, Index = 0, Steps = 0; Progress(Step, sizeof(Step), &Done, &Total, &Index, &Steps);
		if (GState == EState::Unzipping) return FText::FromString(FString::Printf(TEXT("Unpacking the game from the zip: %d of %d MB. Keep this app open."), FMath::Min(Done, Total), Total));
		if (!Index) return INVTEXT("Starting...");
		return FText::FromString(FString::Printf(TEXT("Making the pack, step %d of %d: %s (%d of %d). Keep this app open: it takes a few minutes."), Index, Steps, *StepName(UTF8_TO_TCHAR(Step)), FMath::Min(Done, Total), Total));
	}
	default: return FText::GetEmpty();
	}
}

float FDGImportHere::Fraction()
{
	if (GState != EState::Unzipping && GState != EState::Making) return -1.f;
	char Step[64]; int Done = 0, Total = 0, Index = 0, Steps = 0; Progress(Step, sizeof(Step), &Done, &Total, &Index, &Steps);
	if (GState == EState::Unzipping) return Total ? FMath::Clamp(float(Done) / Total, 0.f, 1.f) : 0.f;
	if (!Steps || !Index) return 0.f; // the whole run: finished steps plus the share of this one
	return FMath::Clamp((Index - 1 + (Total ? FMath::Min(1.f, float(Done) / Total) : 0.f)) / Steps, 0.f, 1.f);
}

#else
bool FDGImportHere::Available() { return false; }
void FDGImportHere::Choose(bool) {}
void FDGImportHere::Tick() {}
FDGImportHere::EState FDGImportHere::State() { return EState::Idle; }
FText FDGImportHere::Status() { return FText::GetEmpty(); }
float FDGImportHere::Fraction() { return -1.f; }
#endif
