# Kilitlenme Tespiti, Deney 3 ve Deney 5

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
Kurbanın kilit beklemesi yaklaşık 50 ms içinde "kurban seçildin" sonucuyla sona erer;
kurban elindeki kilidi bırakır, kısa bir süre bekler ve işlemini baştan dener. Hiçbir
iş parçacığı sonlandırılmaz ve hiçbir öğe kaybolmaz: kurban öğeyi henüz tampondan
almadığı için işlem yarım kalmaz. Program sonunda yapılan "eklenen = alınan +
tamponda kalan" kontrolü bunu doğrular. Kurban henüz uyanmadan yapılan bir sonraki
kontrolde aynı döngü yeniden sayılmaz.

Tampon kaynaklı kilitlenmede ise semafor beklemesi geri alınamadığı için otomatik
kurtarma yapılmaz, yalnızca tespit edilip kullanıcıya gösterilir.

---

## Deney 3: Kilitlenme

**Kurulum:** 4 üretici (P1 ve P2 A'ya, P3 ve P4 B'ye üretir), 5 tüketici, A[5], B[5], her biri
10 ms, 60 sn. C1 A'yı, C2 B'yi tüketir. C3 ve C5 A'dan alıp B'ye, C4 B'den alıp A'ya
taşır. `--unsafe` modunda taşıyan tüketiciler iki kilidi iç içe ve zıt sırada alır
(C3/C5: önce A sonra B; C4: önce B sonra A). İlk kilidi aldıktan sonra 10 ms
beklemeleri, karşı tarafın da ilk kilidini almasına fırsat vererek kilitlenmeyi
yapay olarak tetikler.

**Sonuçlar:** (`outputs/deney3_ozet.txt` ve `outputs/deney3_normal_ozet.txt`)

| Mod | Kilitlenme sayısı | Sıklık | Kurtarılan kurban | Alınan öğe | Verim (öğe/sn) | Ort. bekleme (ms) | Kilit beklemesi (ms) | Tutarlılık |
|---|---|---|---|---|---|---|---|---|
| --unsafe | 283 | 4,716 / sn | 283 | 8289 | 138,14 | 21,970 | 129.556,47 | doğru (8295 = 8289 + 6) |
| normal | 0 | 0 | 0 | 18668 | 311,12 | 6,110 | 2.947,98 | doğru (18678 = 18668 + 10) |

Program ThreadSanitizer ile derlenip (`make tsan`) Deney 3 ve Deney 5'in iki modunda da
8'er saniye çalıştırıldı; hiçbir yarış durumu uyarısı çıkmadı.

Ek gözlemler: `--unsafe` modunda 577 kontrolün 283'ünde kilitlenme bulundu; A kilidini
aynı anda en çok 4, B kilidini en çok 3 iş parçacığı bekledi. Normal modda kilitlerde
aynı anda en fazla 1 bekleyen görüldü (kilit çekişmesi yok).

**Yorum:** `--unsafe` modunda kilitlenmeler program boyunca tekrar tekrar oluştu
(60 sn'de 283 kez). Hepsi iki iş parçacıklı bir döngüydü: 134'ü C3 ile C4, 149'u C5 ile
C4 arasında oluştu. C4 hepsinde var, çünkü kilitleri ters sırada alan tek tüketici o.
Loglara göre bir kilitlenme oluştuktan ortalama 54 ms sonra bulundu, kurban da bundan
ortalama 36 ms sonra beklemeyi bıraktı. Yani bir kilitlenme ortalama 89 ms, en fazla
170 ms sürdü. En kötü durumda 100 ms'lik kontrol aralığı ile 50 ms'lik zaman aşımının
toplamı, yani 150 ms civarı bekleniyordu; ölçülen en uzun süre bunu biraz aştı. Bulunan
her kilitlenme için tam olarak bir kurban geri çekildi (283 = 283). Kurtarma sırasında
öğe kaybı olmadı: eklenen = alınan + tamponda kalan eşitliği sağlandı.

Normal modda tüketiciler kilitleri iç içe almadığı (tut ve bekle koşulu oluşmadığı) için
hiç kilitlenme görülmedi; iki modun farkı kilitlerin iç içe ve zıt sırada alınması
olduğundan, kilitlenmenin kaynağı da budur. `--unsafe` modunda verim yaklaşık %56 düştü
(311,12'den 138,14 öğe/sn'ye), işlem başına ortalama bekleme yaklaşık 3,6 katına, toplam
kilit beklemesi ise yaklaşık 44 katına çıktı. Bu farkın bir kısmı kilitlenmelerden, bir
kısmı da taşıyıcıların ilk kilidi tutarken bilerek 10 ms beklemesinden kaynaklanıyor.

---

## Deney 5: Döngüsel Bağımlılık

**Kurulum:** 2 üretici (her biri 100 ms, A'ya), 10 tüketici (her biri 10 ms), A[5],
B[5]. C1 ve C2 A'dan B'ye, C3–C8 B'den A'ya taşır; C9 ve C10 A'yı tüketir. Öğeler A ile B arasında
dolaşır; sistemden yalnızca C9 ve C10 aracılığıyla çıkar.

**Sonuçlar:** (`outputs/deney5_ozet.txt` ve `outputs/deney5_unsafe_ozet.txt`)

| Mod | Kilitlenme sayısı | Sıklık | Tampon kilitlenmesi | Bloke uyarısı | Tampon çekişmesi (A / B) | En çok bekleyen (A / B tamponu) | Alınan öğe | Verim (öğe/sn) | Kilit beklemesi (ms) | Tutarlılık |
|---|---|---|---|---|---|---|---|---|---|---|
| normal | 0 | 0 | 0 | 0 | 598 / 598 (599 kontrol) | 4 / 6 | 3602 | 60,03 | 392,89 | doğru (3602 = 3602 + 0) |
| --unsafe | 86 | 1,433 / sn | 0 | 12 | 572 / 590 (591 kontrol) | 4 / 6 | 3560 | 59,33 | 31.830,18 | doğru (3560 = 3560 + 0) |

**Yorum:** Tamponlar arasında A'dan B'ye, oradan yine A'ya dönen döngüsel bir bağımlılık
vardır. Normal modda bu bağımlılık kilitlenmeye dönüşmedi: C9 ve C10 A'yı sistemden
çıkardığı ve üreticiler çalışmaya devam ettiği için tampon analizinde "ilerleyemeyen"
iş parçacığı hiç kalmadı (0 tampon kilitlenmesi). Üreticiler yavaş (100 ms, toplam
~20 öğe/sn), tüketiciler hızlı (10 ms) olduğu için tüketiciler zamanlarının çoğunu
boş tamponda öğe bekleyerek geçirdi: neredeyse her kontrolde aynı tamponda birden çok
bekleyen vardı (A'da en çok 4, B'de en çok 6), buna karşılık kilit çekişmesi hiç
görülmedi. Darboğaz kilitler değil üretim hızıdır.

`--unsafe` modunda C1/C2 (önce A sonra B) ile C3–C8 (önce B sonra A) kilitleri zıt
sırada aldığından, Deney 3'tekine benzer iki iş parçacıklı kilit döngüleri oluştu
(60 sn'de 86 kez, ör. C2 -> C3 -> C2). Her döngüde C1 ya da C2 ile C3–C8'den biri vardı
ve hepsi kurban seçilerek çözüldü (86 = 86); bir kilitlenme ortalama 91 ms, en fazla
156 ms sürdü. Kilitlenme sayısı Deney 3'ün üçte birinden az, çünkü tüketiciler kilit
almadan önce semaforda öğe bekliyor ve sistemde dolaşan öğe sayısı az; iki taşıyıcının
aynı anda zıt yönde öğe bulması daha seyrek oluyor.

Toplam kilit beklemesi yaklaşık 81 katına çıktığı halde (392,89 ms'den 31.830,18 ms'ye)
verim neredeyse aynı kaldı (60,03 ve 59,33 öğe/sn). Bunun nedeni belirleyici olanın yine
üretim hızı olması: `--unsafe` modunda bile toplam bloke süresinin yaklaşık %94'ü
kilitte değil tamponda beklemekle geçti. 12 bloke uyarısının hepsi C3–C8'in boş B tamponunda 1 saniyeden
biraz uzun öğe beklemesinden geldi; bunlar kilitlenme değil, kendiliğinden bitti.

Doğrulama için ayrıca A ile B arasında çıkışı olmayan bir döngü (A[2], B[2], tek üretici, iki
taşıyıcı, tüketici yok) denendi: tamponlar dolunca üç iş parçacığı da bloke oldu ve
izleyici yaklaşık 1,1 sn sonra bunu "tampon kaynaklı döngüsel bağımlılık" kilitlenmesi
olarak bir kez raporladı. Bu deney, döngüsel bağımlılığın tek başına kilitlenme
anlamına gelmediğini, kilitlenme için döngünün kırılamaz olması (bekleyenleri
kurtarabilecek herkesin de bloke olması) gerektiğini gösterir.
