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
    atomic_bool *running;   // SystemContext'teki running
} Buffer;

// Başarılıysa 0, hata varsa -1 döner.
int  buffer_init(Buffer *buffer, const char *name, int capacity,
                 atomic_bool *running);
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

// Kilidi alıp o anki durumu okurlar. Cevap geldiğinde durum değişmiş olabilir;
// "boşsa ekle" gibi kararları bunlarla değil buffer_put ve buffer_get ile veriyoruz.
bool buffer_is_full(Buffer *buffer, int thread_id);
bool buffer_is_empty(Buffer *buffer, int thread_id);
int  buffer_count(Buffer *buffer, int thread_id);

// Kapanışta semaforda bekleyenleri uyandırır, yoksa program hiç kapanmazdı.
// running false yapıldıktan SONRA çağrılmalı; uyanan ilk iş olarak ona bakıyor.
void buffer_wake_all(Buffer *buffer, int thread_count);

#endif
