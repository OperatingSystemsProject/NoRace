// Kayıtlı kilit: mutex'e ek olarak kilidi kimin tuttuğunu ve kimin beklediğini yazar.
// deadlock.c bu kayıtlara bakarak kilitlenmeyi buluyor.
#include "lock.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "common/utils.h"
#include "logger.h"
#include "metrics.h"

// Kilidi beklerken kaç ms'de bir "kurban seçildim mi?" diye bakacağımız.
#define POLL_MS 50

// Bütün kilitlerin kaydı bu tabloda. Herkes aynı anda değiştirebildiği için kendi
// mutex'i var. Onu çok kısa tutuyoruz ve tutarken başka kilit beklemiyoruz, yoksa
// kilitlenmeyi arayan kod da kilitlenebilirdi.

static pthread_mutex_t registry_mutex = PTHREAD_MUTEX_INITIALIZER;

static const Config *registry_config = NULL;   // log için iş parçacığı adları

static int    lock_count = 0;
static char   lock_names[MAX_BUFFERS][MAX_NAME];
static int    owner[MAX_BUFFERS];              // kilidi tutan thread_id

static int    waiting_for[MAX_THREADS];        // beklenen kilidin id'si
static double waiting_since[MAX_THREADS];
static bool   victim[MAX_THREADS];             // kurban seçildi, henüz uyanmadı

static int    buffer_wait[MAX_THREADS];        // beklenen tamponun kilit id'si
static bool   buffer_wait_space[MAX_THREADS];
static double buffer_wait_since[MAX_THREADS];

static const char *thread_name(int thread_id)
{
    if (registry_config == NULL || thread_id < 0 ||
        thread_id >= registry_config->thread_count) {
        return "?";
    }
    return registry_config->threads[thread_id].name;
}

int lock_system_init(const Config *config)
{
    if (config == NULL || config->thread_count > MAX_THREADS) {
        return -1;
    }

    pthread_mutex_lock(&registry_mutex);
    registry_config = config;
    lock_count = 0;
    for (int i = 0; i < MAX_BUFFERS; i++) {
        owner[i] = NO_THREAD;
        lock_names[i][0] = '\0';
    }
    for (int i = 0; i < MAX_THREADS; i++) {
        waiting_for[i] = NO_LOCK;
        waiting_since[i] = 0.0;
        victim[i] = false;
        buffer_wait[i] = NO_LOCK;
        buffer_wait_space[i] = false;
        buffer_wait_since[i] = 0.0;
    }
    pthread_mutex_unlock(&registry_mutex);
    return 0;
}

void lock_system_destroy(void)
{
    pthread_mutex_lock(&registry_mutex);
    registry_config = NULL;
    lock_count = 0;
    pthread_mutex_unlock(&registry_mutex);
}

int lock_init(TrackedLock *lock, const char *name)
{
    pthread_mutex_lock(&registry_mutex);
    if (lock_count >= MAX_BUFFERS) {
        pthread_mutex_unlock(&registry_mutex);
        return -1;
    }
    // Kilitler oluşturuldukları sırayla numaralanıyor.
    lock->id = lock_count++;
    snprintf(lock->name, sizeof lock->name, "%s", name);
    snprintf(lock_names[lock->id], sizeof lock_names[lock->id], "%s", name);
    owner[lock->id] = NO_THREAD;
    pthread_mutex_unlock(&registry_mutex);

    if (pthread_mutex_init(&lock->mutex, NULL) != 0) {
        return -1;
    }
    return 0;
}

void lock_destroy(TrackedLock *lock)
{
    pthread_mutex_destroy(&lock->mutex);
}

// timedlock "şu kadar ms" değil "şu saate kadar" bekliyor, o saati hesaplar.
static void deadline_after(struct timespec *deadline, int ms)
{
    clock_gettime(CLOCK_REALTIME, deadline);
    deadline->tv_sec += ms / 1000;
    deadline->tv_nsec += (long)(ms % 1000) * 1000000L;
    if (deadline->tv_nsec >= 1000000000L) {
        deadline->tv_sec++;
        deadline->tv_nsec -= 1000000000L;
    }
}

// Kilit alındığında tabloyu günceller.
static void mark_acquired(TrackedLock *lock, int thread_id)
{
    pthread_mutex_lock(&registry_mutex);
    owner[lock->id] = thread_id;
    waiting_for[thread_id] = NO_LOCK;
    victim[thread_id] = false;   // tam o anda kurban seçildiysek artık önemi yok
    pthread_mutex_unlock(&registry_mutex);
}

LockResult lock_acquire(TrackedLock *lock, int thread_id)
{
    double start = now_ms();

    if (thread_id < 0 || thread_id >= MAX_THREADS) {
        return LOCK_ERROR;
    }

    // Önce beklemeden deniyoruz. Kilit boştaysa bekleme kaydı açmaya gerek yok.
    int rc = pthread_mutex_trylock(&lock->mutex);
    if (rc == 0) {
        mark_acquired(lock, thread_id);
        log_event(LOG_LOCK, thread_name(thread_id), "%s kilidini aldı", lock->name);
        metrics_record_wait(thread_id, WAIT_LOCK, now_ms() - start);
        return LOCK_OK;
    }
    if (rc != EBUSY) {
        return LOCK_ERROR;
    }

    // Kilit başkasında, beklediğimizi kaydediyoruz.
    pthread_mutex_lock(&registry_mutex);
    int holder = owner[lock->id];
    waiting_for[thread_id] = lock->id;
    waiting_since[thread_id] = start;
    victim[thread_id] = false;
    pthread_mutex_unlock(&registry_mutex);

    if (holder != NO_THREAD) {
        log_event(LOG_LOCK, thread_name(thread_id),
                  "%s kilidini istiyor, %s tutuyor, bekliyor",
                  lock->name, thread_name(holder));
    } else {
        log_event(LOG_LOCK, thread_name(thread_id),
                  "%s kilidini istiyor, bekliyor", lock->name);
    }

    for (;;) {
        struct timespec deadline;

        deadline_after(&deadline, POLL_MS);
        rc = pthread_mutex_timedlock(&lock->mutex, &deadline);
        if (rc == 0) {
            break;
        }
        if (rc != ETIMEDOUT && rc != EINTR) {
            pthread_mutex_lock(&registry_mutex);
            waiting_for[thread_id] = NO_LOCK;
            pthread_mutex_unlock(&registry_mutex);
            return LOCK_ERROR;
        }

        // Kilit daha bırakılmamış. Kurban seçildiysek beklemeyi bırakıyoruz, çağıran
        // elindeki diğer kilidi bırakacak.
        pthread_mutex_lock(&registry_mutex);
        bool chosen = victim[thread_id];
        if (chosen) {
            victim[thread_id] = false;
            waiting_for[thread_id] = NO_LOCK;
        }
        pthread_mutex_unlock(&registry_mutex);

        if (chosen) {
            log_event(LOG_DEADLOCK, thread_name(thread_id),
                      "kurban seçildi, %s kilidini beklemekten vazgeçiyor",
                      lock->name);
            metrics_record_wait(thread_id, WAIT_LOCK, now_ms() - start);
            return LOCK_VICTIM;
        }
    }

    mark_acquired(lock, thread_id);
    log_event(LOG_LOCK, thread_name(thread_id), "%s kilidini aldı (%.1f ms bekledi)",
              lock->name, now_ms() - start);
    metrics_record_wait(thread_id, WAIT_LOCK, now_ms() - start);
    return LOCK_OK;
}

void lock_release(TrackedLock *lock, int thread_id)
{
    pthread_mutex_lock(&registry_mutex);
    if (owner[lock->id] != thread_id) {
        int actual = owner[lock->id];
        pthread_mutex_unlock(&registry_mutex);
        // Bizde olmayan kilidi bırakmaya çalışıyoruz, bu bir hata.
        log_event(LOG_ERROR, thread_name(thread_id),
                  "%s kilidini bırakmak istedi ama kilit %s'de",
                  lock->name, actual == NO_THREAD ? "kimse" : thread_name(actual));
        return;
    }
    // Önce sahibi siliyoruz, sonra mutex'i bırakıyoruz. Ters yapsaydık kilidi hemen
    // alan iş parçacığının kaydını silebilirdik.
    owner[lock->id] = NO_THREAD;
    pthread_mutex_unlock(&registry_mutex);

    // Logu mutex'i bırakmadan yazıyoruz ki "bıraktı" satırı sonraki "aldı"dan önce çıksın.
    log_event(LOG_LOCK, thread_name(thread_id), "%s kilidini bıraktı", lock->name);
    pthread_mutex_unlock(&lock->mutex);
}

void lock_get_snapshot(LockSnapshot *snapshot)
{
    memset(snapshot, 0, sizeof *snapshot);

    // Hepsini tek seferde kopyalıyoruz ki yarısı eski yarısı yeni bilgi olmasın.
    pthread_mutex_lock(&registry_mutex);
    snapshot->lock_count = lock_count;
    for (int i = 0; i < lock_count; i++) {
        memcpy(snapshot->lock_name[i], lock_names[i], MAX_NAME);
        snapshot->owner[i] = owner[i];
    }
    snapshot->thread_count = registry_config != NULL ? registry_config->thread_count : 0;
    for (int i = 0; i < snapshot->thread_count; i++) {
        snapshot->waiting_for[i] = waiting_for[i];
        snapshot->waiting_since[i] = waiting_since[i];
        snapshot->victim_pending[i] = victim[i];
        snapshot->buffer_wait[i] = buffer_wait[i];
        snapshot->buffer_wait_space[i] = buffer_wait_space[i];
        snapshot->buffer_wait_since[i] = buffer_wait_since[i];
    }
    pthread_mutex_unlock(&registry_mutex);
}

void lock_set_victim(int thread_id)
{
    if (thread_id < 0 || thread_id >= MAX_THREADS) {
        return;
    }
    pthread_mutex_lock(&registry_mutex);
    // Bu arada kilidi aldıysa işaretlemiyoruz, yoksa sonraki beklemesi boşuna kesilirdi.
    if (waiting_for[thread_id] != NO_LOCK) {
        victim[thread_id] = true;
    }
    pthread_mutex_unlock(&registry_mutex);
}

void lock_note_buffer_wait(int thread_id, int lock_id, bool waiting_for_space)
{
    if (thread_id < 0 || thread_id >= MAX_THREADS) {
        return;
    }
    pthread_mutex_lock(&registry_mutex);
    buffer_wait[thread_id] = lock_id;
    buffer_wait_space[thread_id] = waiting_for_space;
    buffer_wait_since[thread_id] = now_ms();
    pthread_mutex_unlock(&registry_mutex);
}

void lock_clear_buffer_wait(int thread_id)
{
    if (thread_id < 0 || thread_id >= MAX_THREADS) {
        return;
    }
    pthread_mutex_lock(&registry_mutex);
    buffer_wait[thread_id] = NO_LOCK;
    pthread_mutex_unlock(&registry_mutex);
}
