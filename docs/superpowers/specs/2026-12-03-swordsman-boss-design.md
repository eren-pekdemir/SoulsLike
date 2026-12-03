# Swordsman Boss — Tasarım

Tarih: 2026-12-03. `2026-11-25-soulslike-vertical-slice-design.md` §6.11 (Boss) ve
`2026-11-26-combat-design.md` M6 satırının yerine geçer. **Kadın Dark Knight boss tamamen kaldırıldı**;
kadın iskelet testi ve retarget adımları artık geçersiz.

## 1. Niyet

Bölümün tek bossu kırmızı Swordsman (`BP_SLEnemy_Swordsman`): oyuncuyla aynı Guard modeli, kırmızı ton,
katana, tek el hareket seti. Oyuncunun "aynası": aynı oyunu oynar ama daha iyi.

Kullanıcının istediği his (Phantom Blade Zero örnek):
- Boss **durmadan saldırır**; oyuncu etrafta dolaşan bir düşman beklemez.
- Oyuncu bossun **boşluğunu yakalayıp** cezalandırır. Boşluklar rastgele değil, öğrenilebilir.
- Boss **oyuncu gibi skiller** kullanır.
- Hedef kitle: stüdyolar / portföy videosu. AAA hissi, okunabilir ve adil.

PBZ'den alınanlar (kimlik değil, sistem): öğrenilebilir saldırı serileri; mavi (parry edilir) /
kırmızı (parry edilemez, kaçılır) ayrımı; parry ve kaçışın karşı saldırı açması; her serinin sonunda
okunabilir bir nefes anı.

## 2. Hedefler, hedef olmayanlar, anti-hedefler

**Hedefler**
- Saldırı serisi sistemi (bossun çekirdeği; normal düşmanlar da kullanabilir).
- Tasarlanmış açılış penceresi: seri sonunda boss savunma yapamaz.
- İki boss skili: Flurry (mavi), Iai (kırmızı atılma). Oyuncu skillerinin düşman sürümleri.
- İki faz, %50 canda geçiş.
- Ekranın altında boss can + gard barı, isimli.
- Gard kırılınca sendeleme ve mevcut Finisher ile execution.
- Oyuncu ölünce karartma ve seviyenin yeniden yüklenmesi.

**Hedef olmayanlar (sonra)**
- Arena, kapı, sis duvarı (ortam aşaması).
- Müzik, sinematik giriş.
- Dövüş oyunu tarzı "hit confirm" / oyuncu alışkanlığı okuma (Hellwalker). Bu tasarım ona yer bırakır,
  ama yapmaz.

**Anti-hedefler (çalışsa bile başarısızlık sayılır)**
- Boss rastgele hissettirir; oyuncu deneyerek seri öğrenemez.
- Boşluk yok: boss her an blok/parry/kaçış yapabilir (bugünkü sorun).
- Haksız: hazırlığı görünmeyen vuruş (MinFairWindup 0,4 sn altı), kırmızı/mavi renk yanlış.
- Can süngeri: zorluk canın çokluğundan değil, baskıdan gelmeli.

## 3. Bugün nasıl çalışıyor (özet)

- StateTree: `SL Combat Movement` (dolaşma/bekleme) ↔ `SL Melee Attack` (FSLMeleeAttackTask).
- Beyin (`USLEnemyBrainComponent`): `Attacks` listesinden ağırlıklı rastgele **tek bir** saldırı seçer,
  `RollComboSteps` ile kaç adım; bittikten sonra `RollAttackInterval` (1,5–3,5 sn × saldırganlık ×
  baskı) bekler. %35 zincir şansı var.
- Beyin saldırmadığı her an oyuncunun `State.Attack.*.Windup` tag'ini okuyup blok/parry/kaçış yapar
  (`UpdateReading`, `React`). Boşluk olmamasının sebebi bu.
- Parry: `ASLCharacterBase::ResolveHit` — `ESLAttackType::Heavy` parry edilemez ama bloklanabilir
  (gard harcar). Telegraph rengi de buna göre: Heavy kırmızı, diğerleri mavi.
- Skill (`USLSkillAbility`): Focus harcar, hamle boyunca dokunulmazlık verir. Düşman için uygun değil.
- Düşmanlar gard barı kullanır (`bUseGuardBar`); bitince sendeler. Ölünce yeniden başlatma yok.

## 4. Yaklaşımlar

| | Yaklaşım | Artı | Eksi |
|---|---|---|---|
| A | Sadece ayar (bekleme kısalt, zincir şansı artır, skilleri listeye ekle) | Yarım saat | Rastgele hisseder, boşluk sorunu çözülmez, boss hissi yok |
| **B** | **Mevcut düşman sisteminin üstüne saldırı serileri + faz bileşeni + boss arayüzü** | Öğrenilebilir, boşluklar tasarlanmış, kod normal düşmanlara da yarar | Orta büyüklükte iş |
| C | Ayrı BossCharacter + ayrı StateTree | Bağımsız | Aynı kodun ikinci kopyası |

**Seçilen: B** (kullanıcı onayladı, 2026-12-03). Dövüş oyunu AI'ı (Hellwalker) B'nin üstüne ileride
eklenebilecek bir katman olarak bırakıldı.

## 5. Tasarım

### 5.1 Saldırı serisi (çekirdek)

Yeni veri: **seri** = sırayla oynanan halkalar + sonunda açılış penceresi.

```
FSLAttackString
  Name                 (hata ayıklama ve ekranda yazı için)
  Links: TArray<FSLStringLink>
  MinRange, MaxRange   (ilk halkanın menzili; uzaktaysa önce yürür, bugünkü gibi)
  Weight, Cooldown
  Phases               (bitmask: Faz 1, Faz 2 ya da ikisi)
  OpeningTime          (seri bitince savunmasız süre, sn)
  WhiffOpeningBonus    (son halka kimseye değmediyse eklenir, sn)

FSLStringLink
  Ability              (USLMeleeAttackAbility alt sınıfı; StartupAbilities'te de olmalı)
  ComboSteps           (bu yeteneğin kaç adımı; 1..steps)
  Gap                  (önceki halka bittikten sonra bu halkaya kadar bekleme, sn; 0 = hemen)
```

Seriler bir **move set** DataAsset'inde durur (`USLMoveSet`: `TArray<FSLAttackString>`), beyin
`MoveSet` referansı tutar. `Attacks` listesi olan düşmanlar bugünkü gibi çalışır (geri uyumlu):
`MoveSet` boşsa eski yol.

**Akış (FSLMeleeAttackTask genişler):**
1. Seri seç: menzil, cooldown, faz, ağırlık; son kullanılan seri cezalı (RepeatPenalty).
2. Jeton al (bugünkü gibi). Jeton serinin sonuna kadar tutulur.
3. Halka halka: gerekirse yaklaş → yeteneği başlat → `ComboSteps`'e kadar kombo girdisi gönder →
   yetenek bitince `Gap` kadar bekle (bu sırada hedefe döner) → sonraki halka.
   - Sonraki halka, önceki yeteneğin cancel penceresinde (`State.Window.Cancel`) de başlayabilir:
     `Gap == 0` ise yetenek bitmeyi beklemez, pencere açılınca geçer. Böylece seri akıcı olur.
4. Seri biter → **açılış penceresi** (§5.2) → task biter.
5. Kesilme: sendeleme/hit react/parry edilme seriyi bitirir (bugünkü `IsBusy`). Parry edilen boss
   zaten sendeler; bu da bir boşluktur.

**Seriler arası:** `Combat Movement`'te kısa bekleme. Bossun kişiliği: `AttackInterval` 0,3–0,6 sn,
`ChainAttackChance` kullanılmaz (seri sistemi kendisi zincir). Normal düşman kişilikleri değişmez.

### 5.2 Açılış penceresi

- Seri bitince boss `State.Opening` loose tag'i alır, süre `OpeningTime` (+ `WhiffOpeningBonus`).
- Bu sürede beyin **tepki vermez**: `UpdateReading` blok/parry/kaçış başlatmaz. Hareket de yok (yerinde
  toparlanır; montajın sonu ya da kısa bir "nefes" idle'ı).
- Görsel ipucu (ince, PBZ gibi abartısız): yok ya da çok hafif. Oyuncu seriden öğrenir. *(Builder: VFX
  eklenmez; ileride istenirse tag hazır.)*
- Iai ıskalanırsa (hiç isabet yok) uzun açılış: `WhiffOpeningBonus`.
- Seriler arasında (açılış bittikten sonra) beyin bugünkü gibi oyuncuyu okur ve savunur.

Başlangıç değerleri (data'da, ayarlanacak):

| Seri türü | OpeningTime | WhiffOpeningBonus |
|---|---|---|
| Hafif seri | 0,8 | 0 |
| Flurry ile biten | 1,0 | 0 |
| Iai ile biten | 1,0 | 0,8 |
| Faz 2 | yukarıdakiler × 0,75 | aynı |

### 5.3 Boss skilleri

`USLSkillAbility`'ye iki ayar eklenir (oyuncu için varsayılanlar bugünkü davranışı korur):
- `bUsesFocus = true` — kapalıysa Focus istemez, harcamaz.
- `bInvulnerable = true` — kapalıysa hamle boyunca dokunulmazlık yok.

Yeni yetenekler (`/Game/SoulsLike/Enemies/EnemyAbility/`), oyuncunun skillerinden kopya:
- **GA_Boss_Flurry**: oyuncu Flurry adımları, `AttackType = Light` → **mavi**, parry edilebilir.
  Focus ve dokunulmazlık kapalı. Büyük kesik efekti kalır.
- **GA_Boss_Iai**: oyuncu Iai adımları, `AttackType = Heavy` → **kırmızı**, parry edilemez.
  Uzun atılma (motion warp menzili ~600). Focus ve dokunulmazlık kapalı.
  - **Bloklanamaz**: `USLMeleeAttackAbility`'ye `bUnblockable` eklenir; `ResolveHit` bloklayana da
    `Hit` döner. Kırmızı = kaç ya da yiyeceksin (PBZ Killer Move).
- Skill cooldown'u seri `Cooldown`'u ile verilir (Focus yok).

`SkillMoment` (ekran çakması, kamera itmesi) oyuncu için tasarlandı; boss skilinde **çalmaz**.
Bunun yerine telegraph parıltısı (mavi/kırmızı) ve skill kesik efekti yeterli.

### 5.4 İki faz

Yeni bileşen `USLBossPhaseComponent` (BP_SLEnemy_Swordsman'a eklenir):
- Can `PhaseThreshold`'un (0,5) altına ilk indiğinde **geçiş**:
  - Bossun aktif yeteneği iptal edilir, jeton bırakılır.
  - Geçiş yeteneği `GA_Boss_PhaseShift`: dokunulmaz, yerinde kısa bir montaj (mevcut bir buff/taunt
    klibi; yoksa block-loop + kılıç efekti), kılıçta kırmızı parıltı efekti açılır ve faz 2 boyunca kalır,
    kamera sarsıntısı, kısa yavaş çekim (CombatMomentSubsystem).
  - Gard barı dolar.
- **Faz 2**: beyin `Phase = 2`; move set'te `Phases` faz 2 içeren seriler seçilir; kişilik `Personality2`
  ile değişir (daha kısa seri arası, daha kısa açılış, daha yüksek ParryChance).
- Faz geçişi yalnızca bir kez. Ölüm eşiği geçişten önceyse (tek vuruşla %50 altı ve 0) ölüm kazanır.

### 5.5 Move set (başlangıç, data'da ayarlanır)

Faz 1:
| Seri | Halkalar | Menzil | Ağırlık | Cooldown |
|---|---|---|---|---|
| Kesik üçlü | 1H Light ×3 | 0–220 | 1,0 | 0 |
| Hafif + Flurry | 1H Light ×2 → Flurry | 0–220 | 0,6 | 6 |
| Ağır açılış | 1H Heavy ×1 → 1H Light ×2 | 0–240 | 0,5 | 4 |
| Uzaktan Iai | Iai | 300–600 | 0,8 | 8 |

Faz 2 (faz 1 serilerine ek):
| Seri | Halkalar | Menzil | Ağırlık | Cooldown |
|---|---|---|---|---|
| Uzun dörtlü + Iai | 1H Light ×4 → Iai | 0–220 | 0,8 | 8 |
| Flurry + Iai | Flurry → Iai | 0–220 | 0,5 | 10 |
| Ağır-hafif-ağır | 1H Heavy → 1H Light ×1 → 1H Heavy | 0–240 | 0,6 | 5 |

Hazırlık süreleri MinFairWindup (0,4 sn) kontrolünden geçmeli; geçmeyen halka için PlayRate düşürülür.

### 5.6 Sayılar (başlangıç)

| | Boss |
|---|---|
| Can | 600 |
| Gard (MaxGuard) | 100 |
| Gard dolumu | bugünkü düşman kuralı |
| Kişilik F1 | Aggression 0,8, AttackInterval 0,3–0,6, ParryChance 0,2, BlockChance 0,4, DodgeChance 0,4 |
| Kişilik F2 | Aggression 1,0, AttackInterval 0,2–0,4, ParryChance 0,3 |

### 5.7 Boss arayüzü

- Yeni widget `USLBossBarWidget` (C++ taban + WBP): ekranın altında, ortada; isim ("Kızıl Kılıç" —
  *kullanıcı değiştirebilir*), can barı (gecikmeli hasar izi ile), altında ince gard barı.
  Mevcut `USLStatBarWidget` yeniden kullanılır.
- Görünme: boss oyuncuyu ilk fark ettiğinde (beyin `NotifyEngaged`) belirir; boss ölünce solar.
- Bossun kafasının üstündeki `StatusWidget` gizlenir (çift bar olmasın).
- Oyuncu HUD'u (`USLPlayerHUDWidget`) boss barını tutar; boss kendini HUD'a kaydeder.

### 5.8 Ölüm ve yeniden başlama

- Oyuncu ölünce: ölüm montajı → 1,5 sn sonra ekran kararır → seviye yeniden yüklenir
  (`ASLGameMode`, `UGameplayStatics::OpenLevel` aynı harita).
- Boss ölünce: boss barı solar; şimdilik başka bir şey yok (ortam aşamasında kapı açılır).

### 5.9 Hata ayıklama

- `SL.Debug.Boss 1`: bossun üstünde aktif seri adı, halka no, faz, açılış kalan süresi yazar.
- `SL.Boss.Phase 2`: doğrudan faz 2'ye geçir (test için).

### 5.10 Kesilme, zırh ve execution kuralları

- **Süper zırh (kullanıcı kararı):** Boss seri boyunca oyuncunun vuruşlarıyla irkilmez; vuruşlar can ve
  gard yer ama `Event.HitReact` boss'ta hit react başlatmaz. Bossu durdurmanın yolları: parry, gard
  kırma, açılış penceresinde vurmak. *(Benim kararım:)* Açılış penceresinde ve seriler arasında da
  hit react yok; açılış süresi vuruşla uzamaz (sonsuz kilitleme olmasın). Boss'ta `bHyperArmor` ayarı
  (`ASLEnemyCharacter`), normal düşmanlarda kapalı.
- **Execution (kullanıcı kararı):** Boss'ta Finisher anında öldürmez, `BossFinisherDamage` (MaxHealth'in
  %30'u) kadar hasar verir; kalan can bundan azsa öldürür. Execution %50 eşiğini geçirirse faz geçişi
  execution montajı bitince başlar.
- *(Benim kararım)* **Halkalar arası savunma yok:** seri başladıktan sonra açılış bitene kadar beyin
  blok/parry/kaçış yapmaz (seri bir taahhüttür). `Gap`'ler kısa tutulduğu için küçük ek boşluklar
  olarak kalır.
- *(Benim kararım)* **Kesilme açılış vermez:** parry ile sendeleme ya da gard kırılması seriyi bitirir;
  sendelemenin kendisi boşluktur, ardından ayrıca açılış penceresi gelmez.
- *(Benim kararım)* **Iskalama tanımı:** son halkada herhangi bir temas (isabet, blok, parry) = isabet;
  hiç temas yok ya da oyuncu kusursuz kaçış yaptıysa = ıska.

## 6. Dokunulan yerler

| Yer | Değişiklik |
|---|---|
| `AI/SLEnemyBrainComponent` | MoveSet, seri seçimi, faz, açılış penceresinde tepki yok |
| `AI/SLMoveSet` (yeni) | FSLAttackString, FSLStringLink, USLMoveSet |
| `AI/SLMeleeAttackTask` | Seri yürütme, halka arası Gap, cancel penceresinde geçiş, açılış |
| `AI/SLEnemyPersonality` | Değişmez (boss için yeni iki asset) |
| `Abilities/SLSkillAbility` | bUsesFocus, bInvulnerable, düşmanda SkillMoment yok |
| `Abilities/SLMeleeAttackAbility` | bUnblockable, "isabet oldu mu" bilgisi (whiff için) |
| `Characters/SLCharacterBase::ResolveHit` | bUnblockable |
| `Characters/SLEnemyCharacter` | bHyperArmor (hit react yok) |
| `Abilities/SLFinisherAbility` | Boss'ta öldürme yerine BossFinisherDamage |
| `AI/SLBossPhaseComponent` (yeni) | Faz eşiği, geçiş |
| `Abilities` GA_Boss_PhaseShift | C++ taban `USLPhaseShiftAbility` + BP |
| `UI/SLBossBarWidget` (yeni) + `SLPlayerHUDWidget` | Boss barı |
| `Core/SLGameMode` | Oyuncu ölünce yeniden yükleme |
| `SLGameplayTags` | State.Opening, Event.Boss.PhaseChange |
| Content | GA_Boss_Flurry, GA_Boss_Iai, DA_MoveSet_Swordsman, DA_Personality_Swordsman_P1/P2, WBP_BossBar, BP_SLEnemy_Swordsman ayarları |

Content değişiklikleri git'e girmez (satın alınmış asset kuralı); script ile yapılır, editör kapalıyken.

## 7. Builder'a kalanlar

- Faz geçiş montajı için hangi klibin kullanılacağı (pakette taunt/buff varsa o).
- Boss barının görsel stili (mevcut HUD stiline uysun).
- Seri halkaları arası hedefe dönüş hızı (oyuncunun steer değerleri iyi bir başlangıç).
- Sayıların ince ayarı oyun testinde.

## 8. Test (oyunda)

1. Boss 1 sn'den uzun boş beklemiyor; seriler arası kısa.
2. Her seri sonunda açılış: o sürede vurulan boss blok/parry yapmıyor.
3. Flurry mavi parlıyor ve parry edilebiliyor; Iai kırmızı, parry ve blok işe yaramıyor, kaçış işe yarıyor.
4. Iai ıskalanınca açılış belirgin şekilde uzun.
5. %50 canda geçiş bir kez oluyor; faz 2 serileri görünüyor.
6. Gard kırılınca sendeleme ve Finisher çalışıyor.
7. Boss barı doğru; kafa üstü bar gizli.
8. Oyuncu ölünce seviye yeniden yükleniyor.
9. Ekranda adalet uyarısı (MinFairWindup) yok.
