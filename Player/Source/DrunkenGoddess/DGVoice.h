#pragma once
#include "CoreMinimal.h"
#include "Sound/SoundEffectSubmix.h"
#include "DGVoice.generated.h"

/** One echo of the voice (BCS_VoiceReflectionTap). */
USTRUCT() struct FDGVoiceTap { GENERATED_BODY() UPROPERTY() float DelayMs = 0; UPROPERTY() float HighPassHz = 0; UPROPERTY() float LowPassHz = 0; UPROPERTY() float GainDb = 0; };
USTRUCT() struct FDGVoiceEchoSettings { GENERATED_BODY() UPROPERTY() TArray<FDGVoiceTap> Taps; };

/** BCS_SubmixEffectVoiceReflections: every tap is delayed, high-passed, low-passed (Butterworth, second order) and added up; nothing dry comes out. */
class FDGVoiceEcho : public FSoundEffectSubmix
{
public:
	virtual void Init(const FSoundEffectSubmixInitData& D) override { Rate = D.SampleRate; Build(); }
	virtual void OnPresetChanged() override;
	virtual void OnProcessAudio(const FSoundEffectSubmixInputData& In, FSoundEffectSubmixOutputData& Out) override;
private:
	struct FBiquad { float B0 = 1, B1 = 0, B2 = 0, A1 = 0, A2 = 0, Z1 = 0, Z2 = 0; float Do(float X) { const float Y = X * B0 + Z1; Z1 = X * B1 - Y * A1 + Z2; Z2 = X * B2 - Y * A2; return Y; } };
	struct FLine { TArray<float> Buf; int32 At = 0; FBiquad Hp, Lp; };
	void Build(); float Rate = 48000; int32 Chans = 0; FDGVoiceEchoSettings S; TArray<FLine> Lines; /* taps x channels */ TArray<float> Gain;
};
UCLASS() class UDGVoiceEchoPreset : public USoundEffectSubmixPreset { GENERATED_BODY() public: EFFECT_PRESET_METHODS(DGVoiceEcho) UPROPERTY() FDGVoiceEchoSettings Settings; };
