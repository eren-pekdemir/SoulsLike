#pragma once
#include "CoreMinimal.h"
#include "SLCombatTypes.generated.h"

UENUM(BlueprintType)
enum class ESLAttackType : uint8 { Light, Heavy, Kick };

// Saldırı rengi: yalnızca yeteneğin son vuruşunda geçerli. Mavi = parry'le (boss sendeler),
// kırmızı = kaç (parry tutmaz, blok kırılır), renksiz = sıradan vuruş.
UENUM(BlueprintType)
enum class ESLAttackColor : uint8 { None, Blue, Red };

UENUM(BlueprintType)
enum class ESLHitResult : uint8 { Hit, Blocked, GuardBroken, Knockdown, Parried };

// Hasar alan karakterin tepkisi: irkilme, sendeleme tepkisinin tekrarı ya da hiçbiri
enum class ESLHitReaction : uint8 { None, HitReact, StaggerReplay };

// Karakter sesi (efor, acı, ölüm)
UENUM(BlueprintType)
enum class ESLVoice : uint8 { Attack, Pain, Death };

// Bitiricinin hangi duruştaki kurbana uygulanabileceği
UENUM(BlueprintType)
enum class ESLFinisherPose : uint8
{
	None,       // bitirilemez
	Standing,   // sendeliyor ve canı eşiğin altında
	Lying       // sırtüstü yerde (State.Down)
};
