// PBZ tuşları: Shift kaçış, F ağır, orta tık kilit; sağ tık basılıyken F / sol tık = skill 1 / skill 2.

#include "Characters/SLPlayerCharacter.h"
#include "EnhancedActionKeyMapping.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SLPbzInputTestHelpers
{
	constexpr EAutomationTestFlags PbzInputTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

	// Eylem bu tuşa bağlı mı (akor/değiştirici olmadan basit eşleme yeter)
	bool IsMapped(const UInputMappingContext* Context, const TCHAR* ActionName, const FKey& Key)
	{
		for (const FEnhancedActionKeyMapping& Mapping : Context->GetMappings())
		{
			if (Mapping.Action && Mapping.Action->GetName() == ActionName && Mapping.Key == Key) return true;
		}
		return false;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLPbzAttackChords, "SoulsLike.Input.Pbz.RightClickChordsPickSkills",
	SLPbzInputTestHelpers::PbzInputTestFlags)
bool FSLPbzAttackChords::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("sol tık = hafif"), ASLPlayerCharacter::ResolveAttackInput(ESLAttackButton::Light, false) == ESLAttackInput::Light);
	TestTrue(TEXT("F = ağır"), ASLPlayerCharacter::ResolveAttackInput(ESLAttackButton::Heavy, false) == ESLAttackInput::Heavy);
	TestTrue(TEXT("sağ tık + F = skill 1"), ASLPlayerCharacter::ResolveAttackInput(ESLAttackButton::Heavy, true) == ESLAttackInput::Skill1);
	TestTrue(TEXT("sağ tık + sol tık = skill 2"), ASLPlayerCharacter::ResolveAttackInput(ESLAttackButton::Light, true) == ESLAttackInput::Skill2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSLPbzKeyLayout, "SoulsLike.Input.Pbz.KeyLayout",
	SLPbzInputTestHelpers::PbzInputTestFlags)
bool FSLPbzKeyLayout::RunTest(const FString& Parameters)
{
	using namespace SLPbzInputTestHelpers;
	const UInputMappingContext* Context = LoadObject<UInputMappingContext>(nullptr, TEXT("/Game/SoulsLike/Input/IMC_Default.IMC_Default"));
	if (!TestNotNull(TEXT("IMC_Default"), Context)) return false;

	TestTrue(TEXT("Shift = kaçış"), IsMapped(Context, TEXT("IA_Dodge"), EKeys::LeftShift));
	TestFalse(TEXT("Space artık kaçış değil"), IsMapped(Context, TEXT("IA_Dodge"), EKeys::SpaceBar));
	TestTrue(TEXT("orta tık = kilit"), IsMapped(Context, TEXT("IA_LockOn"), EKeys::MiddleMouseButton));
	TestTrue(TEXT("F = ağır"), IsMapped(Context, TEXT("IA_HeavyAttack"), EKeys::F));
	TestFalse(TEXT("sol tık + Shift akoru kalktı"), IsMapped(Context, TEXT("IA_HeavyAttack"), EKeys::LeftMouseButton));
	TestFalse(TEXT("ağır değiştiricisi kalktı"), IsMapped(Context, TEXT("IA_HeavyModifier"), EKeys::LeftShift));
	TestTrue(TEXT("sol tık = hafif"), IsMapped(Context, TEXT("IA_LightAttack"), EKeys::LeftMouseButton));
	TestTrue(TEXT("sağ tık = blok"), IsMapped(Context, TEXT("IA_Block"), EKeys::RightMouseButton));

	// Oyuncu ağır tuşunu dinliyor (skill yok: 4. tur, sadece kombolar)
	const UClass* PlayerClass = LoadClass<ASLPlayerCharacter>(nullptr, TEXT("/Game/SoulsLike/BP_SLPlayer.BP_SLPlayer_C"));
	const ASLPlayerCharacter* Player = PlayerClass ? PlayerClass->GetDefaultObject<ASLPlayerCharacter>() : nullptr;
	if (!TestNotNull(TEXT("BP_SLPlayer"), Player)) return false;
	TestTrue(TEXT("ağır tuşu atanmış"), Player->HasHeavyAttackInput());
	return true;
}

#endif
