// Reflux iOS: the phone's taptic engine (light taps on buttons and choices). Does nothing elsewhere.
#pragma once
#include "DGPlatform.h"
namespace DGHaptics
{
#if PLATFORM_IOS
	/** A light tap: a button, a choice. */ void Tap();
	/** A firmer one: taking a card or glass, a menu opening. */ void Firm();
	/** The launcher's Haptics switch; -DGNoHaptics turns it off too. */ bool On();
#else
	inline void Tap() {} inline void Firm() {} inline bool On() { return false; }
#endif
}
