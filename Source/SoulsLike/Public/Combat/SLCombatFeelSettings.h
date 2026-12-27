// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "SLCombatFeelSettings.generated.h"

class USoundBase;
class UMaterialInterface;
class UNiagaraSystem;
class UFXSystemAsset;   // Particles/ParticleSystem.h

// Gamepad titreşimi: yoğunluk (0-1) ve süre (sn)
USTRUCT(BlueprintType)
struct FSLRumbleSpec
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, meta = (ClampMin = "0", ClampMax = "1"))
	float Intensity = 0.f;

	UPROPERTY(EditAnywhere, meta = (ClampMin = "0"))
	float Duration = 0.f;
};

/**
 * Dövüş hissi: kılıç savurma sesi ve kılıç izi. Bütün karakterler (oyuncu, düşman, boss) bunu kullanır.
 * Project Settings -> Game -> SoulsLike Combat Feel. Değerler Config/DefaultGame.ini'de durur.
 * Montajlara bir şey eklemek gerekmez: WeaponTrace penceresi açılınca çalar ve iz başlar.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "SoulsLike Combat Feel"))
class SOULSLIKE_API USLCombatFeelSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	// Hafif saldırı savurma sesleri: her vuruşta rastgele biri (son çalan hariç)
	UPROPERTY(Config, EditAnywhere, Category = "Swing")
	TArray<TSoftObjectPtr<USoundBase>> LightSwingSounds;

	// Ağır saldırı savurma sesleri
	UPROPERTY(Config, EditAnywhere, Category = "Swing")
	TArray<TSoftObjectPtr<USoundBase>> HeavySwingSounds;

	// Her savurmada ses perdesi bu aralıkta rastgele: aynı ses art arda gelse de tekrar gibi duyulmaz
	UPROPERTY(Config, EditAnywhere, Category = "Swing")
	FVector2D SwingPitchRange = FVector2D(0.93f, 1.07f);

	UPROPERTY(Config, EditAnywhere, Category = "Swing", meta = (ClampMin = "0"))
	float SwingVolume = 1.f;

	// Kılıç izi (Niagara ribbon): kılıç ağzının süpürdüğü yüzey, WeaponTrace boyunca.
	// Ribbon Renderer "Custom Side Vector" ile açılır: genişlik yönü kılıcın kendisidir (kamera değil).
	// Hafif vuruş izi: ince, göze batmayan (ör. TrailPack Translucent Wave: kılıcın geçtiği yerde hafif bulanıklık)
	UPROPERTY(Config, EditAnywhere, Category = "Trail")
	TSoftObjectPtr<UNiagaraSystem> SwingTrail;

	// Ağır vuruş ve özel hamle izi: renkli, belirgin. Boşsa hafif iz kullanılır.
	UPROPERTY(Config, EditAnywhere, Category = "Trail")
	TSoftObjectPtr<UNiagaraSystem> HeavySwingTrail;

	// İzin merkezinin kılıç ağzındaki yeri (0 = koruma, 1 = uç)
	UPROPERTY(Config, EditAnywhere, Category = "Trail", meta = (ClampMin = "0", ClampMax = "1"))
	float TrailBladeAlpha = 0.55f;

	// İzin genişliği (cm). 0 = kılıç ağzının uzunluğu kadar.
	UPROPERTY(Config, EditAnywhere, Category = "Trail", meta = (ClampMin = "0"))
	float TrailWidth = 0.f;

	// Genişlik bu kullanıcı parametresine verilir (Niagara'da User.RibbonWidth)
	UPROPERTY(Config, EditAnywhere, Category = "Trail")
	FName TrailWidthParameter = TEXT("RibbonWidth");

	// Kılıcın dünya yönü her karede bu kullanıcı parametresine verilir (Niagara'da User.BladeDirection, Vector)
	UPROPERTY(Config, EditAnywhere, Category = "Trail")
	FName TrailDirectionParameter = TEXT("BladeDirection");

	// İki noktalı iz paketleri (TrailPack): kılıç ağzının başı ve ucu her karede dünya konumu olarak verilir
	UPROPERTY(Config, EditAnywhere, Category = "Trail")
	FName TrailStartParameter = TEXT("StartTrail");

	UPROPERTY(Config, EditAnywhere, Category = "Trail")
	FName TrailEndParameter = TEXT("EndTrail");

	// --- Kesik yayı: kılıç vurmaya başladığında kılıcın açısıyla (yalnızca oyuncu) ---
	UPROPERTY(Config, EditAnywhere, Category = "Slash")
	TSoftObjectPtr<UNiagaraSystem> SlashEffect;

	// Efektin kılıca göre dönüş düzeltmesi (paketin kendi ekseni farklıysa)
	UPROPERTY(Config, EditAnywhere, Category = "Slash")
	FRotator SlashRotationOffset = FRotator::ZeroRotator;

	UPROPERTY(Config, EditAnywhere, Category = "Slash", meta = (ClampMin = "0"))
	float SlashScale = 1.f;

	// Ağır saldırıda büyüklük çarpanı
	UPROPERTY(Config, EditAnywhere, Category = "Slash", meta = (ClampMin = "0"))
	float HeavySlashScale = 1.4f;

	// --- Vuruş efekti: hasar veren isabette çarpma noktasında (Niagara ya da Cascade) ---
	UPROPERTY(Config, EditAnywhere, Category = "Impact")
	TSoftObjectPtr<UFXSystemAsset> HitImpactEffect;

	UPROPERTY(Config, EditAnywhere, Category = "Impact", meta = (ClampMin = "0"))
	float HitImpactScale = 1.f;

	// Ağır vuruşta büyüklük çarpanı
	UPROPERTY(Config, EditAnywhere, Category = "Impact", meta = (ClampMin = "0"))
	float HeavyImpactScale = 1.5f;

	// --- Parry anı (oyuncu dahilse) ---
	// Parry donması bitince bu hızda kısa bir yavaşlama (1 = kapalı)
	UPROPERTY(Config, EditAnywhere, Category = "Parry", meta = (ClampMin = "0.05", ClampMax = "1"))
	float ParrySlowMoDilation = 1.f;   // normal parry'de yavaşlama yok; büyük an gard kırılmasında

	// Yavaşlamanın gerçek süresi (sn)
	UPROPERTY(Config, EditAnywhere, Category = "Parry", meta = (ClampMin = "0"))
	float ParrySlowMoTime = 0.3f;

	// Ekran parlaması: başlangıç opaklığı (0 = kapalı), süresi ve rengi
	UPROPERTY(Config, EditAnywhere, Category = "Parry", meta = (ClampMin = "0", ClampMax = "1"))
	float ParryFlashAlpha = 0.04f;

	UPROPERTY(Config, EditAnywhere, Category = "Parry", meta = (ClampMin = "0"))
	float ParryFlashTime = 0.15f;

	UPROPERTY(Config, EditAnywhere, Category = "Parry")
	FLinearColor ParryFlashColor = FLinearColor(1.f, 0.93f, 0.8f);

	// --- Gard kırılması anı (oyuncu düşmanın gardını kırdığında) ---
	// Parry'den hafif: "açtım, şimdi vur" anını vurgular
	UPROPERTY(Config, EditAnywhere, Category = "Guard Break", meta = (ClampMin = "0.05", ClampMax = "1"))
	float GuardBreakSlowMoDilation = 0.5f;

	UPROPERTY(Config, EditAnywhere, Category = "Guard Break", meta = (ClampMin = "0"))
	float GuardBreakSlowMoTime = 0.25f;

	UPROPERTY(Config, EditAnywhere, Category = "Guard Break", meta = (ClampMin = "0", ClampMax = "1"))
	float GuardBreakFlashAlpha = 0.06f;

	// --- Odak (özel hamle enerjisi) kazanımı, bar 0..100 ---
	UPROPERTY(Config, EditAnywhere, Category = "Focus", meta = (ClampMin = "0"))
	float FocusPerLightHit = 6.f;

	UPROPERTY(Config, EditAnywhere, Category = "Focus", meta = (ClampMin = "0"))
	float FocusPerHeavyHit = 10.f;

	// Düşman bloklasa da az bir kazanç: saldırgan oyun ödüllensin
	UPROPERTY(Config, EditAnywhere, Category = "Focus", meta = (ClampMin = "0"))
	float FocusPerBlockedHit = 2.f;

	UPROPERTY(Config, EditAnywhere, Category = "Focus", meta = (ClampMin = "0"))
	float FocusPerGuardBreak = 15.f;

	// Parry en çok ödüllenen hareket
	UPROPERTY(Config, EditAnywhere, Category = "Focus", meta = (ClampMin = "0"))
	float FocusPerParry = 25.f;

	// Oyuncu bloklarken her vuruş Focus'tan yer (0'a inerse gard kırılır)
	UPROPERTY(Config, EditAnywhere, Category = "Focus", meta = (ClampMin = "0"))
	float BlockFocusCostLight = 8.f;

	UPROPERTY(Config, EditAnywhere, Category = "Focus", meta = (ClampMin = "0"))
	float BlockFocusCostHeavy = 18.f;

	// Son harcamadan bu kadar sonra Focus kendiliğinden dolmaya başlar (sn), saniyede bu kadar
	UPROPERTY(Config, EditAnywhere, Category = "Focus", meta = (ClampMin = "0"))
	float FocusRegenDelay = 1.5f;

	UPROPERTY(Config, EditAnywhere, Category = "Focus", meta = (ClampMin = "0"))
	float FocusRegenRate = 10.f;

	// --- Parry'nin saldırana etkisi ---
	// Savuşturulan düşmanın gardından (Sha-Chi) giden miktar; 0'a inerse büyük sendeleme
	UPROPERTY(Config, EditAnywhere, Category = "Parry", meta = (ClampMin = "0"))
	float ParryGuardDamage = 35.f;

	// Oyuncu bloklayınca saldıranın gardından giden miktar (parry'den az: blok güvenli ama yavaş)
	UPROPERTY(Config, EditAnywhere, Category = "Parry", meta = (ClampMin = "0"))
	float BlockGuardDamageLight = 15.f;

	UPROPERTY(Config, EditAnywhere, Category = "Parry", meta = (ClampMin = "0"))
	float BlockGuardDamageHeavy = 25.f;

	// Mavi saldırı savuşturulunca giden Sha Chi (renksiz parry'den çok)
	UPROPERTY(Config, EditAnywhere, Category = "Parry", meta = (ClampMin = "0"))
	float BlueParryGuardDamage = 50.f;

	// Kırmızı saldırıdan tam zamanında kaçınca saldıranın Sha Chi'sinden giden ve kısa sendeleme süresi (sn)
	UPROPERTY(Config, EditAnywhere, Category = "Parry", meta = (ClampMin = "0"))
	float RedEvadeGuardDamage = 60.f;

	UPROPERTY(Config, EditAnywhere, Category = "Parry", meta = (ClampMin = "0.1"))
	float RedEvadeStaggerDuration = 2.f;

	// Kırmızı vuruş kılıç değmeden boşa gitse de, pencere boyunca kaçan oyuncu bu mesafedeyse (cm) kaçış sayılır
	UPROPERTY(Config, EditAnywhere, Category = "Parry", meta = (ClampMin = "0"))
	float RedNearMissRange = 450.f;

	// Oyuncu kırmızıyı bloklayınca saldıranın sendeleme süresi (sn): vurma fırsatı
	UPROPERTY(Config, EditAnywhere, Category = "Parry", meta = (ClampMin = "0"))
	float RedBlockStaggerDuration = 1.8f;

	// Oyuncunun bloklanmayan vuruşu düşmanın Sha Chi'sini de aşındırır (PBZ)
	UPROPERTY(Config, EditAnywhere, Category = "Parry", meta = (ClampMin = "0"))
	float HitGuardDamageLight = 3.f;

	UPROPERTY(Config, EditAnywhere, Category = "Parry", meta = (ClampMin = "0"))
	float HitGuardDamageHeavy = 6.f;

	// Vurulan düşman vuruş yönünde geri kayar (cm); sendeliyken/tükenmişken bu katla
	UPROPERTY(Config, EditAnywhere, Category = "Hit Feel", meta = (ClampMin = "0"))
	float HitKnockbackLight = 25.f;

	UPROPERTY(Config, EditAnywhere, Category = "Hit Feel", meta = (ClampMin = "0"))
	float HitKnockbackHeavy = 50.f;

	UPROPERTY(Config, EditAnywhere, Category = "Hit Feel", meta = (ClampMin = "1"))
	float StaggeredKnockbackScale = 1.5f;

	// Sha Chi 0'a inince düşman tükenir: sendeler ve gardı bu kadar saniyede sıfırdan dolar, dolunca normale döner
	UPROPERTY(Config, EditAnywhere, Category = "Parry", meta = (ClampMin = "0.1"))
	float ShaChiExhaustRefillTime = 8.f;

	// Çarpışma kıvılcımı ve keskin metal sesi (parry anında, çarpma noktasında)
	UPROPERTY(Config, EditAnywhere, Category = "Parry")
	TSoftObjectPtr<UFXSystemAsset> ParrySpark;

	UPROPERTY(Config, EditAnywhere, Category = "Parry", meta = (ClampMin = "0"))
	float ParrySparkScale = 1.f;

	UPROPERTY(Config, EditAnywhere, Category = "Parry")
	TSoftObjectPtr<USoundBase> ParrySound;

	// Ses perdesi: 1'den büyük = daha tiz, "çın" hissi
	UPROPERTY(Config, EditAnywhere, Category = "Parry", meta = (ClampMin = "0.1"))
	float ParrySoundPitch = 1.25f;

	// Parry'de kıvılcımın arkasında açılan şok dalgası halkası
	UPROPERTY(Config, EditAnywhere, Category = "Parry")
	TSoftObjectPtr<UFXSystemAsset> ParryRingEffect;

	UPROPERTY(Config, EditAnywhere, Category = "Parry", meta = (ClampMin = "0"))
	float ParryRingScale = 1.f;

	// Parry sesinin üstüne parlak metal çınlaması (rastgele biri, aynısı üst üste gelmez)
	UPROPERTY(Config, EditAnywhere, Category = "Parry")
	TArray<TSoftObjectPtr<USoundBase>> ParryClangSounds;

	// Çınlamaların (parry ve blok) ses yüksekliği
	UPROPERTY(Config, EditAnywhere, Category = "Parry", meta = (ClampMin = "0"))
	float ClangVolume = 1.f;

	// --- Blok: parry'den küçük, boğuk metal çarpması (gard kırılmasında da) ---
	UPROPERTY(Config, EditAnywhere, Category = "Block")
	TArray<TSoftObjectPtr<USoundBase>> BlockClangSounds;

	// --- Boss'un ağır saldırısı temas edince savunanın ayağının dibinde yer efekti ---
	UPROPERTY(Config, EditAnywhere, Category = "Boss")
	TSoftObjectPtr<UFXSystemAsset> BossHeavyGroundEffect;

	UPROPERTY(Config, EditAnywhere, Category = "Boss", meta = (ClampMin = "0"))
	float BossHeavyGroundScale = 1.f;

	// --- Kaçış: kısa adım; adımın hemen ardından tekrar basılırsa takla ---
	// Adım mesafesi (PBZ gibi kısa ve çevik; ışınlanma gibi görünmesin)
	UPROPERTY(Config, EditAnywhere, Category = "Dash", meta = (ClampMin = "0"))
	float DashDistance = 180.f;

	// Yön tuşu yokken geri adım mesafesi
	UPROPERTY(Config, EditAnywhere, Category = "Dash", meta = (ClampMin = "0"))
	float BackstepDistance = 220.f;

	UPROPERTY(Config, EditAnywhere, Category = "Dash", meta = (ClampMin = "0.05"))
	float DashDuration = 0.15f;

	// Atılmadan sonra kısa toparlanma (bu sürede atılma saldırısı yapılabilir)
	UPROPERTY(Config, EditAnywhere, Category = "Dash", meta = (ClampMin = "0"))
	float DashRecovery = 0.08f;

	UPROPERTY(Config, EditAnywhere, Category = "Dash", meta = (ClampMin = "0"))
	float DashInvulnerableTime = 0.22f;

	// Adım montajının oynatma hızı (görüntü; hareket koddan)
	UPROPERTY(Config, EditAnywhere, Category = "Dash", meta = (ClampMin = "0.1"))
	float DashMontageRate = 2.f;

	// Takla: adımdan RollChainWindow saniye içinde tekrar basılınca, aynı yöne
	UPROPERTY(Config, EditAnywhere, Category = "Dash", meta = (ClampMin = "0"))
	float RollDistance = 380.f;

	UPROPERTY(Config, EditAnywhere, Category = "Dash", meta = (ClampMin = "0.05"))
	float RollDuration = 0.7f;

	// Takla animasyonunun yuvarlanan kısmı (0-1); kalan kısım (ayağa kalkış) hareket bitince oynar
	UPROPERTY(Config, EditAnywhere, Category = "Dash", meta = (ClampMin = "0.1", ClampMax = "1"))
	float RollAnimTravelFraction = 0.75f;

	UPROPERTY(Config, EditAnywhere, Category = "Dash", meta = (ClampMin = "0"))
	float RollInvulnerableTime = 0.3f;

	// Adım bittikten sonra taklaya bağlanma süresi (adım sürerken basılan tampona alınır, bitince gelir)
	UPROPERTY(Config, EditAnywhere, Category = "Dash", meta = (ClampMin = "0"))
	float RollChainWindow = 0.25f;

	// Adım ve taklada ayak hizasında çıkan toz (Niagara ya da Cascade)
	UPROPERTY(Config, EditAnywhere, Category = "Dash")
	TSoftObjectPtr<UFXSystemAsset> DashDustEffect =
		TSoftObjectPtr<UFXSystemAsset>(FSoftObjectPath(TEXT("/Game/TrailPack/Particles/Cascade/Speed/Trail_Sparks/P_SpeedDust.P_SpeedDust")));

	// Hayalet kopyalar: saydam materyal ("Opacity" skaler parametresi olmalı)
	UPROPERTY(Config, EditAnywhere, Category = "Dash")
	TSoftObjectPtr<UMaterialInterface> GhostMaterial;

	// Kaçışta bırakılan hayalet sayısı (0 = yok; kusursuz kaçıştaki hayalet bundan bağımsız)
	UPROPERTY(Config, EditAnywhere, Category = "Dash", meta = (ClampMin = "0"))
	int32 GhostCount = 0;

	UPROPERTY(Config, EditAnywhere, Category = "Dash", meta = (ClampMin = "0.01"))
	float GhostInterval = 0.05f;

	UPROPERTY(Config, EditAnywhere, Category = "Dash", meta = (ClampMin = "0.05"))
	float GhostLifetime = 0.3f;

	UPROPERTY(Config, EditAnywhere, Category = "Dash", meta = (ClampMin = "0", ClampMax = "1"))
	float GhostOpacity = 0.5f;

	// Hayalette gizlenecek kemiklerin ad önekleri: animasyon almayan kemikler (etek, önlük, beldeki kın)
	// varsayılan pozda dümdüz kalıp levha ya da çubuk gibi görünür
	UPROPERTY(Config, EditAnywhere, Category = "Dash")
	TArray<FString> GhostHiddenBonePrefixes = { TEXT("skirt"), TEXT("front_"), TEXT("weapon_") };

	// --- Kusursuz kaçış: atılırken kılıç değdi (ışınlanma yok; ödül odak ve kısa an) ---
	UPROPERTY(Config, EditAnywhere, Category = "Perfect Dodge", meta = (ClampMin = "0"))
	float PerfectDodgeFocus = 20.f;

	UPROPERTY(Config, EditAnywhere, Category = "Perfect Dodge", meta = (ClampMin = "0.05", ClampMax = "1"))
	float PerfectDodgeSlowMoDilation = 0.35f;

	UPROPERTY(Config, EditAnywhere, Category = "Perfect Dodge", meta = (ClampMin = "0"))
	float PerfectDodgeSlowMoTime = 0.35f;

	// --- Renkli vuruş parlaması (Event.Attack.Flash, ör. Skill 6) ---
	UPROPERTY(Config, EditAnywhere, Category = "Attack Flash", meta = (ClampMin = "0.05", ClampMax = "1"))
	float AttackFlashSlowMoDilation = 0.4f;

	UPROPERTY(Config, EditAnywhere, Category = "Attack Flash", meta = (ClampMin = "0"))
	float AttackFlashSlowMoTime = 0.25f;

	// --- Geri itme (cm, kök hareketi) ---
	UPROPERTY(Config, EditAnywhere, Category = "Pushback", meta = (ClampMin = "0"))
	float BlockPushLight = 40.f;

	UPROPERTY(Config, EditAnywhere, Category = "Pushback", meta = (ClampMin = "0"))
	float BlockPushHeavy = 80.f;

	// Oyuncu düşmanın vuruşunu bloklayınca geri kayması bu katla büyür (düşmanın bloğu değişmez)
	UPROPERTY(Config, EditAnywhere, Category = "Pushback", meta = (ClampMin = "0"))
	float PlayerBlockPushScale = 2.f;

	// Savuşturulan saldıran geri seker
	UPROPERTY(Config, EditAnywhere, Category = "Pushback", meta = (ClampMin = "0"))
	float ParryRecoilPush = 70.f;

	// Savuşturan hafifçe geri kayar (çarpışmanın kuvveti)
	UPROPERTY(Config, EditAnywhere, Category = "Pushback", meta = (ClampMin = "0"))
	float ParryDefenderPush = 20.f;

	UPROPERTY(Config, EditAnywhere, Category = "Pushback", meta = (ClampMin = "0.01"))
	float PushDuration = 0.15f;

	// --- Ekran efektleri (Vefects): yalnızca önemli anlar, oyuncu dahilken ---
	// Vuruş çakması: parry, gard kırılması, bitirici darbesi
	UPROPERTY(Config, EditAnywhere, Category = "Screen FX")
	TSoftObjectPtr<UNiagaraSystem> ImpactFrameEffect;

	// İki çakma arasında en az bu kadar (sn): sık olursa etkisini kaybeder
	UPROPERTY(Config, EditAnywhere, Category = "Screen FX", meta = (ClampMin = "0"))
	float ImpactFrameCooldown = 0.5f;

	// Hız bulanıklığı: atılma saldırısı
	UPROPERTY(Config, EditAnywhere, Category = "Screen FX")
	TSoftObjectPtr<UNiagaraSystem> ZoomBlurEffect;

	// --- Kamera görüş alanı itmesi (derece, oyuncunun kamerası) ---
	UPROPERTY(Config, EditAnywhere, Category = "Camera Kick", meta = (ClampMin = "0"))
	float ParryFovKick = 2.f;

	UPROPERTY(Config, EditAnywhere, Category = "Camera Kick", meta = (ClampMin = "0"))
	float GuardBreakFovKick = 6.f;

	// Oyuncunun isabet eden ağır vuruşu
	UPROPERTY(Config, EditAnywhere, Category = "Camera Kick", meta = (ClampMin = "0"))
	float HeavyHitFovKick = 3.f;

	// --- Düşman sesi ve saldırı ipucu (oyuncuda çalmaz) ---
	// Saldırı hazırlığında efor sesi ("hah!"): oyuncuya duyulan ipucu
	UPROPERTY(Config, EditAnywhere, Category = "Enemy Voice")
	TArray<TSoftObjectPtr<USoundBase>> AttackVoiceSounds;

	UPROPERTY(Config, EditAnywhere, Category = "Enemy Voice")
	TArray<TSoftObjectPtr<USoundBase>> PainVoiceSounds;

	UPROPERTY(Config, EditAnywhere, Category = "Enemy Voice")
	TArray<TSoftObjectPtr<USoundBase>> DeathVoiceSounds;

	// Her saldırı adımında efor sesi olasılığı (ağır saldırıda hep çalar)
	UPROPERTY(Config, EditAnywhere, Category = "Enemy Voice", meta = (ClampMin = "0", ClampMax = "1"))
	float AttackVoiceChance = 0.6f;

	// Vurulunca acı sesi olasılığı
	UPROPERTY(Config, EditAnywhere, Category = "Enemy Voice", meta = (ClampMin = "0", ClampMax = "1"))
	float PainVoiceChance = 0.7f;

	// İki ses arasında en az bu kadar (sn): üst üste binmesin. Ölüm sesi bunu atlar.
	UPROPERTY(Config, EditAnywhere, Category = "Enemy Voice", meta = (ClampMin = "0"))
	float VoiceCooldown = 0.7f;

	UPROPERTY(Config, EditAnywhere, Category = "Enemy Voice")
	FVector2D VoicePitchRange = FVector2D(0.95f, 1.05f);

	// Saldırı hazırlığının başında kılıcın ucunda kısa parıltı (Niagara, kendini yok eden)
	UPROPERTY(Config, EditAnywhere, Category = "Telegraph")
	TSoftObjectPtr<UNiagaraSystem> TelegraphGlint;

	// Parıltının kılıçtaki yeri (1 = uç) ve ağır saldırıda büyüklük çarpanı
	UPROPERTY(Config, EditAnywhere, Category = "Telegraph", meta = (ClampMin = "0", ClampMax = "1"))
	float GlintBladeAlpha = 0.95f;

	UPROPERTY(Config, EditAnywhere, Category = "Telegraph", meta = (ClampMin = "0"))
	float GlintHeavyScale = 1.6f;

	// Parıltının rengi bu kullanıcı parametresine verilir (Niagara'da User.GlintColor, Linear Color;
	// Initialize Particle -> Color buna bağlanmalı). Parametre yoksa parıltı kendi renginde kalır.
	UPROPERTY(Config, EditAnywhere, Category = "Telegraph")
	FName GlintColorParameter = TEXT("GlintColor");

	// Hafif saldırı: savuşturulabilir (parry) -> mavi
	UPROPERTY(Config, EditAnywhere, Category = "Telegraph")
	FLinearColor GlintParryableColor = FLinearColor(0.25f, 0.6f, 1.f, 1.f);

	// Ağır saldırı: savuşturulamaz, kaç ya da blokla -> kırmızı
	UPROPERTY(Config, EditAnywhere, Category = "Telegraph")
	FLinearColor GlintUnparryableColor = FLinearColor(1.f, 0.08f, 0.03f, 1.f);

	// --- Renkli saldırı ipucu (PBZ gibi): kılıç ucunda büyük yıldız + gövdede aynı renkte parlama ---
	// Malzemeler Color (vector) ve Alpha (scalar) parametresi almalı; renk yukarıdaki iki renkten gelir
	UPROPERTY(Config, EditAnywhere, Category = "Telegraph")
	TSoftObjectPtr<UMaterialInterface> TelegraphFlashMaterial;

	// Yıldızın ekrandaki büyüklüğü (cm); ağır saldırıda GlintHeavyScale ile büyür
	UPROPERTY(Config, EditAnywhere, Category = "Telegraph", meta = (ClampMin = "0"))
	float TelegraphFlashSize = 70.f;

	UPROPERTY(Config, EditAnywhere, Category = "Telegraph", meta = (ClampMin = "0.05"))
	float TelegraphFlashTime = 0.4f;

	// Gövde parlaması (overlay malzemesi, kenarlardan renk)
	UPROPERTY(Config, EditAnywhere, Category = "Telegraph")
	TSoftObjectPtr<UMaterialInterface> TelegraphOverlayMaterial;

	UPROPERTY(Config, EditAnywhere, Category = "Telegraph", meta = (ClampMin = "0.05"))
	float TelegraphOverlayTime = 0.45f;

	// Renk bu katla parlatılır (bloom'a taşsın)
	UPROPERTY(Config, EditAnywhere, Category = "Telegraph", meta = (ClampMin = "0"))
	float TelegraphGlow = 6.f;

	// --- Vuruş flaşı: hasar alan karakter bir an parlar (TelegraphOverlayMaterial ile) ---
	UPROPERTY(Config, EditAnywhere, Category = "Hit Flash")
	FLinearColor HitFlashLightColor = FLinearColor(1.f, 1.f, 1.f, 1.f);

	UPROPERTY(Config, EditAnywhere, Category = "Hit Flash")
	FLinearColor HitFlashHeavyColor = FLinearColor(1.f, 0.35f, 0.15f, 1.f);

	// Oyuncu vurulunca
	UPROPERTY(Config, EditAnywhere, Category = "Hit Flash")
	FLinearColor HitFlashPlayerColor = FLinearColor(1.f, 0.08f, 0.04f, 1.f);

	UPROPERTY(Config, EditAnywhere, Category = "Hit Flash", meta = (ClampMin = "0"))
	float HitFlashGlow = 3.f;

	UPROPERTY(Config, EditAnywhere, Category = "Hit Flash", meta = (ClampMin = "0.01"))
	float HitFlashTime = 0.12f;

	// --- Sha Chi kırılma ödülü ---
	// Sha Chi'si bitip sersemleyen düşmana oyuncunun vuruşları bu kat hasar verir (ağır vuruş hissiyle)
	UPROPERTY(Config, EditAnywhere, Category = "Stun Reward", meta = (ClampMin = "1"))
	float StunnedDamageMultiplier = 2.f;

	// --- Kombo kapanışı: oyuncunun hafif zincirinin son vuruşu daha ağır ---
	UPROPERTY(Config, EditAnywhere, Category = "Combo Closer", meta = (ClampMin = "1"))
	float CloserHitStopScale = 1.6f;

	UPROPERTY(Config, EditAnywhere, Category = "Combo Closer", meta = (ClampMin = "1"))
	float CloserShakeScale = 1.5f;

	// --- Et katmanı: vuruş sesinin üstüne kesik/et sesi, çarpma noktasında kan ---
	UPROPERTY(Config, EditAnywhere, Category = "Blood")
	TArray<TSoftObjectPtr<USoundBase>> HitFleshSounds;

	UPROPERTY(Config, EditAnywhere, Category = "Blood")
	TSoftObjectPtr<UFXSystemAsset> BloodEffect;

	UPROPERTY(Config, EditAnywhere, Category = "Blood", meta = (ClampMin = "0"))
	float BloodScale = 1.f;

	// Düşmana (bossa) değince kan bu kadar büyür: orada kıvılcım çıkmaz, kan vuruşu tek başına göstermeli
	UPROPERTY(Config, EditAnywhere, Category = "Blood", meta = (ClampMin = "0"))
	float EnemyBloodScale = 1.8f;

	// Kan gövde yüzeyinden çıksın: kemikten bu kadar (cm) uzaktaki vuruş noktası gövdeye çekilir
	UPROPERTY(Config, EditAnywhere, Category = "Blood", meta = (ClampMin = "1"))
	float BloodBodyRadius = 14.f;

	// Kesiğin yönü kanı ne kadar sürüklesin (0 = düz dışarı)
	UPROPERTY(Config, EditAnywhere, Category = "Blood", meta = (ClampMin = "0", ClampMax = "2"))
	float BloodAlongCut = 0.7f;

	// Yere düşen kan lekesi (deferred decal)
	UPROPERTY(Config, EditAnywhere, Category = "Blood|Ground")
	TSoftObjectPtr<UMaterialInterface> BloodDecalMaterial;

	// Leke boyu (cm): her lekede bu aralıktan seçilir
	UPROPERTY(Config, EditAnywhere, Category = "Blood|Ground")
	FVector2D BloodDecalSize = FVector2D(35.f, 75.f);

	// Leke bu kadar (sn) kalır, sonunda söner
	UPROPERTY(Config, EditAnywhere, Category = "Blood|Ground", meta = (ClampMin = "0"))
	float BloodDecalLifetime = 25.f;

	// Leke vuruş noktasından bu kadar (cm) aşağıda zemin arar
	UPROPERTY(Config, EditAnywhere, Category = "Blood|Ground", meta = (ClampMin = "0"))
	float BloodDecalTraceDepth = 300.f;

	// --- Gamepad titreşimi ---
	UPROPERTY(Config, EditAnywhere, Category = "Rumble")
	bool bRumble = true;

	UPROPERTY(Config, EditAnywhere, Category = "Rumble")
	FSLRumbleSpec RumbleLightHit = { 0.25f, 0.08f };

	UPROPERTY(Config, EditAnywhere, Category = "Rumble")
	FSLRumbleSpec RumbleHeavyHit = { 0.55f, 0.15f };

	UPROPERTY(Config, EditAnywhere, Category = "Rumble")
	FSLRumbleSpec RumbleTookHit = { 0.7f, 0.2f };

	UPROPERTY(Config, EditAnywhere, Category = "Rumble")
	FSLRumbleSpec RumbleParry = { 0.8f, 0.18f };

	// --- Sha Chi kırılma anı (boss tükenince) ---
	UPROPERTY(Config, EditAnywhere, Category = "Break")
	TSoftObjectPtr<USoundBase> ShaChiBreakSound;

	// --- İnfaz: tükenmiş boss'a önünden ağır saldırı ---
	UPROPERTY(Config, EditAnywhere, Category = "Execution", meta = (ClampMin = "0"))
	float ExecutionRange = 250.f;

	// 1 = tam önde, 0 = yan
	UPROPERTY(Config, EditAnywhere, Category = "Execution", meta = (ClampMin = "-1", ClampMax = "1"))
	float ExecutionMinFacingDot = 0.3f;

	// --- Boss müziği ---
	UPROPERTY(Config, EditAnywhere, Category = "Music", meta = (ClampMin = "0"))
	float MusicCrossfadeTime = 1.5f;

	UPROPERTY(Config, EditAnywhere, Category = "Music", meta = (ClampMin = "0"))
	float MusicFadeOutTime = 3.f;

	UPROPERTY(Config, EditAnywhere, Category = "Music", meta = (ClampMin = "0"))
	float MusicVolume = 0.6f;
};
