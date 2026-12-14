#include "deadlock.h"

// TODO, deadlock_check:
//   1. lock_get_snapshot ile kayıtların kopyasını al
//   2. Ti bir kilit bekliyorsa ve o kilidi Tj tutuyorsa Ti -> Tj kenarı çiz
//   3. DFS ile döngü ara, bulunca "C3 -> C4 -> C3" biçiminde logla
//   4. metrics_record_deadlock çağır, döngüden birine lock_set_victim yap
//   5. uzun süredir bekleyenleri ve çok bekleyeni olan kilitleri logla
//
// Kurban hemen uyanmıyor. O arada ikinci bir kontrol yapılırsa aynı döngü yine
// görünür; aynı kilitlenmeyi iki kez saymamaya dikkat.

int deadlock_monitor_start(const Config *config)
{
    (void)config;
    return -1;
}

void deadlock_monitor_stop(void)
{
}

int deadlock_check(void)
{
    return 0;
}
