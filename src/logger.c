#include "logger.h"

#include <pthread.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>

#include "common/utils.h"

#define MAX_MESSAGE 256

// Aynı anda iki iş parçacığı yazarsa satırlar birbirine girer, bunu önlüyor.
// Burada TrackedLock kullanamayız: lock.c de log yazıyor, ikisi birbirini
// sonsuza kadar çağırırdı.
static pthread_mutex_t log_mutex = PTHREAD_MUTEX_INITIALIZER;

static FILE  *log_file = NULL;
static double start_ms = 0.0;   // satırlardaki zaman programın başından itibaren sayılır

// Türkçe harfler birden çok bayt tuttuğu için printf'in %-8s gibi hizalaması kayıyor.
// O yüzden boşlukları elle koyduk.
static const char *type_name(LogType type)
{
    switch (type) {
    case LOG_INFO:     return "BİLGİ   ";
    case LOG_PRODUCE:  return "ÜRETİM  ";
    case LOG_CONSUME:  return "TÜKETİM ";
    case LOG_LOCK:     return "KİLİT   ";
    case LOG_DEADLOCK: return "DEADLOCK";
    case LOG_ERROR:    return "HATA    ";
    }
    return "?       ";
}

int logger_init(const char *path)
{
    start_ms = now_ms();
    if (path == NULL) {
        return 0;
    }
    log_file = fopen(path, "w");
    return log_file == NULL ? -1 : 0;
}

void log_event(LogType type, const char *thread_name, const char *format, ...)
{
    char    message[MAX_MESSAGE];
    va_list args;
    bool    important = type == LOG_INFO || type == LOG_DEADLOCK || type == LOG_ERROR;

    // Mesajı mutex'i almadan hazırlıyoruz ki diğerleri boşuna beklemesin.
    va_start(args, format);
    vsnprintf(message, sizeof message, format, args);
    va_end(args);

    pthread_mutex_lock(&log_mutex);

    // Zamanı mutex'i aldıktan sonra ölçüyoruz. Önce ölçseydik mutex'i beklerken
    // sıramız değişebilir, satırların zamanı geriye gidebilirdi.
    double seconds = (now_ms() - start_ms) / 1000.0;

    if (log_file != NULL) {
        fprintf(log_file, "[%8.3f] [%s] %s: %s\n",
                seconds, type_name(type), thread_name, message);
        // Program çökerse son önemli satırlar dosyada kalsın.
        if (important) {
            fflush(log_file);
        }
    }
    if (log_file == NULL || important) {
        printf("[%8.3f] [%s] %s: %s\n",
               seconds, type_name(type), thread_name, message);
    }

    pthread_mutex_unlock(&log_mutex);
}

void logger_close(void)
{
    pthread_mutex_lock(&log_mutex);
    if (log_file != NULL) {
        fclose(log_file);
        log_file = NULL;
    }
    fflush(stdout);
    pthread_mutex_unlock(&log_mutex);
}
