#include "common/utils.h"

#include <errno.h>
#include <time.h>

double now_ms(void)
{
    struct timespec ts;

    // CLOCK_MONOTONIC, bilgisayarın saati değiştirilse bile geri gitmez.
    // Normal saati kullansaydık ölçtüğümüz süre eksi çıkabilirdi.
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1e6;
}

void sleep_ms(int ms)
{
    struct timespec kalan;

    if (ms <= 0) {
        return;
    }
    kalan.tv_sec = ms / 1000;
    kalan.tv_nsec = (long)(ms % 1000) * 1000000L;

    // Uyku bir sinyalle yarıda kesilebilir. O durumda nanosleep kalan süreyi
    // yazıyor, biz de o kadar daha uyuyoruz.
    while (nanosleep(&kalan, &kalan) == -1 && errno == EINTR) {
    }
}
