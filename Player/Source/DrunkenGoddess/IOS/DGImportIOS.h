// What the importer needs from iOS when the pack is made in the app (DGImportHere.cpp): films with Apple's own encoder,
// handed to the importer through reflux_set_video as on Android (native/reflux_video.c does the same there), and the picker.
#pragma once
#include "CoreMinimal.h"
#if PLATFORM_IOS
namespace DGImportIOS
{
	/** An H.264 .mp4 from NV12 frames (BT.709, video range): Begin returns the film or null; Push and End return 0 or a negative step. */
	void* VideoBegin(const uint8* Path, int32 W, int32 H, double Fps);
	int32 VideoPush(void* Film, const uint8* Nv12, int32 Bytes, int32 Index);
	int32 VideoEnd(void* Film);
	/** A film made smaller (Height lines, the same shape), video only. */
	int32 VideoShrink(const uint8* Src, const uint8* Dst, int32 Height);
	/** Opens the system's picker for the game's folder or zip; Done gets the path (empty if the player went back) on the main thread. */
	void Pick(TFunction<void(const FString&)> Done);
	/** Ends the access to what was picked (files outside the app are readable only while it lasts). */
	void EndPick();
	/** The folder the importer libraries are in (the app's Frameworks). */
	FString Libraries();
}
#endif
