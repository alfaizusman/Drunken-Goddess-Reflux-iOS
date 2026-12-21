// Reflux Importer's picture encoder: ARM's astc-encoder (Apache-2.0, in astcenc/) behind one C function.
// One astcenc context per thread and block size is kept, because making one builds tables that take longer than a picture.
#include "astcenc/Source/astcenc.h"
#include <map>
#include <memory>
#include <cstdint>

#if defined(_WIN32)
#define RX_EXPORT extern "C" __declspec(dllexport)
#else
#define RX_EXPORT extern "C" __attribute__((visibility("default")))
#endif

namespace {
struct Ctx { astcenc_context* c = nullptr; ~Ctx() { if (c) astcenc_context_free(c); } };
thread_local std::map<int, std::unique_ptr<Ctx>> contexts;

astcenc_context* Get(int b, int alpha)
{
	auto& slot = contexts[b * 2 + (alpha ? 1 : 0)];
	if (slot) return slot->c;
	astcenc_config cfg;
	if (astcenc_config_init(ASTCENC_PRF_LDR, b, b, 1, ASTCENC_PRE_FAST, 0, &cfg) != ASTCENC_SUCCESS) return nullptr;
	if (!alpha) cfg.cw_a_weight = 0.0f; // opaque pictures: no effort spent on alpha
	auto x = std::make_unique<Ctx>();
	if (astcenc_context_alloc(&cfg, 1, &x->c, nullptr) != ASTCENC_SUCCESS) return nullptr;
	slot = std::move(x);
	return slot->c;
}
}

/// RGBA8 (w*h*4) -> ASTC b x b blocks, rows of blocks, 16 bytes each, into out (((w+b-1)/b)*((h+b-1)/b)*16 bytes).
/// Returns 0 on success.
RX_EXPORT int reflux_astc_encode(const uint8_t* rgba, int w, int h, int b, int alpha, uint8_t* out, int64_t outLen)
{
	astcenc_context* c = Get(b, alpha);
	if (!c) return -1;
	void* slices[1] = { const_cast<uint8_t*>(rgba) };
	astcenc_image img { static_cast<unsigned>(w), static_cast<unsigned>(h), 1, ASTCENC_TYPE_U8, slices };
	const astcenc_swizzle swz { ASTCENC_SWZ_R, ASTCENC_SWZ_G, ASTCENC_SWZ_B, ASTCENC_SWZ_A };
	astcenc_error e = astcenc_compress_image(c, &img, &swz, out, static_cast<size_t>(outLen), 0);
	astcenc_compress_reset(c);
	return e == ASTCENC_SUCCESS ? 0 : static_cast<int>(e);
}
