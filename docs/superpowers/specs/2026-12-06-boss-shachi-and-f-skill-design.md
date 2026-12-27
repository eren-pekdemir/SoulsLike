# Boss Sha Chi ve F skill — kısa tasarım (2026-12-06)

## Neden
Boss dövüşü PBZ'deki gibi uzun ve zorlu olsun: boss'u açmak için parry/blok baskısı gereksin,
oyuncunun da F ile Sha Chi harcayan bir skill'i olsun.

## Hedefler
- **Boss Sha Chi** (mevcut Guard özniteliği ve boss barındaki Gard çubuğu):
  - Oyuncu boss'un saldırısını **bloklayınca** düşer, **parry'leyince** daha çok düşer.
  - Boss oyuncunun vuruşunu bloklayınca **düşmez** (bugünkü kural kalkar).
  - Normalde kendiliğinden **dolmaz**.
  - 0'a inince boss sendeler (mevcut State.Staggered: saldıramaz, bloklayamaz) ve Sha Chi
    yavaşça dolar; **tam dolunca** normale döner. Varsayılan dolum ~5 sn.
- **F tuşu** (oyuncu):
  - 1. ve 2. F ağır saldırı (bugünkü gibi).
  - Zincir sürerken 3. F: Sha Chi (Focus) yetiyorsa **Flurry** (GA_1H_Skill_Flurry), maliyeti Focus'tan düşer;
    yetmiyorsa ağır saldırı.
  - Hafif kombonun son tıkındaki skill kapanışı aynen kalır.

## Hedef dışı
- Efekt ve ses (sonra ayrı konuşulacak).
- Boss can değeri, sendelemede ekstra hasar ya da infaz.

## Kısıtlar
- Rakamlar (blok/parry başına düşüş, dolum süresi) tek yerden ayarlanabilir olmalı.
- Boss sendelemesi sırasında Sha Chi dolumu dışında başka bir şey onu erken kaldırmamalı.

## Yaklaşımlar
- **Mevcut Guard'ı yeniden kullanmak (seçilen):** bar, sendeleme ve UI zaten var; yalnızca hangi olayın
  düşürdüğü ve sendelemenin ne zaman bittiği değişir.
- Yeni ayrı öznitelik: aynı işi tekrar yapar, iki bar kafa karıştırır. Elendi.

## Kurucuya kalanlar
- 3. F'nin "zincir sürerken" penceresinin süresi (ağır saldırı kılıcı çekilene kadar, hafif zincir gibi).
- Blok/parry düşüş varsayılanları (öneri: blok 10, parry 25, max 100) — oynayarak ayarlanacak.
