// Sinematik ve adım sesi için saf hesaplar (test edilebilir, dünyaya dokunmaz).

#pragma once

#include "CoreMinimal.h"

namespace SLCinematics
{
	// Ad kartı saydamlığı: Fade sürede belirir, Duration sonunda Fade sürede söner; dışında 0
	float BannerAlpha(float Elapsed, float Duration, float Fade);

	// Giriş kamerası: bossun önünde (BossForward yönünde), SideDegrees kadar yana kaymış, Distance uzakta,
	// ayaklardan Height yukarıda. Alpha 0 -> 1 boyunca PushIn kadar yaklaşır.
	FVector IntroCameraLocation(const FVector& BossFeet, const FVector& BossForward, float Distance, float Height,
		float SideDegrees, float PushIn, float Alpha);

	// Bu hızda bir adımın boyu (cm): yürüme/koşu animasyonlarının temposundan
	float FootstepStride(float Speed);

	// Alınan yolu biriktirir; bir adım boyu dolunca true (birikimden düşer)
	bool AdvanceFootstep(float& Travelled, float Speed, float DeltaSeconds, float Stride);
}
