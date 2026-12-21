# NoRace – Deneyler ve Performans Değerlendirmesi

## Deneyler

Sistemin farklı eşzamanlılık koşulları altındaki davranışını gözlemlemek amacıyla, çalışma süresi her biri 60 saniye (`t:60`) olacak şekilde beş ayrı deney senaryosu yürütülmüştür. Tüm deneylerde doğruluk kanıtı olarak `Toplam Eklenen = Toplam Alınan + Tamponda Kalan` eşitliği kontrol edilmiş ve beş deneyin tamamında sıfır veri kaybı ile tam tutarlılık sağlanmıştır.

### Deney Senaryoları ve Gözlemler

* **Deney 1 – Düşük Yük:** 2 üretici (10 ms) ve 2 tüketici (10 ms), 6 kapasiteli tek bir `A` tamponu üzerinde dengeli biçimde çalıştırılmıştır. Kilit çekişmesi minimum düzeyde kalmış (599 kontrolde yalnızca 7 kez), tampon beklemesi neredeyse hiç yaşanmamış ve kilitlenme oluşmamıştır.
* **Deney 2 – Yüksek Yük:** İş parçacığı sayısı 10 üretici (10 ms) ve 10 tüketiciye (10 ms), tampon boyutu ise 20'ye çıkarılmıştır. Eşzamanlı erişim arttığı için `A` kilidinde 98 kontrolde çekişme (aynı anda en fazla 15 bekleyen) gözlenmesine rağmen sistem yüksek verimle (900,57 öğe/sn) ve kilitlenme olmadan çalışmıştır.
* **Deney 3 – Kilitlenme (`--unsafe`):** 4 üretici (10 ms) ve 5 tüketici (10 ms), `A[5]` ve `B[5]` tamponları üzerinde çalıştırılmıştır. Çift yönlü aktarım yapan tüketiciler kilitleri zıt sırada (`A -> B` ve `B -> A`) aldığından 60 saniye içinde **263 kez döngüsel bekleme (deadlock)** tespit edilmiştir (`C3 -> C4 -> C3` ve `C5 -> C4 -> C5`). İzleyici iş parçacığı her kilitlenmede en kısa süredir bekleyen iş parçacığını kurban seçerek kilidini bıraktırmış ve sistemin durmadan çalışmasını sürdürmesini sağlamıştır.
* **Deney 4 – Darboğaz:** 4 yavaş üreticiye (50 ms) karşılık 10 hızlı tüketici (10 ms), `A[5]` tamponunda çalıştırılmıştır. Üretim hızı tüketim hızının çok altında kaldığı için tüketiciler zamanlarının büyük çoğunluğunu boş tamponda öğe bekleyerek geçirmiştir (599 kontrolün 598'inde tampon çekişmesi, aynı anda en fazla 10 bekleyen).
* **Deney 5 – Döngüsel Bağımlılık:** 2 yavaş üretici (100 ms) `A` tamponuna üretim yaparken; 2 tüketici `A`'dan `B`'ye, 6 tüketici `B`'den `A`'ya aktarım yapmış, 2 tüketici ise yalnızca `A` tamponunu tüketmiştir. Veri akışının döngüsel olmasına rağmen 60 saniye boyunca **0 kilitlenme** gözlenmiştir. Bunun temel nedeni, `A` tamponunu sürekli boşaltan 2 saf tüketicinin (`C9`, `C10`) ve yavaş üretim hızının tamponların aynı anda tamamen dolup sistemi tıkamasını engellemesidir.

### Deney Sonuçları Karşılaştırma Tablosu

| Deney | İş Parçacığı | Tampon | Üretilen / Tüketilen | Verim (öğe/sn) | Ort. Bekleme (ms) | Toplam Bloke (ms) | Tampon / Kilit Bloke (ms) | Deadlock (Adet / Sıklık) | CPU (%) | Doğruluk |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **1. Düşük Yük** | 2Ü, 2T | A\[6\] | 11.466 / 11.463 | 191,04 | 0,066 | 3.044,60 | 252,29 / 2.792,31 | 0 (0,000 /sn) | %2,22 | Doğru |
| **2. Yüksek Yük** | 10Ü, 10T | A\[20\] | 54.042 / 54.036 | 900,57 | 0,414 | 89.537,93 | 15.457,64 / 74.080,29 | 0 (0,000 /sn) | %12,45 | Doğru |
| **3. Kilitlenme (`--unsafe`)** | 4Ü, 5T | A\[5\], B\[5\] | 8.732 / 8.723 | 145,37 | 10,022 | 355.210,55 | 230.883,33 / 124.327,22 | 263 (4,383 /sn) | %3,46 | Doğru |
| **4. Darboğaz** | 4Ü, 10T | A\[5\] | 4.757 / 4.756 | 79,26 | 28,952 | 551.123,57 | 550.602,50 / 521,07 | 0 (0,000 /sn) | %1,53 | Doğru |
| **5. Döngüsel Bağımlılık** | 2Ü, 10T | A\[5\], B\[5\] | 3.579 / 3.579 | 59,65 | 39,274 | 562.636,69 | 562.188,35 / 448,34 | 0 (0,000 /sn) | %0,99 | Doğru |

---

## Performans Değerlendirmesi

Elde edilen deneysel bulgular, sistem performansının iş parçacığı sayısı, üretim-tüketim hız dengesi ve kilitlenme sıklığından doğrudan etkilendiğini göstermektedir.

### Verim (Throughput) Analizi

En yüksek verim, dengeli ve yüksek eşzamanlılığa sahip **Deney 2'de (900,57 öğe/sn)** elde edilmiştir; bu değer Deney 1'in (191,04 öğe/sn) yaklaşık 4,7 katıdır. Buna karşın üretim hızının kısıtlandığı Deney 4 (79,26 öğe/sn) ve Deney 5'te (59,65 öğe/sn) verim keskin biçimde düşmüştür. Deney 3'te ise sık yaşanan kilitlenmeler ve kurtarma süreçleri nedeniyle verim 145,37 öğe/sn seviyesinde kalmıştır.

![Deneylere Göre Sistem Verimi]![Sistem Verimi](grafikler/grafik_verim.png)


### Bekleme ve Bloke Süreleri

Dengeli senaryolarda (Deney 1 ve 2) işlem başına ortalama bekleme 1 ms'nin altındadır (0,066 ms ve 0,414 ms) ve bloke süresinin büyük kısmı mutex kilit çekişmesinden kaynaklanmaktadır. Darboğaz (Deney 4) ve Döngüsel Bağımlılık (Deney 5) senaryolarında ise toplam bloke süresi 550 saniyenin üzerine çıkmış, ancak bu sürenin %99,9'u kilit çekişmesinden değil, boş tamponda veri beklemekten (semafor beklemesi) kaynaklanmıştır.

![Deneylere Göre İşlem Başına Ortalama Bekleme Süresi](grafikler/grafik_bekleme.png)

![Deneylere Göre Toplam Bloke Süresi Dağılımı](grafikler/grafik_bloke.png)

### Kilitlenme Maliyeti ve CPU Kullanımı

Deney 3'te saniyede ortalama 4,383 kilitlenme yaşanması, kilit bekleme süresini 124.327,22 ms'ye, işlem başına ortalama beklemeyi ise 10,022 ms'ye yükseltmiştir. Kurban seçimi mekanizması sistemin tamamen donmasını engellemiş, ancak tekrar deneme (retry) maliyeti verimi düşürmüştür.

CPU kullanımı açısından en yüksek değer %12,45 ile en fazla iş parçacığının aktif işlem yaptığı Deney 2'de görülmüştür. İş parçacıklarının zamanlarının çoğunu semaforlarda uyuyarak geçirdiği Deney 4 (%1,53) ve Deney 5'te (%0,99) CPU kullanımı minimumda kalmış; bu da meşgul bekleme (busy-waiting) yapılmadığını ve senkronizasyon mekanizmasının işlemciyi verimli kullandığını doğrulamıştır.