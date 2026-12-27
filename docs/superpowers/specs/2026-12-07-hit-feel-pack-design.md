# Vuruş hissi paketi (7 madde) — kısa tasarım

**Tarih:** 2026-12-07 · **İstek:** "Hepsini yap" (önceki öneri listesi, 7 madde)

## Neden
Oyun güzel görünüyor ama vuruş "oturmuyor". Amaç: her isabette, Sha Chi kırılınca ve boss fazı değişince oyuncu bunu görsün, duysun, hissetsin. PBZ hissi: kısa, sert, okunur.

## Kararlar (benim kararlarım — itiraz edilebilir)

| # | Madde | Nasıl |
|---|---|---|
| 1 | Vuruş flaşı | Hasar alan karakterin mesh'ine 0,1 sn overlay malzeme (yeni `M_SL_HitFlash`, unlit additive). Hafif vuruş beyaz, ağır vuruş sıcak kırmızı. Bloklanan vuruşta yok. Oyuncu vurulunca da (kırmızı). |
| 2 | Sha Chi kırılma anı | Boss tükendiği an: mevcut `PlayGuardBreakMoment` (ağır çekim + beyaz flaş), kamera FOV itmesi, büyük metal "kırılma" sesi (METALLIC paketi), boss acı sesi ve uzun sersemleme montajı (Fatal_Hit_1'in ayakta sendeleyen ilk ~2,5 sn'si). **Not:** projede diz çökme animasyonu yok; "dizüstü" yerine ayakta sersemleme. |
| 3 | İnfaz | Sha Chi'si bitmiş boss'a önünden ~2,5 m içinde **ağır saldırı** → mevcut bitirici sistemi (Standing). Çift montaj: Fatal_Attack_N + Fatal_Hit_N (ölmeyen kurban versiyonu). Boss canının mevcut `BossFinisherDamageFraction` kadarını kaybeder; ölümcülse ölür. İnfazdan sonra tükenme biter (Sha Chi dolar): kırılma başına bir infaz. |
| 4 | Kombo kapanışı ağır | Oyuncunun hafif zincirinin **son** adımı isabet edince: hitstop ×1,6, sarsıntı ×1,5, ağır vuruş FOV itmesi. |
| 5 | Katmanlı ses + inleme | İsabette mevcut vuruş sesine ek bir "et" katmanı (Combat Feel'de yeni ses listesi; uygun et sesi yoksa kalın metal/kesik sesleri), boss/düşman sendeleme ve tükenme başlarken acı sesi (`PlayVoice(Pain)`). |
| 6 | Kan, iz, titreşim | İsabette kan sıçraması (P_Blood_Splat_Cone), ağır vuruşta yerde kısa iz/kıvılcım (mevcut ağır yer efekti), oyuncu vurduğunda/vurulduğunda gamepad titreşimi (`PlayDynamicForceFeedback`, asset gerekmez). Ayarlanabilir, kapatılabilir. |
| 7 | Müzik | Boss savaşa girince IDA "Medium Intensity" döngüsü, 2. fazda "High Intensity"ye çapraz geçiş (~1,5 sn), boss ölünce sönme. Yeni küçük `USLMusicSubsystem`. Parçalar boss BP'sinde seçilir. |

## Kapsam dışı
Yeni animasyon üretimi (diz çökme), UI ipucu ("infaz için ağır saldırı" yazısı), kan decal'ı (decal malzemesi yok; yerde iz için mevcut ağır yer efekti kullanılır).

## Ayar yerleri
Project Settings → Combat Feel: yeni "Hit Flash", "Break", "Closer", "Blood/Rumble" bölümleri. Müzik: BP_SLEnemy_Swordsman → Music.

## Test
Saf kurallar birim testiyle (flaş rengi/süresi, kapanış ölçeği, infaz uygunluğu, müzik parçası seçimi); içerik testleri asset bağlantılarını doğrular. His oyunda denenir.
