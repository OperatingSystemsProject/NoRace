#include "buffer.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>

#include "common/utils.h"
#include "logger.h"
#include "metrics.h"

// buffer_transfer_nested'in beklemeleri, neden gerektikleri orada anlatılıyor.
#define NESTED_PAUSE_MS 10
#define VICTIM_PAUSE_MS 5

int buffer_init(Buffer *buffer, const BufferConfig *settings,
                const Config *config, atomic_bool *running)
{
    snprintf(buffer->name, sizeof buffer->name, "%s", settings->name);
    buffer->capacity = settings->capacity;
    buffer->in = 0;
    buffer->out = 0;
    buffer->count = 0;
    buffer->config = config;
    buffer->running = running;

    buffer->items = malloc((size_t)settings->capacity * sizeof *buffer->items);
    if (buffer->items == NULL) {
        return -1;
    }

    // Başlangıçta bütün yerler boş: empty = capacity, full = 0.
    if (sem_init(&buffer->empty, 0, (unsigned int)settings->capacity) != 0) {
        free(buffer->items);
        return -1;
    }
    if (sem_init(&buffer->full, 0, 0) != 0) {
        sem_destroy(&buffer->empty);
        free(buffer->items);
        return -1;
    }
    if (lock_init(&buffer->lock, settings->name) != 0) {
        sem_destroy(&buffer->full);
        sem_destroy(&buffer->empty);
        free(buffer->items);
        return -1;
    }
    return 0;
}

void buffer_destroy(Buffer *buffer)
{
    lock_destroy(&buffer->lock);
    sem_destroy(&buffer->full);
    sem_destroy(&buffer->empty);
    free(buffer->items);
    buffer->items = NULL;
}

// ---------------- DURUM KONTROLÜ ----------------

bool buffer_is_full(const Buffer *buffer)
{
    return buffer->count == buffer->capacity;
}

bool buffer_is_empty(const Buffer *buffer)
{
    return buffer->count == 0;
}

int buffer_count(const Buffer *buffer)
{
    return buffer->count;
}

// ---------------- YARDIMCI FONKSİYONLAR ----------------

static const char *thread_name(const Buffer *buffer, int thread_id)
{
    return buffer->config->threads[thread_id].name;
}

// Semaforda sıra gelene kadar bekler ve beklediği süreyi ölçümlere ekler.
// state, beklemek gerekirse loga yazılacak neden: "dolu" ya da "boş".
static BufferResult wait_turn(Buffer *buffer, sem_t *semaphore,
                              const char *state, int thread_id)
{
    double start = now_ms();

    // Önce beklemeden deniyoruz. Olmazsa tampon gerçekten dolu (ya da boş) demektir;
    // loga yalnızca o zaman yazıyoruz.
    if (sem_trywait(semaphore) != 0) {
        log_event(LOG_LOCK, thread_name(buffer, thread_id),
                  "%s tamponu %s, bekliyor", buffer->name, state);

        // sem_wait bir sinyalle yarıda kesilirse EINTR döner, o durumda tekrar bekliyoruz.
        while (sem_wait(semaphore) != 0) {
            if (errno != EINTR) {
                return BUFFER_ERROR;
            }
        }
    }
    metrics_record_wait(thread_id, WAIT_BUFFER, now_ms() - start);

    // Kapanışta bizi buffer_wake_all uyandırmış olabilir. O zaman tamponda gerçekten
    // yer (ya da öğe) olduğu kesin değil, hiçbir şeye dokunmadan çıkıyoruz.
    if (!atomic_load(buffer->running)) {
        return BUFFER_STOPPED;
    }
    return BUFFER_OK;
}

// Elimizde başka kilit yokken kullanıyoruz. Bırakacak bir şeyimiz olmadığı için
// kurban seçilirsek yapılacak tek şey yeniden denemek.
static LockResult acquire_single(TrackedLock *lock, int thread_id)
{
    LockResult result;

    do {
        result = lock_acquire(lock, thread_id);
    } while (result == LOCK_VICTIM);
    return result;
}

// Öğeyi dizinin sıradaki yerine yazar. Kilit bizdeyken çağrılır.
// Sona gelince % sayesinde başa dönüyoruz, dizi bir daire gibi kullanılıyor.
static void insert_item(Buffer *buffer, int item, int thread_id)
{
    buffer->items[buffer->in] = item;
    buffer->in = (buffer->in + 1) % buffer->capacity;
    buffer->count++;

    // Logu kilit bizdeyken yazıyoruz. Bıraktıktan sonra yazsaydık tüketici öğeyi
    // hemen alıp logunu bizden önce yazabilir, öğe üretilmeden tüketilmiş görünürdü.
    log_event(LOG_PRODUCE, thread_name(buffer, thread_id),
              "%d üretti, %s tamponuna ekledi (%d/%d)",
              item, buffer->name, buffer->count, buffer->capacity);
    metrics_record_produce(thread_id);
}

// En eski öğeyi çıkarır. Kilit bizdeyken çağrılır.
static int remove_item(Buffer *buffer, int thread_id)
{
    int item = buffer->items[buffer->out];

    buffer->out = (buffer->out + 1) % buffer->capacity;
    buffer->count--;

    log_event(LOG_CONSUME, thread_name(buffer, thread_id),
              "%d tüketti, %s tamponundan aldı (%d/%d)",
              item, buffer->name, buffer->count, buffer->capacity);
    metrics_record_consume(thread_id);
    return item;
}

// ---------------- EKLEME VE ÇIKARMA ----------------

BufferResult buffer_put(Buffer *buffer, int item, int thread_id)
{
    BufferResult result = wait_turn(buffer, &buffer->empty, "dolu", thread_id);

    if (result != BUFFER_OK) {
        return result;
    }
    if (acquire_single(&buffer->lock, thread_id) != LOCK_OK) {
        sem_post(&buffer->empty);   // kullanmadığımız yeri geri veriyoruz
        return BUFFER_ERROR;
    }

    // ---- kritik bölge başı ----
    // Semafor yer olduğunu söylediği için burada tampon dolu olamaz. Yine de bakıyoruz:
    // doluysa senkronizasyonda hata var demektir, öğelerin üstüne yazmaktansa duralım.
    if (buffer_is_full(buffer)) {
        result = BUFFER_ERROR;
    } else {
        insert_item(buffer, item, thread_id);
    }
    // ---- kritik bölge sonu ----

    lock_release(&buffer->lock, thread_id);
    if (result == BUFFER_OK) {
        sem_post(&buffer->full);    // bekleyen bir tüketici varsa uyanır
    }
    return result;
}

BufferResult buffer_get(Buffer *buffer, int *item, int thread_id)
{
    BufferResult result = wait_turn(buffer, &buffer->full, "boş", thread_id);

    if (result != BUFFER_OK) {
        return result;
    }
    if (acquire_single(&buffer->lock, thread_id) != LOCK_OK) {
        sem_post(&buffer->full);
        return BUFFER_ERROR;
    }

    // ---- kritik bölge başı ----
    if (buffer_is_empty(buffer)) {
        result = BUFFER_ERROR;
    } else {
        *item = remove_item(buffer, thread_id);
    }
    // ---- kritik bölge sonu ----

    lock_release(&buffer->lock, thread_id);
    if (result == BUFFER_OK) {
        sem_post(&buffer->empty);   // bekleyen bir üretici varsa uyanır
    }
    return result;
}

BufferResult buffer_transfer_nested(Buffer *source, Buffer *target,
                                    int *item, int thread_id)
{
    BufferResult result;

    // Kaynakta öğe, hedefte yer olduğundan emin olmadan hiçbir kilidi almıyoruz.
    result = wait_turn(source, &source->full, "boş", thread_id);
    if (result != BUFFER_OK) {
        return result;
    }
    result = wait_turn(target, &target->empty, "dolu", thread_id);
    if (result != BUFFER_OK) {
        return result;
    }

    for (;;) {
        if (acquire_single(&source->lock, thread_id) != LOCK_OK) {
            return BUFFER_ERROR;
        }

        // İlk kilit elimizdeyken biraz uyuyoruz. Bu sırada ters yöne taşıyan bir
        // tüketici de kendi ilk kilidini alıyor ve kilitlenme oluşuyor. 2 ms ile
        // denediğimizde kilitlenme neredeyse hiç oluşmuyordu, 10 ms yeterli geldi.
        sleep_ms(NESTED_PAUSE_MS);

        LockResult second = lock_acquire(&target->lock, thread_id);
        if (second == LOCK_OK) {
            break;
        }
        lock_release(&source->lock, thread_id);
        if (second == LOCK_ERROR) {
            return BUFFER_ERROR;
        }

        // Kurban seçildik ve ilk kilidi bıraktık. Hemen geri almaya çalışsaydık, onu
        // bekleyen iş parçacığından önce davranıp aynı kilitlenmeyi yine kurardık.
        sleep_ms(VICTIM_PAUSE_MS);
    }

    *item = remove_item(source, thread_id);
    insert_item(target, *item, thread_id);

    lock_release(&target->lock, thread_id);
    lock_release(&source->lock, thread_id);
    sem_post(&source->empty);
    sem_post(&target->full);
    return BUFFER_OK;
}

// ---------------- KAPANIŞ ----------------

void buffer_wake_all(Buffer *buffer, int thread_count)
{
    // Kimin hangi semaforda beklediğini bilmiyoruz. İkisini de iş parçacığı sayısı
    // kadar artırırsak bekleyen herkes mutlaka uyanır.
    for (int i = 0; i < thread_count; i++) {
        sem_post(&buffer->empty);
        sem_post(&buffer->full);
    }
}
