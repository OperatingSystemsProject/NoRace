// Üreticilerle tüketicilerin paylaştığı sınırlı tampon.
//
// İki semafor ve bir kilit kullanıyoruz:
//   empty: boş yer sayısı. Tampon doluysa üretici bunda bekler.
//   full:  dolu yer sayısı. Tampon boşsa tüketici bunda bekler.
//   lock:  aynı anda tek bir iş parçacığı diziye dokunabilsin diye.
//
// Önce semafor, sonra kilit beklenir. Ters yapsaydık, dolu tamponun kilidini tutan
// üretici yer açılmasını beklerken tüketici kilidi alamaz, ikisi de takılırdı.
#ifndef BUFFER_H
#define BUFFER_H

#include <semaphore.h>
#include <stdatomic.h>
#include <stdbool.h>

#include "common/types.h"
#include "lock.h"

typedef enum {
    BUFFER_OK,
    BUFFER_STOPPED,  // program kapanıyor, işlem yapılmadı
    BUFFER_ERROR
} BufferResult;

typedef struct {
    char         name[MAX_NAME];
    int         *items;     // capacity elemanlı dizi
    int          capacity;
    int          in;        // sıradaki öğenin ekleneceği yer
    int          out;       // sıradaki öğenin alınacağı yer
    int          count;     // içindeki öğe sayısı
    sem_t        empty;     // başlangıçta capacity
    sem_t        full;      // başlangıçta 0
    TrackedLock  lock;      // items, in, out ve count'u korur
    const Config *config;  // loglarda iş parçacığının adını yazabilmek için
    atomic_bool *running;  // SystemContext'teki running
} Buffer;

// Başarılıysa 0, hata varsa -1 döner.
int  buffer_init(Buffer *buffer, const BufferConfig *settings,
                 const Config *config, atomic_bool *running);
void buffer_destroy(Buffer *buffer);

// Tampon doluysa yer açılana kadar bekler, sonra öğeyi ekler.
BufferResult buffer_put(Buffer *buffer, int item, int thread_id);

// Tampon boşsa öğe gelene kadar bekler, sonra öğeyi çıkarıp item'a yazar.
BufferResult buffer_get(Buffer *buffer, int *item, int thread_id);

// Öğeyi bir tampondan diğerine taşırken iki kilidi İÇ İÇE alır. Yalnızca --unsafe
// modunda kullanıyoruz: A>C>B önce A'yı, B>C>A önce B'yi kilitlediği için ikisi
// birbirini bekler ve kilitlenme oluşur. lock_acquire LOCK_VICTIM dönerse ilk
// kilidi bırakıp baştan dener.
BufferResult buffer_transfer_nested(Buffer *source, Buffer *target,
                                    int *item, int thread_id);

// Dolu/boş kontrolü ve içindeki öğe sayısı. Kilidi kendileri almaz: ya kilit zaten
// bizdeyken ya da bütün iş parçacıkları bittikten sonra çağrılmalı. Yoksa biz okurken
// başkası değiştirebilir.
bool buffer_is_full(const Buffer *buffer);
bool buffer_is_empty(const Buffer *buffer);
int  buffer_count(const Buffer *buffer);

// Kapanışta semaforda bekleyenleri uyandırır, yoksa program hiç kapanmazdı.
// running false yapıldıktan SONRA çağrılmalı; uyanan ilk iş olarak ona bakıyor.
void buffer_wake_all(Buffer *buffer, int thread_count);

#endif
