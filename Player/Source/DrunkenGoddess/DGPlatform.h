// Reflux iOS: which device family the app is built for.
#pragma once
#include "HAL/Platform.h"
/** A phone or tablet (Android or iOS): ASTC packs, the smaller films, touch, the lighter settings and the low-memory mode. */
#if PLATFORM_ANDROID || PLATFORM_IOS
#define DG_PHONE 1
#else
#define DG_PHONE 0 // a plain 0, like PLATFORM_ANDROID, so clang does not call the phone-only branches unreachable
#endif
