#include "lock.h"

#include <string.h>

// TODO:
//   - Kayıt tablosunu (owner, waiting_for, waiting_since, victim) static tut ve
//     ayrı bir pthread_mutex_t ile koru.
//   - lock_acquire:
//       1. "X kilidini istiyor" logunu yaz, waiting_for ve waiting_since'i doldur
//       2. pthread_mutex_timedlock ile kısa aralıklarla (örneğin 50 ms) dene
//       3. alınca waiting_for = NO_LOCK, owner = thread_id yap, "aldı" logunu yaz
//       4. metrics_record_wait(thread_id, WAIT_LOCK, ms)
//   - lock_release: önce owner = NO_THREAD, sonra pthread_mutex_unlock.
//
// Neden düz pthread_mutex_lock değil: o, kilidi alana kadar hiç dönmez. Kilitlenme
// olduğunda iş parçacığını uyandırıp "kurban seçildin" diyemezdik.
//
// lock_release'te sıra önemli: önce mutex'i bıraksaydık, kilidi hemen alan başka bir
// iş parçacığının yazdığı owner bilgisini silebilirdik.

int lock_system_init(const Config *config)
{
    (void)config;
    return -1;
}

void lock_system_destroy(void)
{
}

int lock_init(TrackedLock *lock, const char *name)
{
    (void)lock;
    (void)name;
    return -1;
}

void lock_destroy(TrackedLock *lock)
{
    (void)lock;
}

LockResult lock_acquire(TrackedLock *lock, int thread_id)
{
    (void)lock;
    (void)thread_id;
    return LOCK_ERROR;
}

void lock_release(TrackedLock *lock, int thread_id)
{
    (void)lock;
    (void)thread_id;
}

// ---------------- KİLİTLENME TESPİTİ İÇİN ----------------

void lock_get_snapshot(LockSnapshot *snapshot)
{
    memset(snapshot, 0, sizeof *snapshot);
}

void lock_set_victim(int thread_id)
{
    (void)thread_id;
}
