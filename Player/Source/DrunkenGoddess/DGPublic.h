// The public app's own screens: the import screen (shown instead of the game while there is no usable pack) and the
// notice of a newer release on the project page. Built in code, with the engine's font, so they need nothing from the pack.
#pragma once
#include "CoreMinimal.h"

class UGameInstance;
struct FDGPublic
{
	/** Shows the import screen; OnReady runs once a usable pack has been found. */
	static void ShowImport(UGameInstance* GI, TFunction<void()> OnReady);
	/** Asks the project page for its latest release once per start; a newer one shows a small notice with a link. */
	static void CheckUpdate(UGameInstance* GI);
	/** The public app's name and version (Content/Ours/public.json). */
	static FString Version();
	static const TCHAR* Page;
};
