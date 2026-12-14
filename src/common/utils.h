// Zaman ölçme ve bekleme fonksiyonları.
#ifndef UTILS_H
#define UTILS_H

// Sabit bir andan beri geçen süreyi milisaniye olarak verir. Tek başına bir anlamı
// yok; iki çağrının farkını alarak geçen süreyi buluyoruz.
double now_ms(void);

// Çağıran iş parçacığını verilen süre kadar uyutur. sleep() yalnızca saniye
// aldığı için 10 ms gibi kısa beklemelerde bunu kullanıyoruz.
void sleep_ms(int ms);

#endif
