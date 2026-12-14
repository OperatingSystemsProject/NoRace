#include "consumer.h"

#include <stddef.h>

// TODO: running true olduğu sürece
//   1. buffer_get ile giriş tamponundan al, BUFFER_STOPPED gelirse döngüden çık
//   2. LOG_CONSUME logunu yaz
//   3. sleep_ms(interval_ms) ile hesaplama yapıyormuş gibi bekle
//   4. output NO_BUFFER değilse buffer_put ile çıkış tamponuna ekle
//
// 3. adımda elimizde hiçbir kilit olmamalı. Kilidi tutarak uyusaydık diğer bütün
// iş parçacıkları da bizi beklerdi.
//
// unsafe_mode açıksa ve output varsa 1. ve 4. adımın yerine buffer_transfer_nested
// kullanılır.
void *consumer_run(void *arg)
{
    (void)arg;
    return NULL;
}
