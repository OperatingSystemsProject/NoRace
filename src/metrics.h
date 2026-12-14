// Performans ölçümleri.
#ifndef METRICS_H
#define METRICS_H

#include "common/types.h"

typedef enum {
    WAIT_BUFFER,  // tampon dolu ya da boş olduğu için bekleme
    WAIT_LOCK     // kilit başkasında olduğu için bekleme
} WaitType;

// Sayaçları sıfırlar. Başarılıysa 0, hata varsa -1 döner.
int metrics_init(const Config *config);

// ---------------- SAYAÇLAR ----------------
// Her iş parçacığı yalnızca kendi sayacını değiştirir.

void metrics_record_produce(int thread_id);  // buffer.c çağırır
void metrics_record_consume(int thread_id);  // buffer.c çağırır

// buffer.c ve lock.c çağırır. ms: ne kadar beklendiği.
void metrics_record_wait(int thread_id, WaitType type, double ms);

void metrics_record_deadlock(void);          // deadlock.c çağırır

// ---------------- RAPOR ----------------

// Program biterken özet tabloyu yazar:
//   - verim: saniyede tüketilen öğe
//   - ortalama bekleme: işlem başına düşen süre
//   - bloke süresi: her iş parçacığının toplam bekleyişi (tampon + kilit)
//   - kilitlenme sayısı ve sıklığı
//   - CPU kullanımı
void metrics_report(double elapsed_s);

#endif
