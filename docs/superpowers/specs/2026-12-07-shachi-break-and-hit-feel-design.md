# Sha Chi kırılması ve vuruş hissi: kısa tasarım (2026-12-07)

## Neden
Boss'un Sha Chi'si zor kırılıyor. Vuruşlar "değdi" hissini vermiyor: Swordsman'da hyper armor açık,
sendelerken tepki bilerek kapatılmış ve normal vuruşta itme yok. PBZ'de posture (Sha Chi) parry ile en
çok düşer, vuruşlarla da azalır; kırılınca düşman sendeler ve tam hasar alır.

## Hedefler (onaylandı)
Boss Sha Chi'si 100 üzerinden. Değerler Combat Feel → Parry'den ayarlanır.

| Olay | Önce | Şimdi |
|---|---|---|
| Normal vuruşu blok | 10 / ağır 20 | 15 / ağır 25 |
| Renksiz parry | 35 | 35 |
| Mavi parry | 35 + 1,5 sn sendeleme | 50 + 1,5 sn sendeleme |
| Kırmızıdan Shift ile kaçış | yok | 40 + 1,2 sn sendeleme |
| Boss'a vuruşun değmesi | yok | hafif 3, ağır 6 |

- **Sendelerken veya tükenmişken tepki:** düşman her vuruşta yöne göre hit montajı oynar. Sendeleme ve
  tükenme durumu ile süreleri bozulmaz. Normal zamanda boss'un hyper armor'ı (irkilmeme) kalır.
- **İtme:** her vuruşta vurulan, vuruşun yönünde geri kayar (hafif ~25 cm, ağır ~50 cm). Sendeliyken
  ya da tükenmişken 1,5 katı.

## Hedef dışı
UI, vuruş flaşı, infaz, ses katmanları, müzik (ayrı konuşulacak). Hasar vermeyen vuruşlar: oyun logu
gelince bakılacak.

## Kurucuya kalanlar
- Hit tepkisi, oyuncunun yön tabanlı GA_HitReact'ini kullanır. Sendeleme etiketi tepki boyunca korunur.
- Vuruşun Sha Chi düşürmesi tükenmeyi tetikleyebilir. Sha Chi zaten tükenmişse vuruş onu düşürmez.
