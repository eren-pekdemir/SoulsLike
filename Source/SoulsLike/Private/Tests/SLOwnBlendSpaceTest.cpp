// Herkes aynı ABP'yi kullanır; yürüme/duruş blend space'i karakterin kendi ayarından gelmeli
// (ABP'deki düğümler sabit bir blend space'e bağlı; karakterin ayarı geçerli olmalı).

#include "Animation/AnimInstance.h"
#include "Animation/BlendSpace.h"
#include "Characters/SLEnemyCharacter.h"
#include "Characters/SLPlayerCharacter.h"
#include "Misc/AutomationTest.h"
#include "SLTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SLOwnBlendSpaceTestHelpers
{
	// Karakteri biraz çalıştır, oynayan blend space'leri döndür
	TArray<FString> PlayingAssets(FSLTestWorld& World, ASLCharacterBase* Character)
	{
		if (!Character->HasActorBegunPlay()) Character->DispatchBeginPlay();
		Character->GetMesh()->InitAnim(true);
		for (int32 i = 0; i < 5; ++i)
		{
			World.Advance(0.05f);
			Character->GetMesh()->TickAnimation(0.05f, false);
		}
		TArray<FString> Names;
		if (UAnimInstance* Anim = Character->GetMesh()->GetAnimInstance())
		{
			for (const FAnimTickRecord& Record : Anim->GetUngroupedActivePlayersRead()) Names.Add(GetNameSafe(Record.SourceAsset));
			for (const auto& Pair : Anim->GetSyncGroupMapRead())
			{
				for (const FAnimTickRecord& Record : Pair.Value.ActivePlayers) Names.Add(GetNameSafe(Record.SourceAsset));
			}
		}
		return Names;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLOwnBlendSpace, "SoulsLike.Animation.CharacterPlaysOwnBlendSpace",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLOwnBlendSpace::RunTest(const FString& Parameters)
{
	using namespace SLOwnBlendSpaceTestHelpers;
	FSLTestWorld World;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	UClass* PlayerClass = LoadClass<ASLPlayerCharacter>(nullptr, TEXT("/Game/SoulsLike/BP_SLPlayer.BP_SLPlayer_C"));
	UClass* BossClass = LoadClass<ASLEnemyCharacter>(nullptr, TEXT("/Game/SoulsLike/Enemies/BP_SLEnemy_Swordsman.BP_SLEnemy_Swordsman_C"));
	ASLPlayerCharacter* Player = PlayerClass ? World.Get()->SpawnActor<ASLPlayerCharacter>(PlayerClass, FVector(0, 0, 100), FRotator::ZeroRotator, Params) : nullptr;
	ASLEnemyCharacter* Boss = BossClass ? World.Get()->SpawnActor<ASLEnemyCharacter>(BossClass, FVector(600, 0, 100), FRotator::ZeroRotator, Params) : nullptr;
	if (!TestTrue(TEXT("oyuncu ve boss"), Player && Boss)) return false;

	const TArray<FString> PlayerAssets = PlayingAssets(World, Player);
	TestTrue(FString::Printf(TEXT("oyuncu kendi blend space'ini oynar (%s)"), *FString::Join(PlayerAssets, TEXT(","))),
		PlayerAssets.Contains(GetNameSafe(Player->GetFreeBlendSpace())));
	const TArray<FString> BossAssets = PlayingAssets(World, Boss);
	TestTrue(FString::Printf(TEXT("boss kendi blend space'ini oynar (%s)"), *FString::Join(BossAssets, TEXT(","))),
		BossAssets.Contains(GetNameSafe(Boss->GetFreeBlendSpace())));
	return true;
}

#endif
