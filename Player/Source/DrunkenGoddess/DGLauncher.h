// Reflux iOS: the launcher shown before the game starts (IOS/DGLauncher.mm): graphics, the touch controls and their layout, haptics, the test menu.
// Its choices are kept in the app's settings (NSUserDefaults, "DGL.<key>"), where the game reads them once Play is pressed; elsewhere every
// key gives its default. The keys and their defaults are below, so both sides agree.
#pragma once
#include "CoreMinimal.h"

namespace DGLauncher
{
	/** The iOS port's page (the launcher's GitHub button, the import screen, the update check). */
	inline const TCHAR* Repo = TEXT("https://github.com/huzaifahshahid71-ops/Drunken-Goddess-Reflux-iOS");
	// Graphics (the game's own settings; the game writes them back when they are changed in its Options): EDGSet's numbers
	//   "Quality" 0-2, "Resolution" an index of UDGUI::Resolutions(), "FrameRate" 0 = 30, 1 = 60, 2 = the screen's most; "LowMemory" 0 by itself, 1 on, 2 off
	// Controls: "Haptics" 1, "BackButton" 1, "TestMenu" 0, "StickFixed" 0 (floating), sizes in percent "StickSize" "MenuSize" "BackSize" 100,
	//   "Opacity" 80 (percent), "LookSpeed" 100 (percent); places as shares of the screen "StickX" "StickY" "MenuX" "MenuY" "BackX" "BackY"
	inline constexpr float StickX = .13f, StickY = .72f, MenuX = .955f, MenuY = .1f, BackX = .045f, BackY = .1f;
#if PLATFORM_IOS
	/** From the game module's start: shows the launcher over the engine, which goes on loading behind it. */
	void Show();
	/** True until Play is pressed: the game waits for it before it begins. */
	bool Open();
	int32 Int(const char* Key, int32 Def);
	float Num(const char* Key, float Def);
	void SetInt(const char* Key, int32 V);
#else
	inline void Show() {}
	inline bool Open() { return false; }
	inline int32 Int(const char*, int32 Def) { return Def; }
	inline float Num(const char*, float Def) { return Def; }
	inline void SetInt(const char*, int32) {}
#endif
}
