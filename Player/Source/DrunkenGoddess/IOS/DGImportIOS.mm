// See DGImportIOS.h. Built without ARC, like the rest of the module (Unreal's shared precompiled header has it off).
#include "DGImportIOS.h"
#if PLATFORM_IOS
#import <AVFoundation/AVFoundation.h>
#import <UIKit/UIKit.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#include <unistd.h>

namespace
{
	struct FFilm { AVAssetWriter* Writer = nil; AVAssetWriterInput* In = nil; AVAssetWriterInputPixelBufferAdaptor* Adaptor = nil; int32 W = 0, H = 0; double Fps = 30; };
	void Free(FFilm* F) { [F->Adaptor release]; [F->In release]; [F->Writer release]; delete F; }
	bool Wait(dispatch_semaphore_t S, double Seconds) { return dispatch_semaphore_wait(S, dispatch_time(DISPATCH_TIME_NOW, (int64_t)(Seconds * NSEC_PER_SEC))) == 0; }
}

void* DGImportIOS::VideoBegin(const uint8* Path, int32 W, int32 H, double Fps)
{
	@autoreleasepool
	{
		NSURL* U = [NSURL fileURLWithPath:[NSString stringWithUTF8String:(const char*)Path]];
		[NSFileManager.defaultManager removeItemAtURL:U error:nil];
		NSError* E = nil; FFilm* F = new FFilm; F->W = W; F->H = H; F->Fps = Fps > 0 ? Fps : 30;
		F->Writer = [[AVAssetWriter alloc] initWithURL:U fileType:AVFileTypeMPEG4 error:&E];
		if (!F->Writer) { NSLog(@"RefluxVideo: cannot write %@: %@", U.path, E); Free(F); return nullptr; }
		NSDictionary* Settings = @{ AVVideoCodecKey: AVVideoCodecTypeH264, AVVideoWidthKey: @(W), AVVideoHeightKey: @(H),
			AVVideoColorPropertiesKey: @{ AVVideoColorPrimariesKey: AVVideoColorPrimaries_ITU_R_709_2, AVVideoTransferFunctionKey: AVVideoTransferFunction_ITU_R_709_2, AVVideoYCbCrMatrixKey: AVVideoYCbCrMatrix_ITU_R_709_2 },
			AVVideoCompressionPropertiesKey: @{ AVVideoAverageBitRateKey: @(W * H * 5), AVVideoProfileLevelKey: AVVideoProfileLevelH264HighAutoLevel, // ~10 Mbit/s at 1080p, as on Android
				AVVideoMaxKeyFrameIntervalKey: @((int)ceil(F->Fps)), AVVideoExpectedSourceFrameRateKey: @(F->Fps) } };
		F->In = [[AVAssetWriterInput alloc] initWithMediaType:AVMediaTypeVideo outputSettings:Settings];
		F->In.expectsMediaDataInRealTime = NO;
		F->Adaptor = [[AVAssetWriterInputPixelBufferAdaptor alloc] initWithAssetWriterInput:F->In sourcePixelBufferAttributes:@{
			(id)kCVPixelBufferPixelFormatTypeKey: @(kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange), (id)kCVPixelBufferWidthKey: @(W), (id)kCVPixelBufferHeightKey: @(H) }];
		if (![F->Writer canAddInput:F->In]) { NSLog(@"RefluxVideo: no H.264 encoder for %dx%d", W, H); Free(F); return nullptr; }
		[F->Writer addInput:F->In];
		if (![F->Writer startWriting]) { NSLog(@"RefluxVideo: the encoder could not start: %@", F->Writer.error); Free(F); return nullptr; }
		[F->Writer startSessionAtSourceTime:kCMTimeZero];
		return F;
	}
}

int32 DGImportIOS::VideoPush(void* Film, const uint8* Nv12, int32 Bytes, int32 Index)
{
	FFilm* F = (FFilm*)Film; if (!F || Bytes < F->W * F->H * 3 / 2) return -1;
	@autoreleasepool
	{
		for (int32 T = 0; !F->In.readyForMoreMediaData; T++) { if (F->Writer.status != AVAssetWriterStatusWriting || T > 10000) { NSLog(@"RefluxVideo: the encoder stopped: %@", F->Writer.error); return -10; } usleep(2000); }
		CVPixelBufferRef B = nullptr;
		if (!F->Adaptor.pixelBufferPool || CVPixelBufferPoolCreatePixelBuffer(nullptr, F->Adaptor.pixelBufferPool, &B) != kCVReturnSuccess || !B) return -11;
		CVPixelBufferLockBaseAddress(B, 0);
		for (int32 P = 0; P < 2; P++) // the luma plane, then the interleaved chroma (half as many rows)
		{
			uint8* D = (uint8*)CVPixelBufferGetBaseAddressOfPlane(B, P); const size_t Stride = CVPixelBufferGetBytesPerRowOfPlane(B, P);
			const uint8* S = Nv12 + (P ? F->W * F->H : 0); const int32 Rows = P ? F->H / 2 : F->H;
			for (int32 Y = 0; Y < Rows; Y++) FMemory::Memcpy(D + Y * Stride, S + Y * F->W, F->W);
		}
		CVPixelBufferUnlockBaseAddress(B, 0);
		const BOOL Ok = [F->Adaptor appendPixelBuffer:B withPresentationTime:CMTimeMake((int64)Index * 1000, (int32)lround(F->Fps * 1000))];
		CVPixelBufferRelease(B);
		if (!Ok) { NSLog(@"RefluxVideo: a frame was refused: %@", F->Writer.error); return -12; }
		return 0;
	}
}

int32 DGImportIOS::VideoEnd(void* Film)
{
	FFilm* F = (FFilm*)Film; if (!F) return -1;
	int32 R = 0;
	@autoreleasepool
	{
		[F->In markAsFinished];
		dispatch_semaphore_t S = dispatch_semaphore_create(0);
		[F->Writer finishWritingWithCompletionHandler:^{ dispatch_semaphore_signal(S); }];
		if (!Wait(S, 600) || F->Writer.status != AVAssetWriterStatusCompleted) { NSLog(@"RefluxVideo: the film could not be finished: %@", F->Writer.error); R = -20; }
		dispatch_release(S);
	}
	Free(F); return R;
}

int32 DGImportIOS::VideoShrink(const uint8* Src, const uint8* Dst, int32 Height)
{
	@autoreleasepool
	{
		AVURLAsset* A = [AVURLAsset URLAssetWithURL:[NSURL fileURLWithPath:[NSString stringWithUTF8String:(const char*)Src]] options:nil];
		AVAssetTrack* V = [A tracksWithMediaType:AVMediaTypeVideo].firstObject;
		if (!V) { NSLog(@"RefluxVideo: no picture track in %s", Src); return -3; }
		AVMutableComposition* C = [AVMutableComposition composition]; // the picture only, as on the other systems
		AVMutableCompositionTrack* T = [C addMutableTrackWithMediaType:AVMediaTypeVideo preferredTrackID:kCMPersistentTrackID_Invalid];
		if (![T insertTimeRange:CMTimeRangeMake(kCMTimeZero, A.duration) ofTrack:V atTime:kCMTimeZero error:nil]) return -4;
		T.preferredTransform = V.preferredTransform;
		NSString* Preset = Height >= 2160 ? AVAssetExportPreset3840x2160 : Height >= 1080 ? AVAssetExportPreset1920x1080 : Height >= 720 ? AVAssetExportPreset1280x720 : Height >= 540 ? AVAssetExportPreset960x540 : AVAssetExportPreset640x480;
		AVAssetExportSession* X = [[AVAssetExportSession alloc] initWithAsset:C presetName:Preset];
		if (!X) return -5;
		NSURL* Out = [NSURL fileURLWithPath:[NSString stringWithUTF8String:(const char*)Dst]];
		[NSFileManager.defaultManager removeItemAtURL:Out error:nil];
		X.outputURL = Out; X.outputFileType = AVFileTypeMPEG4; X.shouldOptimizeForNetworkUse = NO;
		dispatch_semaphore_t S = dispatch_semaphore_create(0);
		[X exportAsynchronouslyWithCompletionHandler:^{ dispatch_semaphore_signal(S); }];
		const bool bDone = Wait(S, 1800); dispatch_release(S);
		const int32 R = bDone && X.status == AVAssetExportSessionStatusCompleted ? 0 : -6;
		if (R) NSLog(@"RefluxVideo: the film could not be made smaller: %@", X.error);
		[X release]; return R;
	}
}

// ---- the picker

static NSURL* GPicked = nil; // retained while its files are read

@interface DGPickerDelegate : NSObject <UIDocumentPickerDelegate>
@property (nonatomic, copy) void (^done)(NSString*);
@end
@implementation DGPickerDelegate
- (void)documentPicker:(UIDocumentPickerViewController*)P didPickDocumentsAtURLs:(NSArray<NSURL*>*)Urls
{
	NSURL* U = Urls.firstObject; DGImportIOS::EndPick();
	if (U && [U startAccessingSecurityScopedResource]) GPicked = [U retain];
	self.done(U ? U.path : @""); self.done = nil;
}
- (void)documentPickerWasCancelled:(UIDocumentPickerViewController*)P { self.done(@""); self.done = nil; }
- (void)dealloc { [_done release]; [super dealloc]; }
@end

void DGImportIOS::Pick(TFunction<void(const FString&)> Done)
{
	TFunction<void(const FString&)>* D = new TFunction<void(const FString&)>(MoveTemp(Done));
	dispatch_async(dispatch_get_main_queue(), ^{
		static DGPickerDelegate* Delegate = [DGPickerDelegate new]; // lives as long as the app
		Delegate.done = ^(NSString* Path) { (*D)(FString(Path)); delete D; };
		UIDocumentPickerViewController* P = [[UIDocumentPickerViewController alloc] initForOpeningContentTypes:@[UTTypeFolder, UTTypeZIP] asCopy:NO];
		P.delegate = Delegate; P.allowsMultipleSelection = NO; P.modalPresentationStyle = UIModalPresentationFormSheet;
		UIWindow* W = nil; for (UIScene* Sc in UIApplication.sharedApplication.connectedScenes) if ([Sc isKindOfClass:UIWindowScene.class]) for (UIWindow* X in ((UIWindowScene*)Sc).windows) if (X.isKeyWindow || !W) W = X;
		UIViewController* Top = W.rootViewController; while (Top.presentedViewController) Top = Top.presentedViewController;
		[Top presentViewController:P animated:YES completion:nil]; [P release];
	});
}

void DGImportIOS::EndPick() { if (GPicked) { [GPicked stopAccessingSecurityScopedResource]; [GPicked release]; GPicked = nil; } }

FString DGImportIOS::Libraries() { return FString(NSBundle.mainBundle.privateFrameworksPath); }
#endif
