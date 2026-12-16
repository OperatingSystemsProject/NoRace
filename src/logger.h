// Programda olan biteni ekrana ve istenirse dosyaya yazar.
// Aynı anda birden çok iş parçacığı çağırabilir, satırlar birbirine karışmaz.
#ifndef LOGGER_H
#define LOGGER_H

typedef enum {
    LOG_INFO,      // başlangıç, bitiş gibi genel bilgiler
    LOG_PRODUCE,   // üretici öğe üretti
    LOG_CONSUME,   // tüketici öğe tüketti
    LOG_LOCK,      // kilit istendi, alındı ya da bırakıldı
    LOG_DEADLOCK,  // kilitlenme bulundu ya da çözüldü
    LOG_ERROR
} LogType;

// path NULL ise her şeyi ekrana yazar. Dosya verilirse ayrıntılar dosyaya gider, ekranda
// yalnızca genel bilgiler, kilitlenmeler ve hatalar görünür; saniyede binlerce satır
// ekrana basmak programı yavaşlatıp ölçümleri bozardı.
// Başarılıysa 0, dosya açılamazsa -1 döner.
int logger_init(const char *path);

// Tek satır yazar, kullanımı printf gibi:
//   log_event(LOG_LOCK, "P1", "%s kilidini aldı", "A");
// Alttaki attribute sayesinde derleyici, format ile değişkenler uyuşmazsa uyarı verir.
void log_event(LogType type, const char *thread_name, const char *format, ...)
    __attribute__((format(printf, 3, 4)));

// Dosyaya henüz yazılmamış satırları yazar ve dosyayı kapatır.
void logger_close(void);

#endif
