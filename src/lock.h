// Normal bir mutex'ten farkı: kilidi kimin tuttuğunu ve kimin beklediğini kaydeder.
//
// Kilitlenmeyi bulabilmek için "kim kimi bekliyor" sorusunun cevabı gerekiyor, ama
// pthread_mutex_t bunu söylemiyor. Bu yüzden tamponlar pthread_mutex_lock'u doğrudan
// çağırmıyor, buradaki fonksiyonları kullanıyor. deadlock.c de bu kayıtlara bakıyor.
#ifndef LOCK_H
#define LOCK_H

#include <pthread.h>
#include <stdbool.h>

#include "common/types.h"

#define NO_THREAD (-1)  // kilit boşta
#define NO_LOCK   (-1)  // iş parçacığı kilit beklemiyor

typedef enum {
    LOCK_OK,      // kilit alındı

    // Kilitlenmeyi çözmek için bu iş parçacığı seçildi, kilit ALINMADI.
    // Çağıran, elindeki diğer kilidi bırakıp baştan denemeli.
    LOCK_VICTIM,

    LOCK_ERROR
} LockResult;

typedef struct {
    pthread_mutex_t mutex;
    char            name[MAX_NAME];  // koruduğu tamponun adı
    int             id;              // kayıt tablosundaki sırası
} TrackedLock;

// Kayıt tablosunun belli bir andaki kopyası. Tablo sürekli değiştiği için deadlock.c
// doğrudan ona değil bu kopyaya bakar; yoksa yarısı eski yarısı yeni bilgi görebilirdi.
typedef struct {
    int    lock_count;
    char   lock_name[MAX_BUFFERS][MAX_NAME];
    int    owner[MAX_BUFFERS];          // kilidi tutan thread_id, boştaysa NO_THREAD
    int    thread_count;
    int    waiting_for[MAX_THREADS];    // beklediği kilidin id'si, yoksa NO_LOCK
    double waiting_since[MAX_THREADS];  // beklemeye başladığı an (now_ms)

    // Kurban seçilmiş ama henüz uyanmamış olanlar. Aynı kilitlenmeyi iki kez
    // saymamak için.
    bool   victim_pending[MAX_THREADS];

    // Tamponda bekleyenler (doluysa yer, boşsa öğe). Deney 5 için gerekiyor.
    int    buffer_wait[MAX_THREADS];        // beklediği tamponun kilit id'si, yoksa NO_LOCK
    bool   buffer_wait_space[MAX_THREADS];  // true: yer bekliyor, false: öğe bekliyor
    double buffer_wait_since[MAX_THREADS];
} LockSnapshot;

// Kayıt tablosunu hazırlar. Kilitleri oluşturmadan önce bir kez çağrılır.
// İş parçacığı adlarını config'ten okuduğu için config program boyunca durmalı.
int  lock_system_init(const Config *config);
void lock_system_destroy(void);

int  lock_init(TrackedLock *lock, const char *name);
void lock_destroy(TrackedLock *lock);

// Kilidi alana ya da kurban seçilene kadar bekler. Olanları loglar ve ne kadar
// beklediğini ölçümlere ekler.
LockResult lock_acquire(TrackedLock *lock, int thread_id);
void       lock_release(TrackedLock *lock, int thread_id);

// ---------------- KİLİTLENME TESPİTİ İÇİN ----------------

void lock_get_snapshot(LockSnapshot *snapshot);

// Bu iş parçacığını kurban seçer: beklediği lock_acquire, LOCK_VICTIM ile döner.
void lock_set_victim(int thread_id);

// buffer.c, tamponda beklemeye başlarken ve bitince çağırır. Sadece kayıt tutar.
// waiting_for_space: tampon dolu olduğu için yer bekleniyorsa true.
void lock_note_buffer_wait(int thread_id, int lock_id, bool waiting_for_space);
void lock_clear_buffer_wait(int thread_id);

#endif
