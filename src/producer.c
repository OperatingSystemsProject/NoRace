#include "producer.h"

#include <stddef.h>

// TODO: running true olduğu sürece
//   1. sıradaki tamsayıyı üret
//   2. buffer_put ile çıkış tamponuna ekle, BUFFER_STOPPED gelirse döngüden çık
//   3. LOG_PRODUCE logunu yaz
//   4. sleep_ms(interval_ms)
void *producer_run(void *arg)
{
    (void)arg;
    return NULL;
}
