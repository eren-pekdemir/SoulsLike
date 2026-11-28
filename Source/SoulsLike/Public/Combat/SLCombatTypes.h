#pragma once
#include "CoreMinimal.h"
#include "SLCombatTypes.generated.h"

UENUM(BlueprintType)
enum class ESLAttackType : uint8 { Light, Heavy, Kick };

UENUM(BlueprintType)
enum class ESLHitResult : uint8 { Hit, Blocked, GuardBroken };
