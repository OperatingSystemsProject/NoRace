#include "buffer.h"

// TODO:
//   buffer_put:
//     1. sem_wait(empty), EINTR dönerse tekrarla
//     2. running false ise BUFFER_STOPPED dön
//     3. lock_acquire
//     4. items[in] = item, in = (in + 1) % capacity, count++
//     5. lock_release
//     6. sem_post(full), bekleyen bir tüketici varsa uyanır
//
//   buffer_get: aynısının tersi, önce full beklenir, sonda empty artırılır.
//
//   buffer_transfer_nested:
//     1. sem_wait(source->full), sem_wait(target->empty)
//     2. source kilidini al, kısa bir süre uyu, target kilidini al
//     3. LOCK_VICTIM dönerse source'u bırak ve 2. adıma dön
//     4. öğeyi taşı, iki kilidi de bırak
//     5. sem_post(source->empty), sem_post(target->full)
//
// 2. adımdaki uyku bilerek: diğer iş parçacığına kendi ilk kilidini alacak zamanı
// veriyor. Uyumasaydık kilitlenme çok seyrek oluşur, gözlemlemek zorlaşırdı.
//
// Semaforda geçen süre: metrics_record_wait(thread_id, WAIT_BUFFER, ms)

int buffer_init(Buffer *buffer, const char *name, int capacity,
                atomic_bool *running)
{
    (void)buffer;
    (void)name;
    (void)capacity;
    (void)running;
    return -1;
}

void buffer_destroy(Buffer *buffer)
{
    (void)buffer;
}

// ---------------- EKLEME VE ÇIKARMA ----------------

BufferResult buffer_put(Buffer *buffer, int item, int thread_id)
{
    (void)buffer;
    (void)item;
    (void)thread_id;
    return BUFFER_ERROR;
}

BufferResult buffer_get(Buffer *buffer, int *item, int thread_id)
{
    (void)buffer;
    (void)item;
    (void)thread_id;
    return BUFFER_ERROR;
}

BufferResult buffer_transfer_nested(Buffer *source, Buffer *target,
                                    int *item, int thread_id)
{
    (void)source;
    (void)target;
    (void)item;
    (void)thread_id;
    return BUFFER_ERROR;
}

// ---------------- DURUM KONTROLÜ ----------------

bool buffer_is_full(Buffer *buffer, int thread_id)
{
    (void)buffer;
    (void)thread_id;
    return false;
}

bool buffer_is_empty(Buffer *buffer, int thread_id)
{
    (void)buffer;
    (void)thread_id;
    return true;
}

int buffer_count(Buffer *buffer, int thread_id)
{
    (void)buffer;
    (void)thread_id;
    return 0;
}

// ---------------- KAPANIŞ ----------------

void buffer_wake_all(Buffer *buffer, int thread_count)
{
    (void)buffer;
    (void)thread_count;
}
