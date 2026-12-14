// Bütün dosyaların ortak kullandığı sabitler ve veri yapıları.
#ifndef TYPES_H
#define TYPES_H

#include <stdbool.h>

#define MAX_BUFFERS 8     // en fazla tampon sayısı (A, B, ...)
#define MAX_THREADS 64    // en fazla üretici + tüketici sayısı
#define MAX_NAME    16    // "P1", "C10", "A" gibi isimlerin uzunluğu
#define NO_BUFFER   (-1)  // iş parçacığının giriş ya da çıkış tamponu yok

typedef enum {
    THREAD_PRODUCER,    // P1>A: yalnızca üretir
    THREAD_CONSUMER     // A>C1: tüketir. B>C3>A: tükettiğini işleyip A'ya ekler
} ThreadType;

// Yapılandırma dosyasındaki bir tampon. Örneğin A[22].
typedef struct {
    char name[MAX_NAME];
    int  capacity;
} BufferConfig;

// Yapılandırma dosyasındaki bir iş parçacığı.
// Dosyada iki ayrı satırda yazıyor (B>C3>A ve C3:2), burada tek yerde topluyoruz.
typedef struct {
    char       name[MAX_NAME];
    ThreadType type;
    int        input;        // tükettiği tamponun indisi, üreticide NO_BUFFER
    int        output;       // ürettiği tamponun indisi, yoksa NO_BUFFER
    int        interval_ms;  // üretme aralığı ya da tüketme süresi
} ThreadConfig;

// Yapılandırma dosyasının tamamı.
// threads dizisindeki indis aynı zamanda iş parçacığının kimliği (thread_id).
// Programın her yerinde isim yerine bu numarayı dolaştırıyoruz.
typedef struct {
    BufferConfig buffers[MAX_BUFFERS];
    int          buffer_count;
    ThreadConfig threads[MAX_THREADS];
    int          thread_count;
    int          duration_s;   // t:20 ise 20 saniye

    // Kilitlerin zıt sırada alındığı, bilerek kilitlenen mod. Dosyadan değil
    // komut satırındaki --unsafe seçeneğinden gelir.
    bool         unsafe_mode;
} Config;

#endif
