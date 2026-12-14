#include "config.h"

// TODO: dosyayı satır satır oku.
//   - // işaretinden sonrasını, boşlukları ve satır sonundaki \r'yi at
//   - satır boş kaldıysa geç
//   - satırın türünü bul:
//       A[22]     tampon
//       t:20      çalışma süresi (saniye)
//       P1>A      üretici
//       A>C1      tüketici
//       B>C3>A    tükettiğini başka tampona ekleyen tüketici
//       P1:2      aralık (milisaniye)
//   - P ile başlayan ad üretici, C ile başlayan ad tüketicidir
//   - hata say: tanımsız tampon, geçersiz sayı, süresi yazılmamış iş parçacığı,
//     3'ten az iş parçacığı
//
// \r'yi atmamızın sebebi: Windows'ta kaydedilen dosyalarda satır sonunda fazladan
// bu karakter var, atmazsak "A" ile "A\r" farklı isim sayılır.

int config_load(const char *path, Config *config)
{
    (void)path;
    (void)config;
    return -1;
}

void config_print(const Config *config)
{
    (void)config;
}
