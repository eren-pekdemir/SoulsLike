#include "Combat/SLCinematics.h"

namespace SLCinematics
{
	namespace
	{
		// Animasyon temposu: yürüme 1.07 sn'de 2 adım (164 cm/sn), koşu 0.67 sn'de 2 adım (493 cm/sn)
		constexpr float CineWalkSpeed = 164.f;
		constexpr float CineWalkStride = 88.f;
		constexpr float CineRunSpeed = 493.f;
		constexpr float CineRunStride = 165.f;
		constexpr float CineMinStepSpeed = 40.f;
	}

	float BannerAlpha(float Elapsed, float Duration, float Fade)
	{
		if (Elapsed <= 0.f || Elapsed >= Duration) return 0.f;
		const float SafeFade = FMath::Max(Fade, KINDA_SMALL_NUMBER);
		const float In = Elapsed / SafeFade;
		const float Out = (Duration - Elapsed) / SafeFade;
		return FMath::Clamp(FMath::Min(In, Out), 0.f, 1.f);
	}

	FVector IntroCameraLocation(const FVector& BossFeet, const FVector& BossForward, float Distance, float Height,
		float SideDegrees, float PushIn, float Alpha)
	{
		const FVector Forward = BossForward.GetSafeNormal2D().IsNearlyZero() ? FVector::ForwardVector : BossForward.GetSafeNormal2D();
		const FVector Dir = Forward.RotateAngleAxis(SideDegrees, FVector::UpVector);
		const float Eased = FMath::InterpEaseInOut(0.f, 1.f, FMath::Clamp(Alpha, 0.f, 1.f), 2.f);
		const float Dist = FMath::Max(Distance - PushIn * Eased, 10.f);
		return BossFeet + Dir * Dist + FVector(0.f, 0.f, Height);
	}

	float FootstepStride(float Speed)
	{
		return FMath::GetMappedRangeValueClamped(FVector2f(CineWalkSpeed, CineRunSpeed), FVector2f(CineWalkStride, CineRunStride), Speed);
	}

	bool AdvanceFootstep(float& Travelled, float Speed, float DeltaSeconds, float Stride)
	{
		if (Speed < CineMinStepSpeed || Stride <= 0.f)
		{
			Travelled = 0.f;   // durunca baştan: ilk adım hemen değil, yarım adım sonra
			return false;
		}
		Travelled += Speed * DeltaSeconds;
		if (Travelled < Stride) return false;
		Travelled -= Stride;
		return true;
	}
}
