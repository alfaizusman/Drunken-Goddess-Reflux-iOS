// Reflux iOS: UIKit's feedback generators, on the main thread (Unreal's game thread is another one). Only built for iOS (the IOS folder).
#include "../DGHaptics.h"
#include "../DGLauncher.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#import <UIKit/UIKit.h>

namespace DGHaptics
{
	bool On() { static const bool b = !FParse::Param(FCommandLine::Get(), TEXT("DGNoHaptics")); return b && DGLauncher::Int("Haptics", 1) != 0; } // the launcher's switch
	static void Play(UIImpactFeedbackStyle Style, CGFloat Strength)
	{
		if (!On()) return;
		dispatch_async(dispatch_get_main_queue(), ^{
			static UIImpactFeedbackGenerator* Light = nil; static UIImpactFeedbackGenerator* Medium = nil;
			if (!Light) { Light = [[UIImpactFeedbackGenerator alloc] initWithStyle:UIImpactFeedbackStyleLight]; Medium = [[UIImpactFeedbackGenerator alloc] initWithStyle:UIImpactFeedbackStyleMedium]; }
			UIImpactFeedbackGenerator* G = Style == UIImpactFeedbackStyleLight ? Light : Medium; [G impactOccurredWithIntensity:Strength]; [G prepare];
		});
	}
	void Tap() { Play(UIImpactFeedbackStyleLight, .7); }
	void Firm() { Play(UIImpactFeedbackStyleMedium, 1); }
}
