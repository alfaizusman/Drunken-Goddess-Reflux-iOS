// Making the pack in the app itself (Android and Mac): the player chooses their game (its folder or its zip) with the system's
// picker, and Reflux Importer, built into the app (libRefluxImporter.so / .dylib), makes the pack where the app looks for it,
// on a worker thread. Packs made by the separate Reflux Importer keep working as before.
#pragma once
#include "CoreMinimal.h"

struct FDGImportHere
{
	enum class EState : uint8 { Idle, Choosing, Unzipping, Making, Done, Failed };
	/** The importer libraries are in this app (the public apps). */
	static bool Available();
	/** Opens the picker: on Android a folder or a zip file (bZip); on a Mac one window takes either. The rest happens by itself; watch State(). */
	static void Choose(bool bZip);
	/** Advances the steps; call every frame while the import screen is up. */
	static void Tick();
	static EState State();
	/** What is happening, in plain words (for the screen), and how far the current step is (0..1, or <0 when unknown). */
	static FText Status();
	static float Fraction();
};
