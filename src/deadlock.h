// Kilitlenmeyi bulur ve çözer.
//
// Arka planda çalışan bir izleme iş parçacığı düzenli aralıklarla "kim kimi bekliyor"
// grafiğini çıkarır. Grafikte döngü varsa (C3, C4'ü; C4 de C3'ü bekliyorsa) kimse
// ilerleyemez, yani kilitlenme vardır.
#ifndef DEADLOCK_H
#define DEADLOCK_H

#include "common/types.h"

// İzlemeyi başlatır. Başarılıysa 0, hata varsa -1 döner.
int deadlock_monitor_start(const Config *config);

// İzlemeyi durdurur ve iş parçacığının bitmesini bekler.
void deadlock_monitor_stop(void);

// Tek bir kontrol yapar ve bulduğu döngü sayısını döner. Üç şeye bakar:
//   1. döngüsel bekleme (C3 -> C4 -> C3)
//   2. uzun süredir bekleyen iş parçacıkları
//   3. çok bekleyeni olan kilitler
// Döngü bulursa loglar, sayacı artırır ve döngüdekilerden birini kurban seçer.
// Kurban kilidini bırakınca diğerleri devam edebilir.
int deadlock_check(void);

#endif
