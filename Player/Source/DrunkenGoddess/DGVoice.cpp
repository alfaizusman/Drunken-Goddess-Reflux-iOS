#include "DGVoice.h"

void FDGVoiceEcho::OnPresetChanged() { GET_EFFECT_SETTINGS(DGVoiceEcho); S = Settings; Build(); }
void FDGVoiceEcho::Build()
{
	Lines.Reset(); Gain.Reset(); if (Chans <= 0 || Rate <= 0) return;
	for (const FDGVoiceTap& T : S.Taps)
	{
		FLine L; L.Buf.SetNumZeroed(FMath::RoundToInt(FMath::Clamp(T.DelayMs, 0.f, 500.f) * Rate * .001f)); Gain.Add(FMath::Pow(10.f, T.GainDb * .05f));
		for (int32 K = 0; K < 2; ++K)
		{
			const float Hz = K ? T.LowPassHz : T.HighPassHz; if (Hz <= 0) continue;
			const float W = UE_TWO_PI * FMath::Max(FMath::Min(Rate * .49f, Hz), 1.f) / Rate, C = FMath::Cos(W), A = FMath::Sin(W) * UE_INV_SQRT_2, N = 1 / (1 + A);
			FBiquad& Q = K ? L.Lp : L.Hp; Q.B0 = Q.B2 = (K ? 1 - C : 1 + C) * .5f * N; Q.B1 = (K ? 1 - C : -(1 + C)) * N; Q.A1 = -2 * C * N; Q.A2 = (1 - A) * N;
		}
		for (int32 I = 0; I < Chans; ++I) Lines.Add(L);
	}
}
void FDGVoiceEcho::OnProcessAudio(const FSoundEffectSubmixInputData& In, FSoundEffectSubmixOutputData& Out)
{
	if (In.NumChannels != Chans) { Chans = In.NumChannels; Build(); }
	const float* X = In.AudioBuffer->GetData(); float* Y = Out.AudioBuffer->GetData();
	for (int32 F = 0; F < In.NumFrames; ++F) for (int32 C = 0; C < Chans; ++C)
	{
		const float V = X[F * Chans + C]; float Sum = 0;
		for (int32 T = 0; T < Gain.Num(); ++T)
		{
			FLine& L = Lines[T * Chans + C]; float D = V; if (L.Buf.Num()) { D = L.Buf[L.At]; L.Buf[L.At] = V; if (++L.At >= L.Buf.Num()) L.At = 0; }
			Sum += L.Lp.Do(L.Hp.Do(D)) * Gain[T];
		}
		Y[F * Chans + C] = Sum;
	}
}
