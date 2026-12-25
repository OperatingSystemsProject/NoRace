# NoRace
İşletim Sistemleri 2026-2027 Güz Dönem Projesi

Sınırlı tamponlar üzerinde çalışan çok iş parçacıklı üretici-tüketici sistemi
ve kilitlenme (deadlock) tespiti. C ve pthread ile yazılmıştır.

## Derleme (Ubuntu / WSL)

```bash
sudo apt install build-essential valgrind
make
```

## Çalıştırma

```bash
./norace configs/deney1.txt
./norace configs/deney3.txt --unsafe   # bilerek kilitlenen deney
```

`--unsafe` verilince iki tamponla çalışan tüketiciler ilk kilidi bırakmadan ikincisini
de istiyor. Kilitler ters sırada alındığı için kilitlenme oluşuyor, izleyici de bunu
bulup çözüyor. Bu modu kilitlenme tespitini denemek için ekledik. Seçenek verilmezse
kilitler tek tek alınıyor ve bu tür kilitlenme oluşmuyor.

Ayrıntıları ekran yerine dosyaya yazmak için:

```bash
mkdir -p logs
./norace configs/deney1.txt --log logs/deney1.txt
```

## Dosyalar

- `main.c`: programı başlatıyor, süre dolunca kapatıyor
- `buffer.c`: üreticilerle tüketicilerin paylaştığı tampon
- `producer.c` ve `consumer.c`: üretici ve tüketici iş parçacıkları
- `lock.c`: tamponları koruyan kilitler, kimin tuttuğunu da kaydediyor
- `deadlock.c`: kilitlenme var mı diye bakıyor, varsa çözüyor
- `config.c`: ayar dosyasını okuyor
- `logger.c`: olanları ekrana ve dosyaya yazıyor
- `metrics.c`: performans ölçümleri
- `common/`: ortak kullandığımız yapılar ve fonksiyonlar

Kodlar `src` klasöründe. `configs` klasöründe örnek ayar dosyası ve 5 deneyin ayarları, `docs` klasöründe rapor var.

## Grup üyeleri
-Gizem Molla
-Rana Nil Birinci
-Elif Avcu


