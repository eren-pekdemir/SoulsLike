// Fatal attack: eşli animasyonlarda kılıç kurbanın gövdesine girmeli (yanından geçmemeli).
// Gerçek hizalama: kurban orijinde saldırana bakar, saldıran Distance önde ona bakar (AttackerYawOffset, SideOffset ile).

#include "Abilities/SLFinisherAbility.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Characters/SLEnemyCharacter.h"
#include "Characters/SLPlayerCharacter.h"
#include "Combat/SLCombatComponent.h"
#include "AI/SLEnemyBrainComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/AutomationTest.h"
#include "SLTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SLFinisherBladeTestHelpers
{
	constexpr float ContactThreshold = 10.f;   // bıçak gövde ekseninden bu kadar yakın: içinde

	struct FBladePass
	{
		float BestDistance = TNumericLimits<float>::Max();   // kılıç ucu - gövde ekseni (cm)
		float BestTime = -1.f;
		FVector TipLocal = FVector::ZeroVector;               // kurbana göre (X ileri, Y sağ, Z yukarı)
		TArray<FVector> TipByAttacker;                        // her karede uç, saldıranın başlangıç duruşuna göre
		TArray<FVector> TipByVictim;                          // her karede uç, kurbanın gövde eksenine göre
		TArray<float> BladeToBody;                            // her karede bıçak (kabza-uç) ile gövde ekseni arası (cm)

		// Bıçağın gövdeye ilk girdiği an (Threshold cm içinde); yoksa -1
		// Hazırlık (ilk ContactSearchFrom sn) sayılmaz: yandaki kılıç başta gövdeye değebilir
		float FirstContact(float Threshold, float Step) const
		{
			for (int32 f = FMath::CeilToInt(0.6f / Step); f < BladeToBody.Num(); ++f) if (BladeToBody[f] <= Threshold) return f * Step;
			return -1.f;
		}
		// [From, To] saniyeleri arasında ortalama bıçak-gövde uzaklığı
		float MeanBetween(float From, float To, float Step) const
		{
			float Sum = 0.f; int32 N = 0;
			for (int32 f = FMath::Max(0, FMath::FloorToInt(From / Step)); f < BladeToBody.Num() && f * Step <= To; ++f) { Sum += BladeToBody[f]; ++N; }
			return N > 0 ? Sum / N : TNumericLimits<float>::Max();
		}
	};

	void SpawnFloor(UWorld* World)
	{
		UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		AStaticMeshActor* Floor = World->SpawnActor<AStaticMeshActor>(FVector(0.f, 0.f, -50.f), FRotator::ZeroRotator);
		if (!Floor || !Cube) return;
		if (!Floor->HasActorBegunPlay()) Floor->DispatchBeginPlay();
		Floor->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
		Floor->GetStaticMeshComponent()->SetStaticMesh(Cube);
		Floor->SetActorScale3D(FVector(60.f, 60.f, 1.f));
	}

	// Kılıç ucunun gövde eksenine (pelvis-boyun) en yakın geçişi
	FBladePass MeasurePass(const FSLFinisherEntry& Entry, UAnimMontage* VictimMontage)
	{
		FBladePass Pass;
		FSLTestWorld World;
		SpawnFloor(World.Get());
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		UClass* PlayerClass = LoadClass<ASLPlayerCharacter>(nullptr, TEXT("/Game/SoulsLike/BP_SLPlayer.BP_SLPlayer_C"));
		UClass* BossClass = LoadClass<ASLEnemyCharacter>(nullptr, TEXT("/Game/SoulsLike/Enemies/BP_SLEnemy_Swordsman.BP_SLEnemy_Swordsman_C"));
		const FVector Attacker = USLFinisherAbility::FinisherAttackerLocation(FVector(0, 0, 100), FVector::ForwardVector, Entry);
		ASLEnemyCharacter* Boss = World.Get()->SpawnActor<ASLEnemyCharacter>(BossClass, FVector(0, 0, 100), FRotator::ZeroRotator, Params);
		ASLPlayerCharacter* Player = World.Get()->SpawnActor<ASLPlayerCharacter>(PlayerClass, Attacker,
			FRotator(0.f, 180.f + Entry.AttackerYawOffset, 0.f), Params);
		if (!Player || !Boss) return Pass;
		for (ACharacter* C : { static_cast<ACharacter*>(Player), static_cast<ACharacter*>(Boss) })
		{
			if (!C->HasActorBegunPlay()) C->DispatchBeginPlay();
			if (!C->GetController()) C->SpawnDefaultController();
			C->GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
			C->GetMesh()->InitAnim(true);
		}
		if (USLEnemyBrainComponent* Brain = Boss->GetBrain()) Brain->SetComponentTickEnabled(false);
		constexpr float Step = 1.f / 60.f;
		World.Advance(0.2f, Step);
		// Yerleşme sonrası tam hizalı başla (bitiricinin hizalaması gibi)
		Player->SetActorLocation(FVector(Attacker.X, Attacker.Y, Player->GetActorLocation().Z));
		Player->SetActorRotation(FRotator(0.f, 180.f + Entry.AttackerYawOffset, 0.f));
		Boss->SetActorRotation(FRotator::ZeroRotator);

		Player->PlayAnimMontage(Entry.AttackerMontage);
		if (VictimMontage) Boss->PlayAnimMontage(VictimMontage);
		const USLCombatComponent* Combat = Player->FindComponentByClass<USLCombatComponent>();
		const UStaticMeshComponent* Weapon = Player->GetWeaponMesh();
		USkeletalMeshComponent* BossMesh = Boss->GetMesh();
		if (!Combat || !Weapon || !Entry.AttackerMontage) return Pass;

		const float Length = Entry.AttackerMontage->GetPlayLength();
		const FTransform AttackerStart(Player->GetActorQuat(), Player->GetActorLocation());
		for (float T = 0.f; T < Length; T += Step)
		{
			World.Advance(Step, Step);
			const FVector Tip = Weapon->GetComponentTransform().TransformPosition(Combat->GetBladeEnd());
			const FVector Pelvis = BossMesh->GetSocketLocation(TEXT("pelvis"));
			const FVector Neck = BossMesh->GetSocketLocation(TEXT("neck_01"));
			const FVector OnAxis = FMath::ClosestPointOnSegment(Tip, Pelvis, Neck);
			const float Dist = FVector::Dist(Tip, OnAxis);
			const FVector Hilt = Weapon->GetComponentTransform().TransformPosition(Combat->GetBladeStart());
			FVector OnBlade, OnBody;
			FMath::SegmentDistToSegmentSafe(Hilt, Tip, Pelvis, Neck, OnBlade, OnBody);
			Pass.BladeToBody.Add(FVector::Dist(OnBlade, OnBody));
			Pass.TipByAttacker.Add(AttackerStart.InverseTransformPosition(Tip));
			Pass.TipByVictim.Add(FTransform(Boss->GetActorQuat(), OnAxis).InverseTransformPosition(Tip));
			if (Dist < Pass.BestDistance)
			{
				Pass.BestDistance = Dist;
				Pass.BestTime = T;
				Pass.TipLocal = FTransform(Boss->GetActorQuat(), OnAxis).InverseTransformPosition(Tip);
			}
		}
		return Pass;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLFinisherBladeEnters, "SoulsLike.Combat.Finisher.BladeEntersVictim",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSLFinisherBladeEnters::RunTest(const FString& Parameters)
{
	const UClass* FinisherClass = LoadClass<USLFinisherAbility>(nullptr, TEXT("/Game/SoulsLike/GAS/Ability/GA_Finisher.GA_Finisher_C"));
	if (!TestNotNull(TEXT("bitirici"), FinisherClass)) return false;
	const TArray<FSLFinisherEntry>& Entries = FinisherClass->GetDefaultObject<USLFinisherAbility>()->GetFinishers();
	for (int32 i = 0; i < Entries.Num(); ++i)
	{
		const FSLFinisherEntry& Entry = Entries[i];
		if (Entry.Pose != ESLFinisherPose::Standing || !Entry.BossVictimMontage) continue;
		// Fatal attack öldürür (ölüm montajı); eski "boss sağ kalır" tepkisi de hizalı kalsın
		for (UAnimMontage* VictimMontage : { Entry.VictimMontage.Get(), Entry.BossVictimMontage.Get() })
		{
		const SLFinisherBladeTestHelpers::FBladePass Pass = SLFinisherBladeTestHelpers::MeasurePass(Entry, VictimMontage);
		constexpr float Step = 1.f / 60.f;
		const float Contact = Pass.FirstContact(SLFinisherBladeTestHelpers::ContactThreshold, Step);
		const float Held = Pass.MeanBetween(Entry.ImpactTime, Entry.ImpactTime + 0.4f, Step);
		const FString Name = FString::Printf(TEXT("%d/%s"), i, *GetNameSafe(VictimMontage));
		AddInfo(FString::Printf(TEXT("FINBLADE %s: ilk temas %.2f, darbede bıçak-gövde ort. %.1f cm"), *Name, Contact, Held));
		TestTrue(*FString::Printf(TEXT("%s: kılıç gövdeye girer (%.1f cm)"), *Name, Held), Held <= SLFinisherBladeTestHelpers::ContactThreshold);
		TestTrue(*FString::Printf(TEXT("%s: darbe anı ilk temasta (%.2f / %.2f)"), *Name, Entry.ImpactTime, Contact),
			Contact >= 0.f && FMath::Abs(Entry.ImpactTime - Contact) <= 0.15f);
		}
	}
	return true;
}

#endif
