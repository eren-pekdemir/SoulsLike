# Boss Sha Chi ve F Skill Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Boss'un Sha Chi'si (Guard) yalnızca oyuncunun blok/parry'siyle erisin, 0'da dolana kadar sendelesin; oyuncunun üçüncü F'si Focus harcayan Flurry olsun.

**Architecture:** Var olan Guard özniteliği, `DrainGuard`/`BreakGuard` ve `State.Staggered` yeniden kullanılır. Gard barlı karakterde `BreakGuard` sabit süreli sendeleme yerine "tükenme" başlatır: Guard 0'dan dolar, dolunca biter. F zinciri `ASLPlayerCharacter`'da saf iki statik kuralla sayılır.

**Tech Stack:** UE 5.8 C++, GAS, Automation tests (`SoulsLike.*`), headless Python (yalnızca içerik ataması).

**Spec:** `docs/superpowers/specs/2026-12-06-boss-shachi-and-f-skill-design.md`

## Global Constraints

- Rakamlar tek yerden ayarlanır: `USLCombatFeelSettings` (Config).
- Tükenme dolum süresi varsayılanı **5 sn**; bu süre boyunca `State.Staggered` açık kalır.
- Mevcut değerler korunur: `BlockGuardDamageLight = 10`, `BlockGuardDamageHeavy = 20`, `ParryGuardDamage = 35` (spec'teki 10/25 öneriydi; mevcut ayarlı değerler kalır — ruling).
- Content (`Content/`) asla commit edilmez; editör açıkken headless içerik değişikliği yapılmaz; derleme editör kapalıyken.
- Testler: `bash .superpowers/sdd/2026-12-03-combat-sparks-sound/run-tests.sh` (tümü yeşil kalmalı).

## Rulings (spec'in açık bıraktığı)

- **Mavi parry** artık gardı tek seferde kırmaz: kısa ceza sendelemesi (mevcut `StaggerDuration` 1.5 sn) + `ParryGuardDamage` erimesi. Tükenme yalnızca Guard 0'a inince. (Tek mavi parry = 5 sn tükenme dövüşü kısaltırdı; spec "uzun sürsün".)
- **Kendi bloğu:** gard barlı karakter (boss ve sıradan düşman) bloklayınca Guard harcamaz.
- Kural tüm gard barlı düşmanlara uygulanır (boss'a özel bayrak yok).

## Review Focus

1. Tükenmiş boss'a ağır vuruş → yere düşer (`State.Down`); kalktığında Guard dolmadıysa hâlâ sendeliyor olmalı.
2. Tükenme sırasında boss ölürse dolum zamanlayıcısı durur, hata/log yok.
3. Tükenmişken tekrar blok/parry erimesi Guard'ı yeniden düşürmemeli ya da tükenmeyi baştan başlatmamalı (dolum sürer).
4. 3. F'de Focus yetmezse ağır vuruş çıkar; 4. F Focus yetiyorsa Flurry'dir.
5. F zinciri penceresi geçtikten sonra basılan F yeniden 1. sayılır.

---

### Task 1: Gard barlı karakterin kendi bloğu Guard harcamaz

**Files:**
- Modify: `Source/SoulsLike/Private/Characters/SLCharacterBase.cpp` (`SpendBlockResource`, `ResolveHit` blok dalı)
- Test: `Source/SoulsLike/Private/Tests/SLGuardDrainTest.cpp`

**Interfaces:**
- Produces: davranış — `ResolveHit` gard barlı savunucu için asla `GuardBroken` döndürmez (kırmızı hariç, o dal değişmez).

- [ ] **Step 1: Failing test** `SoulsLike.Combat.Guard.OwnBlockKeepsGuard`

```cpp
// SpawnGuardDuel; boss bloklar (State_Blocking=1), oyuncu saldırır
Duel.BossASC->SetLooseGameplayTagCount(SLGameplayTags::State_Blocking, 1);
TestTrue(TEXT("boss bloklar"), Duel.Boss->ResolveHit(Duel.Player, ESLAttackType::Heavy) == ESLHitResult::Blocked);
TestEqual(TEXT("kendi bloğu gardı eritmez"), BossGuard(Duel), 100.f, 0.01f);
Duel.BossASC->SetNumericAttributeBase(USLAttributeSet::GetGuardAttribute(), 1.f);
TestTrue(TEXT("az gardla da kırılmaz"), Duel.Boss->ResolveHit(Duel.Player, ESLAttackType::Heavy) == ESLHitResult::Blocked);
TestFalse(TEXT("sendelemez"), Duel.BossASC->HasMatchingGameplayTag(SLGameplayTags::State_Staggered));
```
(Boss oyuncuya bakmalı: duel'de boss 180° döndürülmüş, oyuncu önünde — `IsBlockingAgainst` önden.)

- [ ] **Step 2:** Build, run `SoulsLike.Combat.Guard` → yeni test FAIL (guard 50 / GuardBroken).
- [ ] **Step 3:** `SpendBlockResource`'ta `bUseGuardBar` dalı Guard'a dokunmadan `Attributes->GetMaxGuard()` döner (`LastGuardHitTime` güncellemesi de kalkar). Var olan, düşman bloğunun gard erittiğini varsayan test varsa (grep `GuardDamageLight|GuardDamageHeavy` testlerde) yeni kurala göre güncelle ve ledger'a yaz.
- [ ] **Step 4:** Tüm suite yeşil.
- [ ] **Step 5:** Commit yok (kullanıcı onayı bekler); ledger'a not.

### Task 2: Tükenme — Guard 0'da dolana kadar sendeleme

**Files:**
- Modify: `Source/SoulsLike/Public/Characters/SLCharacterBase.h`, `Private/Characters/SLCharacterBase.cpp` (`BreakGuard`, `ReceiveParried`, `ResolveHit` knockdown dalı)
- Modify: `Source/SoulsLike/Public/Combat/SLCombatFeelSettings.h`
- Test: `Source/SoulsLike/Private/Tests/SLGuardDrainTest.cpp`

**Interfaces:**
- Produces:
  - `USLCombatFeelSettings::ShaChiExhaustRefillTime` — `UPROPERTY(Config, EditAnywhere, Category="Parry", meta=(ClampMin="0.1")) float = 5.f`
  - `static float ASLCharacterBase::ExhaustRefillPerSecond(float MaxGuard, float RefillTime)` → `MaxGuard / max(RefillTime, 0.1)`
  - `bool ASLCharacterBase::IsExhausted() const`
  - `void ASLCharacterBase::AdvanceExhaustion(float DeltaSeconds)` (public; zamanlayıcı `GuardRegenInterval` ile çağırır, test doğrudan çağırır)

- [ ] **Step 1: Failing tests**
  - `SoulsLike.Combat.Guard.ExhaustRefillRate`: `ExhaustRefillPerSecond(100, 5) == 20`; `(100, 0) == 1000` (0.1 tabanı).
  - `SoulsLike.Combat.Guard.ExhaustedUntilRefilled`: boss Guard 1 → oyuncu bloklar → `IsExhausted()`, staggered, Guard < 1. `AdvanceExhaustion(2.5f)` → Guard ≈ 50 (±0.5), hâlâ staggered. `AdvanceExhaustion(2.6f)` → Guard == 100, `IsExhausted()` false, staggered değil.
  - `SoulsLike.Combat.Guard.ExhaustSurvivesKnockdown`: tükenmiş boss'a `ResolveHit(Player, Heavy)` → `Knockdown`; `AdvanceExhaustion(1.f)` sonra `State.Down` yoksa staggered tekrar açık (Review Focus 1). (`State.Down` tag'i test dünyasında konmaz → tick tag'i geri koyar.)
  - `SoulsLike.Combat.Guard.ExhaustNotRestartedByDrain`: tükenmişken Guard 40'a dolmuşken oyuncu yine bloklar → Guard 40 kalır (erime yok), tükenme sürer (Review Focus 3).
  - `SoulsLike.Combat.Guard.BlueParryShortStagger`: Guard 100, `Boss->ReceiveParried(Player, Blue)` → staggered, Guard == 65, `IsExhausted()` false.
- [ ] **Step 2:** Build + run `SoulsLike.Combat.Guard` → yeni testler FAIL (derleme hatası da RED sayılır).
- [ ] **Step 3: Implement**
  - `BreakGuard`: gard barlıda Guard'ı 0 yapar, `bExhausted = true`, `State.Staggered = 1`, sabit `StaggerTimer` **kurmaz**, `ExhaustTimer`'ı (`GuardRegenInterval`, looping) başlatır, `Event_Stagger` gönderir. Gard barsız (oyuncu) eski davranış.
  - `AdvanceExhaustion(Dt)`: ölü ise zamanlayıcıyı temizle ve çık; Guard += rate·Dt (Max'a kırp); `State.Down` yoksa `State.Staggered = 1` tut; Guard ≥ Max ise `bExhausted = false`, `State.Staggered = 0`, zamanlayıcı temizlenir.
  - `DrainGuard`: `bExhausted` iken hiçbir şey yapmaz, `false` döner.
  - `ReceiveParried` mavi dalı: `BeginStaggerWindow()` + `DrainGuard(ParryGuardDamage)`; `BreakGuard` doğrudan çağrılmaz.
  - `ResolveHit` knockdown dalındaki `EndStaggerWindow()` tükenmeyi bitirmez (bExhausted ve zamanlayıcı sürer).
- [ ] **Step 4:** Suite yeşil. `SLAttackColorTest` mavi parry'nin hemen gard kırdığını varsayıyorsa ruling'e göre güncelle, ledger'a yaz.

### Task 3: Üçüncü F = Flurry (Focus yetiyorsa)

**Files:**
- Modify: `Source/SoulsLike/Public/Characters/SLPlayerCharacter.h`, `Private/Characters/SLPlayerCharacter.cpp` (`HeavyAttack`)
- Test: `Source/SoulsLike/Private/Tests/SLHeavyChainTest.cpp` (yeni)
- Content: `BP_SLPlayer` → `HeavyChainSkill = GA_1H_Skill_Flurry` (headless, editör kapalı)

**Interfaces:**
- Produces:
  - `static int32 ASLPlayerCharacter::NextHeavyPress(int32 PreviousPresses, float SecondsSinceLastPress, float ChainWindow)` → pencere içindeyse `Previous+1`, değilse `1`
  - `static bool ASLPlayerCharacter::HeavyPressFiresSkill(int32 PressIndex, float Focus, float SkillCost)` → `PressIndex >= 3 && Focus >= SkillCost`
  - `UPROPERTY(EditDefaultsOnly, Category="Skill") TSubclassOf<UGameplayAbility> HeavyChainSkill`
  - `UPROPERTY(EditDefaultsOnly, Category="Skill", meta=(ClampMin="0")) float HeavyChainWindow = 1.5f`
  - `TSubclassOf<UGameplayAbility> GetHeavyChainSkill() const`

- [ ] **Step 1: Failing tests**
  - `SoulsLike.Player.HeavyChain.CountsPresses`: `NextHeavyPress(0, 99, 1.5) == 1`; `(1, 0.4, 1.5) == 2`; `(2, 1.2, 1.5) == 3`; `(2, 1.6, 1.5) == 1` (Review Focus 5).
  - `SoulsLike.Player.HeavyChain.ThirdPressIsSkill`: `HeavyPressFiresSkill(3, 60, 50)` true; `(2, 100, 50)` false; `(3, 40, 50)` false; `(4, 60, 50)` true (Review Focus 4).
  - `SoulsLike.Player.HeavyChain.FlurryAssigned`: `BP_SLPlayer` CDO `GetHeavyChainSkill()` `GA_1H_Skill_Flurry_C`'e eşit; Flurry CDO `UsesFocus()` true ve `GetFocusCost()` > 0.
- [ ] **Step 2:** Build + run `SoulsLike.Player.HeavyChain` → FAIL.
- [ ] **Step 3: Implement** `HeavyAttack`: Skill1 (blok + F) dalı aynen kalır. Değilse `HeavyPresses = NextHeavyPress(HeavyPresses, Now - LastHeavyPressTime, HeavyChainWindow)`, `LastHeavyPressTime = Now`; `HeavyChainSkill` ve Focus yetiyorsa `TryActivateOrBuffer(HeavyChainSkill, ChainCloserBufferDuration)` ve `HeavyPresses = 0`; değilse `TryActivateOrBuffer(HeavyAttackAbility)`. Focus'u skill yeteneği kendisi harcar (USLSkillAbility).
- [ ] **Step 4:** Editör kapalı → headless Python: `BP_SLPlayer` CDO `heavy_chain_skill` = `GA_1H_Skill_Flurry_C`, `save_loaded_asset(only_if_is_dirty=False)`; yeni bir çalıştırmada doğrula.
- [ ] **Step 5:** Suite yeşil.

### Task 4: Son doğrulama

- [ ] Tam suite: `passed=N failed=0`.
- [ ] Galeri oynatması (`sl.DebugWeaponTrace 1`): bölmeler hâlâ vuruyor (regresyon yok).
- [ ] Kullanıcıya: oyunda denenmesi gerekenler (tükenme süresi hissi, F zinciri penceresi) ve ayar yerleri (`Project Settings → Combat Feel → Parry`).
