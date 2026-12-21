// Reflux Importer on Android: films with Android's own video codecs (NDK media: AMediaCodec, AMediaMuxer, AMediaExtractor).
// The importer (Video.cs) calls these through reflux_set_video:
//   reflux_video_begin(path, w, h, fps) -> film; reflux_video_push(film, nv12, bytes, index); reflux_video_end(film)
//       an H.264 .mp4 from NV12 frames (BT.709 video range, made by the importer);
//   reflux_video_shrink(src, dst, height)
//       a film made smaller (height lines, the same shape), video only: decoded with Android's software H.264 decoder,
//       which reads the 2560x1440 films that phones' hardware decoders often refuse, then encoded as above.
// Return values: 0 (or a film) when it worked; otherwise a negative step number, and the reason in the Android log
// (tag "RefluxVideo").
#include <media/NdkMediaCodec.h>
#include <media/NdkMediaExtractor.h>
#include <media/NdkMediaFormat.h>
#include <media/NdkMediaMuxer.h>
#include <android/log.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define EXPORT __attribute__((visibility("default")))
#define LOG(...) __android_log_print(ANDROID_LOG_WARN, "RefluxVideo", __VA_ARGS__)
#define COLOR_YUV420_PLANAR 19
#define COLOR_YUV420_SEMIPLANAR 21
#define TIMEOUT_US 10000

typedef struct Film
{
	AMediaCodec* enc;
	AMediaMuxer* mux;
	int fd, track, started, w, h, stride, sliceH;
	double fps;
	int64_t lastPts;
} Film;

// Takes what the encoder has finished and writes it to the file; until EOS when last.
static int Drain(Film* f, int last)
{
	for (;;)
	{
		AMediaCodecBufferInfo info;
		ssize_t i = AMediaCodec_dequeueOutputBuffer(f->enc, &info, last ? TIMEOUT_US * 10 : 0);
		if (i == AMEDIACODEC_INFO_TRY_AGAIN_LATER) { if (!last) return 0; continue; }
		if (i == AMEDIACODEC_INFO_OUTPUT_FORMAT_CHANGED)
		{
			AMediaFormat* of = AMediaCodec_getOutputFormat(f->enc);
			f->track = (int)AMediaMuxer_addTrack(f->mux, of); AMediaFormat_delete(of);
			if (f->track < 0 || AMediaMuxer_start(f->mux) != AMEDIA_OK) { LOG("muxer could not start"); return -20; }
			f->started = 1; continue;
		}
		if (i == AMEDIACODEC_INFO_OUTPUT_BUFFERS_CHANGED) continue;
		if (i < 0) { LOG("encoder output error %zd", i); return -21; }
		size_t size; uint8_t* buf = AMediaCodec_getOutputBuffer(f->enc, (size_t)i, &size);
		int eos = (info.flags & AMEDIACODEC_BUFFER_FLAG_END_OF_STREAM) != 0;
		if (!(info.flags & AMEDIACODEC_BUFFER_FLAG_CODEC_CONFIG) && info.size > 0 && f->started)
			AMediaMuxer_writeSampleData(f->mux, (size_t)f->track, buf + info.offset, &info);
		AMediaCodec_releaseOutputBuffer(f->enc, (size_t)i, 0);
		if (eos) return 1;
	}
}

static Film* Begin(const char* path, int w, int h, double fps)
{
	Film* f = calloc(1, sizeof(Film)); if (!f) return NULL;
	f->w = w; f->h = h; f->fps = fps > 0 ? fps : 30; f->track = -1; f->lastPts = -1;
	f->fd = open(path, O_CREAT | O_RDWR | O_TRUNC, 0644);
	if (f->fd < 0) { LOG("cannot write %s", path); free(f); return NULL; }
	AMediaFormat* fmt = AMediaFormat_new();
	AMediaFormat_setString(fmt, AMEDIAFORMAT_KEY_MIME, "video/avc");
	AMediaFormat_setInt32(fmt, AMEDIAFORMAT_KEY_WIDTH, w);
	AMediaFormat_setInt32(fmt, AMEDIAFORMAT_KEY_HEIGHT, h);
	AMediaFormat_setInt32(fmt, AMEDIAFORMAT_KEY_COLOR_FORMAT, COLOR_YUV420_SEMIPLANAR);
	AMediaFormat_setInt32(fmt, AMEDIAFORMAT_KEY_BIT_RATE, w * h * 5); // ~10 Mbit/s at 1080p: the game's own films are about that
	AMediaFormat_setFloat(fmt, AMEDIAFORMAT_KEY_FRAME_RATE, (float)f->fps);
	AMediaFormat_setInt32(fmt, AMEDIAFORMAT_KEY_I_FRAME_INTERVAL, 1);
	AMediaFormat_setInt32(fmt, AMEDIAFORMAT_KEY_COLOR_RANGE, 2);    // limited (video) range
	AMediaFormat_setInt32(fmt, AMEDIAFORMAT_KEY_COLOR_STANDARD, 1); // BT.709
	AMediaFormat_setInt32(fmt, "max-bframes", 0); // (the key, which the NDK names only from Android 14) frames in order: the importer's loop and hold edits need that
	// a phone has only a few encoders at a time: while they are all busy (other films being made), wait for one, up to a minute
	for (int tries = 0; tries < 120; tries++)
	{
		f->enc = AMediaCodec_createEncoderByType("video/avc");
		if (f->enc && AMediaCodec_configure(f->enc, fmt, NULL, NULL, AMEDIACODEC_CONFIGURE_FLAG_ENCODE) == AMEDIA_OK && AMediaCodec_start(f->enc) == AMEDIA_OK) break;
		if (f->enc) { AMediaCodec_delete(f->enc); f->enc = NULL; }
		usleep(500000);
	}
	if (!f->enc)
	{
		LOG("the H.264 encoder would not start for %dx%d", w, h); AMediaFormat_delete(fmt);
		if (f->enc) AMediaCodec_delete(f->enc); close(f->fd); free(f); return NULL;
	}
	AMediaFormat_delete(fmt);
	// the layout the encoder wants its frames in (some want rows or planes padded)
	AMediaFormat* in = AMediaCodec_getInputFormat(f->enc);
	f->stride = w; f->sliceH = h;
	if (in)
	{
		int32_t v;
		if (AMediaFormat_getInt32(in, AMEDIAFORMAT_KEY_STRIDE, &v) && v >= w) f->stride = v;
		if (AMediaFormat_getInt32(in, AMEDIAFORMAT_KEY_SLICE_HEIGHT, &v) && v >= h) f->sliceH = v;
		AMediaFormat_delete(in);
	}
	f->mux = AMediaMuxer_new(f->fd, AMEDIAMUXER_OUTPUT_FORMAT_MPEG_4);
	if (!f->mux) { LOG("no muxer"); AMediaCodec_stop(f->enc); AMediaCodec_delete(f->enc); close(f->fd); free(f); return NULL; }
	return f;
}

// One NV12 frame (w*h luma, then w*h/2 interleaved chroma) at time pts.
static int Push(Film* f, const uint8_t* nv12, int64_t pts)
{
	for (;;)
	{
		ssize_t i = AMediaCodec_dequeueInputBuffer(f->enc, TIMEOUT_US);
		if (i >= 0)
		{
			size_t cap; uint8_t* buf = AMediaCodec_getInputBuffer(f->enc, (size_t)i, &cap);
			size_t need = (size_t)f->stride * f->sliceH + (size_t)f->stride * (f->h / 2);
			if (!buf || cap < need) { LOG("input buffer too small: %zu < %zu", cap, need); return -11; }
			for (int y = 0; y < f->h; y++) memcpy(buf + (size_t)y * f->stride, nv12 + (size_t)y * f->w, f->w);
			uint8_t* uv = buf + (size_t)f->stride * f->sliceH;
			for (int y = 0; y < f->h / 2; y++) memcpy(uv + (size_t)y * f->stride, nv12 + (size_t)f->w * f->h + (size_t)y * f->w, f->w);
			if (AMediaCodec_queueInputBuffer(f->enc, (size_t)i, 0, need, (uint64_t)pts, 0) != AMEDIA_OK) return -12;
			f->lastPts = pts;
			return Drain(f, 0) < 0 ? -13 : 0;
		}
		if (i != AMEDIACODEC_INFO_TRY_AGAIN_LATER) return -10;
		if (Drain(f, 0) < 0) return -13; // the encoder is full: take its output first
	}
}

static int End(Film* f)
{
	int r = 0;
	ssize_t i;
	while ((i = AMediaCodec_dequeueInputBuffer(f->enc, TIMEOUT_US)) == AMEDIACODEC_INFO_TRY_AGAIN_LATER) if (Drain(f, 0) < 0) { r = -30; break; }
	if (!r && i >= 0) AMediaCodec_queueInputBuffer(f->enc, (size_t)i, 0, 0, (uint64_t)(f->lastPts + 1), AMEDIACODEC_BUFFER_FLAG_END_OF_STREAM);
	if (!r && Drain(f, 1) < 0) r = -31;
	AMediaCodec_stop(f->enc); AMediaCodec_delete(f->enc);
	if (f->started) AMediaMuxer_stop(f->mux); else r = r ? r : -32;
	AMediaMuxer_delete(f->mux); close(f->fd); free(f);
	return r;
}

EXPORT void* reflux_video_begin(const char* path, int w, int h, double fps) { return Begin(path, w, h, fps); }
EXPORT int reflux_video_push(void* film, const uint8_t* nv12, int bytes, int index)
{
	Film* f = film;
	if (bytes < f->w * f->h * 3 / 2) return -1;
	return Push(f, nv12, (int64_t)(index * 1000000.0 / f->fps + 0.5));
}
EXPORT int reflux_video_end(void* film) { return End(film); }

// ---- shrinking

// Bilinear scaling of one plane (8-bit samples, step bytes apart: 1 for Y or planar chroma, 2 for interleaved chroma).
static void Scale(const uint8_t* s, int sw, int sh, int sstride, int sstep, uint8_t* d, int dw, int dh, int dstride, int dstep)
{
	for (int y = 0; y < dh; y++)
	{
		float fy = (y + 0.5f) * sh / dh - 0.5f; if (fy < 0) fy = 0;
		int y0 = (int)fy, y1 = y0 + 1 < sh ? y0 + 1 : sh - 1; float wy = fy - y0;
		const uint8_t *r0 = s + (size_t)y0 * sstride, *r1 = s + (size_t)y1 * sstride;
		for (int x = 0; x < dw; x++)
		{
			float fx = (x + 0.5f) * sw / dw - 0.5f; if (fx < 0) fx = 0;
			int x0 = (int)fx, x1 = x0 + 1 < sw ? x0 + 1 : sw - 1; float wx = fx - x0;
			float a = r0[x0 * sstep] * (1 - wx) + r0[x1 * sstep] * wx, b = r1[x0 * sstep] * (1 - wx) + r1[x1 * sstep] * wx;
			d[(size_t)y * dstride + (size_t)x * dstep] = (uint8_t)(a * (1 - wy) + b * wy + 0.5f);
		}
	}
}

EXPORT int reflux_video_shrink(const char* src, const char* dst, int height)
{
	int r = 0, in = open(src, O_RDONLY); if (in < 0) { LOG("cannot read %s", src); return -1; }
	off_t len = lseek(in, 0, SEEK_END);
	AMediaExtractor* ex = AMediaExtractor_new();
	if (AMediaExtractor_setDataSourceFd(ex, in, 0, len) != AMEDIA_OK) { LOG("not a film: %s", src); AMediaExtractor_delete(ex); close(in); return -2; }
	int track = -1; AMediaFormat* tf = NULL; const char* mime = NULL;
	for (size_t t = 0; t < AMediaExtractor_getTrackCount(ex); t++)
	{
		AMediaFormat* f = AMediaExtractor_getTrackFormat(ex, t);
		if (AMediaFormat_getString(f, AMEDIAFORMAT_KEY_MIME, &mime) && !strncmp(mime, "video/", 6)) { track = (int)t; tf = f; break; }
		AMediaFormat_delete(f);
	}
	if (track < 0) { LOG("no picture track in %s", src); AMediaExtractor_delete(ex); close(in); return -3; }
	int32_t sw = 0, sh = 0; float rate = 0; int32_t irate = 0;
	AMediaFormat_getInt32(tf, AMEDIAFORMAT_KEY_WIDTH, &sw); AMediaFormat_getInt32(tf, AMEDIAFORMAT_KEY_HEIGHT, &sh);
	if (!AMediaFormat_getFloat(tf, AMEDIAFORMAT_KEY_FRAME_RATE, &rate) && AMediaFormat_getInt32(tf, AMEDIAFORMAT_KEY_FRAME_RATE, &irate)) rate = (float)irate;
	int dh = height & ~1, dw = ((int)((double)sw * dh / sh + 0.5)) & ~1;
	AMediaExtractor_selectTrack(ex, (size_t)track);
	// the software decoder: it takes larger films than the phone's hardware one
	AMediaCodec* dec = AMediaCodec_createCodecByName(!strcmp(mime, "video/avc") ? "c2.android.avc.decoder" : "");
	if (!dec) dec = AMediaCodec_createDecoderByType(mime);
	if (!dec || AMediaCodec_configure(dec, tf, NULL, NULL, 0) != AMEDIA_OK || AMediaCodec_start(dec) != AMEDIA_OK)
	{
		LOG("no decoder for %s (%dx%d)", src, sw, sh); if (dec) AMediaCodec_delete(dec); AMediaFormat_delete(tf); AMediaExtractor_delete(ex); close(in); return -4;
	}
	AMediaFormat_delete(tf);
	Film* f = Begin(dst, dw, dh, rate > 0 ? rate : 30);
	if (!f) { AMediaCodec_stop(dec); AMediaCodec_delete(dec); AMediaExtractor_delete(ex); close(in); return -5; }
	uint8_t* nv12 = malloc((size_t)dw * dh * 3 / 2);
	int32_t color = COLOR_YUV420_PLANAR, ostride = sw, oslice = sh; int inputDone = 0, outputDone = 0;
	while (!outputDone && !r)
	{
		if (!inputDone)
		{
			ssize_t i = AMediaCodec_dequeueInputBuffer(dec, TIMEOUT_US);
			if (i >= 0)
			{
				size_t cap; uint8_t* buf = AMediaCodec_getInputBuffer(dec, (size_t)i, &cap);
				ssize_t n = AMediaExtractor_readSampleData(ex, buf, cap);
				if (n < 0) { AMediaCodec_queueInputBuffer(dec, (size_t)i, 0, 0, 0, AMEDIACODEC_BUFFER_FLAG_END_OF_STREAM); inputDone = 1; }
				else { AMediaCodec_queueInputBuffer(dec, (size_t)i, 0, (size_t)n, (uint64_t)AMediaExtractor_getSampleTime(ex), 0); AMediaExtractor_advance(ex); }
			}
		}
		AMediaCodecBufferInfo info;
		ssize_t o = AMediaCodec_dequeueOutputBuffer(dec, &info, TIMEOUT_US);
		if (o == AMEDIACODEC_INFO_OUTPUT_FORMAT_CHANGED)
		{
			AMediaFormat* of = AMediaCodec_getOutputFormat(dec);
			AMediaFormat_getInt32(of, AMEDIAFORMAT_KEY_COLOR_FORMAT, &color);
			if (!AMediaFormat_getInt32(of, AMEDIAFORMAT_KEY_STRIDE, &ostride) || ostride < sw) ostride = sw;
			if (!AMediaFormat_getInt32(of, AMEDIAFORMAT_KEY_SLICE_HEIGHT, &oslice) || oslice < sh) oslice = sh;
			AMediaFormat_delete(of); continue;
		}
		if (o < 0) continue;
		if (info.size > 0)
		{
			size_t size; const uint8_t* p = AMediaCodec_getOutputBuffer(dec, (size_t)o, &size) + info.offset;
			uint8_t* duv = nv12 + (size_t)dw * dh;
			Scale(p, sw, sh, ostride, 1, nv12, dw, dh, dw, 1);
			const uint8_t* c = p + (size_t)ostride * oslice;
			if (color == COLOR_YUV420_SEMIPLANAR) // interleaved U,V
			{
				Scale(c, sw / 2, sh / 2, ostride, 2, duv, dw / 2, dh / 2, dw, 2);
				Scale(c + 1, sw / 2, sh / 2, ostride, 2, duv + 1, dw / 2, dh / 2, dw, 2);
			}
			else // planar: U plane, then V plane, half the stride
			{
				const uint8_t* v = c + (size_t)(ostride / 2) * (oslice / 2);
				Scale(c, sw / 2, sh / 2, ostride / 2, 1, duv, dw / 2, dh / 2, dw, 2);
				Scale(v, sw / 2, sh / 2, ostride / 2, 1, duv + 1, dw / 2, dh / 2, dw, 2);
			}
			if (Push(f, nv12, info.presentationTimeUs) < 0) r = -6;
		}
		if (info.flags & AMEDIACODEC_BUFFER_FLAG_END_OF_STREAM) outputDone = 1;
		AMediaCodec_releaseOutputBuffer(dec, (size_t)o, 0);
	}
	int e = End(f); if (!r) r = e;
	free(nv12); AMediaCodec_stop(dec); AMediaCodec_delete(dec); AMediaExtractor_delete(ex); close(in);
	if (r) { LOG("shrinking %s failed (%d)", src, r); unlink(dst); }
	return r;
}
