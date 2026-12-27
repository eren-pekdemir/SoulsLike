// Yeteneklerin ortak hareket parçaları: ayak hizası, sabit hızlı kayma ve montajın kendi hareketini susturma.

#pragma once

#include "Animation/AnimEnums.h"
#include "CoreMinimal.h"
#include "GameFramework/RootMotionSource.h"

class ACharacter;

namespace SLMovement
{
	/** Kapsülün altı: ayak dibi efektleri burada çıkar */
	SOULSLIKE_API FVector FeetLocation(const ACharacter& Character);

	/**
	 * Duration boyunca Direction yönünde toplam Distance cm kaydıran kuvvet (henüz uygulanmamış).
	 * Bitince hız EndVelocity olur. Varsayılan: karakterin kendi hareketinin yerine geçer.
	 */
	SOULSLIKE_API TSharedRef<FRootMotionSource_ConstantForce> MakeDash(FName Name, const FVector& Direction, float Distance,
		float Duration, const FVector& EndVelocity = FVector::ZeroVector);
}

/** Montajın kök hareketini geçici olarak yok sayar (gövdeyi fizik taşırken); eski hali saklar ve geri koyar. */
struct SOULSLIKE_API FSLRootMotionMute
{
	void Set(const ACharacter* Character, bool bMute);

private:
	TEnumAsByte<ERootMotionMode::Type> SavedMode = ERootMotionMode::RootMotionFromMontagesOnly;
	bool bMuted = false;
};
