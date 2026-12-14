#include "metrics.h"

// TODO: her thread_id için ayrı sayaç tut.
//
// İş parçacıkları yalnızca kendi sayacına yazdığı için burada kilit gerekmiyor.
// Kilitlenme sayısını ise izleme iş parçacığı artırıyor, o atomic olmalı.
// metrics_report bütün sayaçları okuduğu için pthread_join'den sonra çağrılır;
// o anda sayaçları değiştiren kimse kalmamış olur.

int metrics_init(const Config *config)
{
    (void)config;
    return -1;
}

// ---------------- SAYAÇLAR ----------------

void metrics_record_produce(int thread_id)
{
    (void)thread_id;
}

void metrics_record_consume(int thread_id)
{
    (void)thread_id;
}

void metrics_record_wait(int thread_id, WaitType type, double ms)
{
    (void)thread_id;
    (void)type;
    (void)ms;
}

void metrics_record_deadlock(void)
{
}

// ---------------- RAPOR ----------------

void metrics_report(double elapsed_s)
{
    (void)elapsed_s;
}
