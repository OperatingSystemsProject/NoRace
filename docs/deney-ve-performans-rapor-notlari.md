## Deneyler

Sistemin farklı eşzamanlılık koşulları altındaki davranışını gözlemlemek amacıyla, çalışma süresi her biri 60 saniye olacak şekilde beş ana deney senaryosu ve iki ek mod karşılaştırması (Deney 3 normal mod ve Deney 5 `--unsafe` modu) yürütülmüştür. Tüm çalıştırmalarda doğruluk kanıtı olarak `Toplam Eklenen = Toplam Alınan + Tamponda Kalan` eşitliği kontrol edilmiş ve tamamında sıfır veri kaybı ile tam tutarlılık sağlanmıştır.

### Deney Senaryoları ve Gözlemler

* **Deney 1 – Düşük Yük:** 2 üretici (10 ms) ve 2 tüketici (10 ms), 6 kapasiteli tek bir `A` tamponu üzerinde dengeli biçimde çalıştırılmıştır. Kilit çekişmesi minimum düzeyde kalmış (599 kontrolde yalnızca 7 kez, en fazla 3 bekleyen), tampon beklemesi neredeyse hiç yaşanmamış ve kilitlenme oluşmamıştır.
* **Deney 2 – Yüksek Yük:** İş parçacığı sayısı 10 üretici (10 ms) ve 10 tüketiciye (10 ms), tampon boyutu ise 20'ye çıkarılmıştır. Eşzamanlı erişim arttığı için `A` kilidinde 113 kontrolde çekişme (aynı anda en fazla 19 bekleyen) gözlenmesine rağmen sistem yüksek verimle (869,52 öğe/sn) ve kilitlenme olmadan çalışmıştır.
* **Deney 3 – Kilitlenme (`--unsafe` ve Normal Mod):** 4 üretici (10 ms) ve 5 tüketici (10 ms), `A[5]` ve `B[5]` tamponları üzerinde çalıştırılmıştır.
  * `--unsafe` modunda çift yönlü aktarım yapan tüketiciler kilitleri zıt sırada (`A -> B` ve `B -> A`) aldığından 60 saniye içinde **283 kez döngüsel bekleme (deadlock)** tespit edilmiş ve kurban seçimiyle sistemin çalışmaya devam etmesi sağlanmıştır.
  * Aynı yapılandırma normal (güvenli) modda çalıştırıldığında **0 kilitlenme** gözlenmiş, verim 138,14 öğe/sn'den **311,12 öğe/sn**'ye yükselmiş ve ortalama bekleme 21,970 ms'den **6,110 ms**'ye düşmüştür.
* **Deney 4 – Darboğaz:** 4 yavaş üreticiye (50 ms) karşılık 10 hızlı tüketici (10 ms), `A[5]` tamponunda çalıştırılmıştır. Üretim hızı tüketim hızının çok altında kaldığı için tüketiciler zamanlarının büyük çoğunluğunu boş tamponda öğe bekleyerek geçirmiştir (599 kontrolün 598'inde tampon çekişmesi, aynı anda en fazla 10 bekleyen).
* **Deney 5 – Döngüsel Bağımlılık (Normal ve `--unsafe` Mod):** 2 yavaş üretici (100 ms) `A` tamponuna üretim yaparken; 2 tüketici `A`'dan `B`'ye, 6 tüketici `B`'den `A`'ya aktarım yapmış, 2 tüketici ise yalnızca `A` tamponunu tüketmiştir.
  * Normal modda veri akışının döngüsel olmasına rağmen **0 kilitlenme** gözlenmiştir; `A` tamponunu sürekli boşaltan 2 saf tüketici (`C9`, `C10`) ve yavaş üretim hızı tamponların aynı anda tamamen dolup sistemi tıkamasını engellemiştir.
  * `--unsafe` modunda ise zıt sıralı kilit alımı nedeniyle 60 saniyede **86 kez kilitlenme** (1,433 /sn) meydana gelmiş ve kilit bekleme süresi 392,89 ms'den **31.830,18 ms**'ye yükselmiştir.

---

### Deney Sonuçları Karşılaştırma Tablosu

| Deney | İş Parçacığı | Tampon | Üretilen / Tüketilen | Verim (öğe/sn) | Ort. Bekleme (ms) | Toplam Bloke (ms) | Tampon / Kilit Bloke (ms) | Deadlock (Adet / Sıklık) | CPU (%) | Doğruluk |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **1. Düşük Yük** | 2Ü, 2T | A[6] | 11.376 / 11.372 | 189,52 | 0,165 | 3.745,45 | 667,17 / 3.078,28 | 0 (0,000 /sn) | %2,29 | Doğru |
| **2. Yüksek Yük** | 10Ü, 10T | A[20] | 52.190 / 52.175 | 869,52 | 1,230 | 128.343,05 | 30.735,54 / 97.607,51 | 0 (0,000 /sn) | %10,56 | Doğru |
| **3. Kilitlenme (`--unsafe`)** | 4Ü, 5T | A[5], B[5] | 8.295 / 8.289 | 138,14 | 21,970 | 364.354,31 | 234.797,84 / 129.556,47 | 283 (4,716 /sn) | %3,08 | Doğru |
| **3b. Kilitlenme (Normal)** | 4Ü, 5T | A[5], B[5] | 18.678 / 18.668 | 311,12 | 6,110 | 228.197,71 | 225.249,72 / 2.947,98 | 0 (0,000 /sn) | %4,60 | Doğru |
| **4. Darboğaz** | 4Ü, 10T | A[5] | 4.758 / 4.758 | 79,30 | 57,921 | 551.175,96 | 550.581,17 / 594,79 | 0 (0,000 /sn) | %1,45 | Doğru |
| **5. Döngüsel (Normal)** | 2Ü, 10T | A[5], B[5] | 3.602 / 3.602 | 60,03 | 78,083 | 562.506,89 | 562.114,00 / 392,89 | 0 (0,000 /sn) | %1,06 | Doğru |
| **5b. Döngüsel (`--unsafe`)** | 2Ü, 10T | A[5], B[5] | 3.560 / 3.560 | 59,33 | 76,274 | 543.072,54 | 511.242,36 / 31.830,18 | 86 (1,433 /sn) | %1,34 | Doğru |

---

## Performans Değerlendirmesi

Elde edilen deneysel bulgular, sistem performansının iş parçacığı sayısı, üretim-tüketim hız dengesi ve kilitlenme sıklığından doğrudan etkilendiğini göstermektedir:

* **Verim (Throughput):** En yüksek verim, dengeli ve yüksek eşzamanlılığa sahip **Deney 2'de (869,52 öğe/sn)** elde edilmiştir; bu değer Deney 1'in (189,52 öğe/sn) yaklaşık 4,6 katıdır. Üretim hızının kısıtlandığı Deney 4 (79,30 öğe/sn) ve Deney 5'te (60,03 öğe/sn) verim keskin biçimde düşmüştür. Deney 3'te ise `--unsafe` modunda sık yaşanan kilitlenmeler nedeniyle verim 138,14 öğe/sn'de kalırken, aynı senaryonun normal modunda 311,12 öğe/sn'ye çıkmıştır.

![Sistem Verimi](grafikler/grafik_verim.png)

* **Bekleme ve Bloke Süreleri:** Dengeli senaryolarda (Deney 1 ve 2) işlem başına ortalama bekleme oldukça düşüktür (0,165 ms ve 1,230 ms) ve bloke süresinin büyük kısmı mutex kilit çekişmesinden kaynaklanmaktadır. Darboğaz (Deney 4: 57,921 ms) ve Döngüsel Bağımlılık (Deney 5: 78,083 ms) senaryolarında ise toplam bloke süresi 550 saniyenin üzerine çıkmış, ancak bu sürenin %99,9'u kilit çekişmesinden değil, boş tamponda veri beklemekten (semafor beklemesi) kaynaklanmıştır.

![Ortalama Bekleme Süresi](grafikler/grafik_bekleme.png)

![Toplam Bloke Süresi Dağılımı](grafikler/grafik_bloke.png)

* **Kilitlenme Maliyeti:** Deney 3 (`--unsafe`) senaryosunda saniyede ortalama 4,716 kilitlenme yaşanması, kilit bekleme süresini 129.556,47 ms'ye, işlem başına ortalama beklemeyi ise 21,970 ms'ye yükseltmiştir (normal modda kilit beklemesi yalnızca 2.947,98 ms'dir). Benzer şekilde Deney 5'in `--unsafe` modunda 86 kilitlenme yaşanmış ve kilit bekleme süresi 392,89 ms'den 31.830,18 ms'ye çıkmıştır. Kurban seçimi mekanizması her iki durumda da sistemin tamamen donmasını engellemiştir.
* **CPU Kullanımı:** En yüksek CPU kullanımı %10,56 ile en fazla iş parçacığının aktif işlem yaptığı Deney 2'de görülmüştür. İş parçacıklarının zamanlarının çoğunu semaforlarda uyuyarak geçirdiği Deney 4 (%1,45) ve Deney 5'te (%1,06) CPU kullanımı minimumda kalmış; bu da meşgul bekleme (busy-waiting) yapılmadığını ve senkronizasyon mekanizmasının işlemciyi verimli kullandığını doğrulamıştır.
