#include "logger.h"

// TODO:
//   - Dosyayı ve bir pthread_mutex_t'yi static değişken olarak tut.
//   - log_event: mutex'i al, "[zaman] [tür] iş parçacığı: mesaj" yaz, bırak.
//     Zaman için now_ms, format için va_list ve vfprintf kullan.
//
// Buradaki mutex TrackedLock OLMAMALI: lock.c de log yazıyor, TrackedLock
// kullansaydık ikisi birbirini sonsuza kadar çağırırdı.

int logger_init(const char *path)
{
    (void)path;
    return -1;
}

void log_event(LogType type, const char *thread_name, const char *format, ...)
{
    (void)type;
    (void)thread_name;
    (void)format;
}

void logger_close(void)
{
}
