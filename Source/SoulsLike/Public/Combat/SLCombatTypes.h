#pragma once
#include "CoreMinimal.h"
#include "SLCombatTypes.generated.h"

UENUM(BlueprintType)
enum class ESLAttackType : uint8 { Light, Heavy, Kick };

UENUM(BlueprintType)
enum class ESLHitResult : uint8 { Hit, Blocked, GuardBroken, Knockdown, Parried };

// Bitiricinin hangi duruştaki kurbana uygulanabileceği
UENUM(BlueprintType)
enum class ESLFinisherPose : uint8
{
	None,       // bitirilemez
	Standing,   // sendeliyor ve canı eşiğin altında
	Lying       // sırtüstü yerde (State.Down)
};
