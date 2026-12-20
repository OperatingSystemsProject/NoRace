# Rapor Taslağı – Kişi 2 (Kilitlenme Bölümleri)

Bu dosya, teknik raporun "d. Kilitlenme (deadlock) tespit yöntemi" bölümü ile
Deney 3 ve Deney 5 yorumları için taslaktır. Rapor kaynak kodu içermemelidir; bu
metinde de kod yoktur. Köşeli parantez içindeki `[...]` yerler, deneyler
çalıştırıldıktan sonra `logs/` klasöründeki sonuçlarla doldurulacaktır.

---

## d. Kilitlenme Tespit Yöntemi

### Kayıtlı kilit (tracked lock)
Standart bir mutex, kilidi o anda hangi iş parçacığının tuttuğunu veya kimin
beklediğini dışarıya söylemez. Kilitlenmeyi tespit edebilmek için her tampon
kilidini "kayıtlı kilit" adını verdiğimiz bir yapıyla sardık. Bu yapı, ortak bir
kayıt tablosunda her kilit için sahibini, her iş parçacığı için de beklediği kilidi
ve beklemeye başladığı anı tutar. Tablo kendi ayrı mutex'iyle korunur; bu mutex
yalnızca tablo okunup yazılırken çok kısa süre tutulur ve tutulurken başka hiçbir
kilit beklenmez. Böylece tespit mekanizmasının kendisi yeni bir kilitlenmeye yol
açamaz.

Kilit alınırken önce beklemeden denenir. Kilit başkasındaysa iş parçacığı tabloya
"bu kilidi bekliyorum" kaydını yazar ve kilidi 50 ms'lik zaman aşımlı denemelerle
bekler. Her zaman aşımında, izleyici tarafından kurban seçilip seçilmediğine bakar.
Düz (süresiz) kilit beklemesi kullanılsaydı, kilitlenmiş bir iş parçacığını
uyandırıp kilitlenmeyi çözmek mümkün olmazdı. Kilit bırakılırken önce sahiplik
kaydı silinir, sonra mutex bırakılır; ters sırada yapılsaydı kilidi hemen alan
iş parçacığının sahiplik kaydı yanlışlıkla silinebilirdi.

Ayrıca tampon dolu veya boş olduğu için semaforda bekleyen iş parçacıkları da
tabloya kaydedilir. Bu beklemeler kilit beklemesi değildir ama iş parçacığını yine
bloke eder; Deney 5'teki döngüsel bağımlılığı analiz edebilmek için gereklidir.

### İzleme iş parçacığı ve bekleme grafiği (wait-for graph)
Program başında ayrı bir izleme iş parçacığı başlatılır ve her 100 ms'de bir kayıt
tablosunun tutarlı bir anlık kopyasını alır. Bu kopyadan bir bekleme grafiği
oluşturulur: düğümler iş parçacıklarıdır; Ti bir kilidi bekliyor ve o kilidi Tj
tutuyorsa Ti'den Tj'ye bir kenar çizilir. Bir iş parçacığı aynı anda yalnızca bir
kilit bekleyebildiği için her düğümden en fazla bir kenar çıkar.

Grafikte derinlik öncelikli arama (DFS) ile döngü aranır. Düğümler beyaz (ziyaret
edilmedi), gri (şu anki yolun üzerinde) ve siyah (incelendi) olarak boyanır;
arama sırasında gri bir düğüme geri dönülmesi döngü bulunduğu anlamına gelir.
Döngü, Coffman koşullarından döngüsel beklemenin (circular wait) gerçekleştiğini
gösterir; diğer üç koşul (karşılıklı dışlama, tut ve bekle, geri alınamazlık) iç
içe kilit kullanan senaryoda zaten sağlandığından döngü = kilitlenmedir.

Bulunan her kilitlenme "C3 -> C4 -> C3" biçiminde, her iş parçacığının hangi kilidi
tuttuğu ve hangisini ne kadar süredir beklediğiyle birlikte kullanıcıya gösterilir
ve kilitlenme sayacı artırılır (kilitlenme sıklığı metriği bu sayaçtan hesaplanır).

### Bloke iş parçacıkları ve kaynak çekişmesi
Her kontrolde ayrıca:
- 1 saniyeden uzun süredir bir kilidi veya tamponu bekleyen iş parçacıkları
  "bloke" olarak raporlanır (aynı bekleyiş yalnızca bir kez).
- Aynı kilidi aynı anda en az iki iş parçacığı bekliyorsa ya da aynı tamponda en az
  iki iş parçacığı yer/öğe bekliyorsa bu "kaynak çekişmesi" olarak kaydedilir. Ekranı
  doldurmamak için ayrıntı satırları (her kaynak için en fazla saniyede bir) yalnızca
  log dosyasına yazılır; program sonunda her kilit ve tampon için çekişme görülen
  kontrol sayısı ve aynı anda en çok bekleyen iş parçacığı sayısı ekrana özetlenir.

### Tampon kaynaklı kilitlenme (döngüsel bağımlılık)
Semafor beklemelerinin tek bir "sahibi" yoktur: dolu bir tamponda yer bekleyen
iş parçacığını, o tamponun tüketicilerinden herhangi biri kurtarabilir. Bu nedenle
bu beklemeler için basit döngü araması yeterli değildir. İzleyici şu analizi yapar:
bloke olmayan iş parçacıkları "ilerleyebilir" kabul edilir; bir kilidi bekleyen,
kilidin sahibi ilerleyebiliyorsa; dolu tamponda yer bekleyen, o tamponun bir
tüketicisi ilerleyebiliyorsa; boş tamponda öğe bekleyen, o tampona üreten biri
ilerleyebiliyorsa ilerleyebilir. Bu kural değişiklik kalmayana kadar uygulanır.
Sonunda ilerleyemeyen bloke iş parçacıkları kalırsa, bunları uyandırabilecek herkes
de bloke demektir; bu bir kilitlenmedir ve raporlanır. Yanlış alarmı önlemek için
yalnızca 1 saniyeden uzun beklemeler hesaba katılır.

### Kurtarma
Kilit döngüsü bulunduğunda döngüdeki iş parçacıklarından en kısa süredir bekleyeni
kurban seçilir (en az emeği boşa harcayan ve uzun bekleyenlere öncelik veren seçim).
Kurbanın kilit beklemesi en geç 50 ms içinde "kurban seçildin" sonucuyla sona erer;
kurban elindeki kilidi bırakır, kısa bir süre bekler ve işlemini baştan dener. Hiçbir
iş parçacığı sonlandırılmaz ve hiçbir öğe kaybolmaz: kurban öğeyi henüz tampondan
almadığı için işlem yarım kalmaz. Program sonunda yapılan "eklenen = alınan +
tamponda kalan" kontrolü bunu doğrular. Kurban henüz uyanmadan yapılan bir sonraki
kontrolde aynı döngü yeniden sayılmaz.

Tampon kaynaklı kilitlenmede ise semafor beklemesi geri alınamadığı için otomatik
kurtarma yapılmaz, yalnızca tespit edilip kullanıcıya gösterilir.

---

## Deney 3 – Kilitlenme

**Kurulum:** 4 üretici (P1, P2 → A; P3, P4 → B), 5 tüketici, A[5], B[5], her biri
10 ms, 60 sn. C1 A'yı, C2 B'yi tüketir. C3 ve C5 A'dan alıp B'ye, C4 B'den alıp A'ya
taşır. `--unsafe` modunda taşıyan tüketiciler iki kilidi iç içe ve zıt sırada alır
(C3/C5: önce A sonra B; C4: önce B sonra A). İlk kilidi aldıktan sonra 10 ms
beklemeleri, karşı tarafın da ilk kilidini almasına fırsat vererek kilitlenmeyi
yapay olarak tetikler.

**Sonuçlar:** (`bash scripts/deadlock_deneyleri.sh` çıktısından)

> Aşağıdaki sayılar 17.12.2026'da WSL Ubuntu 26.04'te, geçici bir test ayar okuyucusuyla
> alınan ön ölçümlerdir (config.c henüz yazılmadığı için). Verim, metrics modülü
> hazır olmadığından "alınan öğe / 60 sn" olarak elle hesaplandı. Son raporda Kişi 3'ün
> metrics çıktısıyla güncellenmelidir.

| Mod | Kilitlenme sayısı | Sıklık | Kurtarılan kurban | Alınan öğe | Verim (öğe/sn) | Tutarlılık |
|---|---|---|---|---|---|---|
| --unsafe | 311 | ~5,2 / sn | 311 | 9114 | ~152 | doğru (9122 = 9114 + 8) |
| normal | 0 | 0 | 0 | 18652 | ~311 | doğru (18662 = 18652 + 10) |

Kilit ve izleyici kodu ThreadSanitizer ile derlenip (`make tsan`) Deney 3 `--unsafe`
modunda çalıştırıldı; hiçbir yarış durumu uyarısı çıkmadı.

Ek gözlemler (`--unsafe`): 599 kontrolün 311'inde kilitlenme bulundu; A kilidini aynı
anda en çok 4, B kilidini en çok 4 iş parçacığı bekledi. Normal modda iki kilit için
de aynı anda en fazla 1 bekleyen görüldü (kilit çekişmesi yok).

**Yorum (taslak):** `--unsafe` modunda kilitlenmeler program boyunca tekrar tekrar
oluştu (60 sn'de 311 kez) ve her biri C3 -> C4 -> C3 veya C5 -> C4 -> C5 biçiminde iki
iş parçacıklı bir döngü olarak tespit edildi. Loglara göre döngü ilk kurulduktan
yaklaşık 90 ms sonra izleyici tarafından bulunuyor, kurban yaklaşık 10 ms içinde
kilidini bırakıyor; yani her kilitlenme en fazla bir kontrol aralığı (100 ms) artı bir
zaman aşımı (50 ms) içinde çözülüyor ve sistem hiç durmadan çalışmaya devam ediyor.
Bulunan her kilitlenme için tam olarak bir kurban geri çekildi (311 = 311); aynı
kilitlenme iki kez sayılmadı. Kurtarma sırasında öğe kaybı olmadı: eklenen = alınan +
tamponda kalan eşitliği sağlandı. Normal modda tüketiciler kilitleri iç içe almadığı
(tut ve bekle koşulu oluşmadığı) için hiç kilitlenme görülmedi; bu, kilitlenmenin
kaynağının zıt kilit sırası olduğunu doğrular. Kilitlenmeler ve kurtarma beklemeleri
yüzünden `--unsafe` modunda verim yaklaşık %51 düştü (311 → 152 öğe/sn).

---

## Deney 5 – Döngüsel Bağımlılık

**Kurulum:** 2 üretici (her biri 100 ms, A'ya), 10 tüketici (her biri 10 ms), A[5],
B[5]. C1, C2: A → B; C3–C8: B → A; C9, C10: A'yı tüketir. Öğeler A ile B arasında
dolaşır; sistemden yalnızca C9 ve C10 aracılığıyla çıkar.

**Sonuçlar:**

(Ön ölçüm, aynı koşullarda.)

| Mod | Kilit döngüsü | Tampon kilitlenmesi | Bloke uyarısı | Tampon çekişmesi (A / B, 599 kontrolde) | En çok bekleyen (A / B tamponu) | Alınan öğe | Verim (öğe/sn) |
|---|---|---|---|---|---|---|---|
| normal | 0 | 0 | 0 | 597 / 597 | 4 / 6 | 3588 | ~60 |
| --unsafe | 56 | 0 | 0 | 593 / 597 | 4 / 6 | 3997 | ~67 |

**Yorum (taslak):** Tamponlar arasında A → B → A biçiminde döngüsel bir bağımlılık
vardır. Normal modda bu bağımlılık kilitlenmeye dönüşmedi: C9 ve C10 A'yı sistemden
çıkardığı ve üreticiler çalışmaya devam ettiği için tampon analizinde "ilerleyemeyen"
iş parçacığı hiç kalmadı (0 tampon kilitlenmesi). Üreticiler yavaş (100 ms, toplam
~20 öğe/sn), tüketiciler hızlı (10 ms) olduğu için tüketiciler zamanlarının çoğunu
boş tamponda öğe bekleyerek geçirdi: neredeyse her kontrolde A tamponunda 4'e, B
tamponunda 6'ya kadar iş parçacığı öğe bekliyordu (kaynak çekişmesi), buna karşılık
kilit çekişmesi hiç görülmedi. Darboğaz kilitler değil üretim hızıdır.

`--unsafe` modunda C1/C2 (önce A sonra B) ile C3–C8 (önce B sonra A) kilitleri zıt
sırada aldığından, Deney 3'tekine benzer iki iş parçacıklı kilit döngüleri oluştu
(60 sn'de 56 kez, ör. C2 -> C3 -> C2) ve hepsi kurban seçilerek çözüldü. Kilitlenme
sayısı Deney 3'e göre çok daha düşük, çünkü tüketiciler kilit almadan önce semaforda
öğe bekliyor ve sistemde dolaşan öğe sayısı az; iki taşıyıcının aynı anda zıt yönde
öğe bulması seyrek oluyor. Verim de kilitlenmeden belirgin şekilde etkilenmedi (fark
ölçüm gürültüsü düzeyinde), çünkü belirleyici olan yine üretim hızı.

Doğrulama için ayrıca çıkışı olmayan bir A ↔ B döngüsü (A[2], B[2], tek üretici, iki
taşıyıcı, tüketici yok) denendi: tamponlar dolunca üç iş parçacığı da bloke oldu ve
izleyici yaklaşık 1,1 sn sonra bunu "tampon kaynaklı döngüsel bağımlılık" kilitlenmesi
olarak bir kez raporladı. Bu deney, döngüsel bağımlılığın tek başına kilitlenme
anlamına gelmediğini, kilitlenme için döngünün kırılamaz olması (bekleyenleri
kurtarabilecek herkesin de bloke olması) gerektiğini gösterir.
