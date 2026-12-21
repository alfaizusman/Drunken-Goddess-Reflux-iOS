#include "Modules/ModuleManager.h"
#include "HAL/PlatformFileManager.h"
#include "Misc/App.h"
#include "Misc/Paths.h"
#include "DGLauncher.h"

/** Reflux Player up to 0.2.5 was built from a project with another name, and Unreal names the folder of the saved games after the project.
    The first start copies the old saves over (the old ones stay). Only on the Mac: on Android those versions could not save (bUseExternalFilesDir in DefaultEngine.ini). */
class FRefluxModule : public FDefaultGameModuleImpl
{
	virtual void StartupModule() override
	{
		DGLauncher::Show(); // iOS: the launcher, over the engine as it loads (the game waits for Play in ADGGameMode::StartPlay)
#if PLATFORM_MAC && !WITH_EDITOR
		const FString New = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("SaveGames")), Old = New.Replace(FApp::GetProjectName(), TEXT("DrunkenGoddess"));
		IPlatformFile& F = FPlatformFileManager::Get().GetPlatformFile();
		if (New != Old && !F.DirectoryExists(*New) && F.DirectoryExists(*Old)) { F.CreateDirectoryTree(*New); F.CopyDirectoryTree(*New, *Old, false); }
#endif
	}
};
IMPLEMENT_PRIMARY_GAME_MODULE(FRefluxModule, DrunkenGoddess, "DrunkenGoddess");
