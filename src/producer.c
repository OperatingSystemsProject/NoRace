#include "producer.h"

#include <stdatomic.h>
#include <stddef.h>

#include "buffer.h"
#include "common/context.h"
#include "common/utils.h"
#include "logger.h"

// Üretilen sayılar 100001, 100002... diye gidiyor. Baştaki kısım üreticinin sırası,
// böylece logda bir öğenin kimden çıktığı ve nereye gittiği takip edilebiliyor.
#define ITEM_BASE 100000

void *producer_run(void *arg)
{
    ThreadContext      *context  = arg;
    SystemContext      *system   = context->system;
    const ThreadConfig *settings = &system->config.threads[context->thread_id];
    Buffer             *output   = &system->buffers[settings->output];
    int                 item     = (context->thread_id + 1) * ITEM_BASE;

    while (atomic_load(&system->running)) {
        item++;

        BufferResult result = buffer_put(output, item, context->thread_id);
        if (result != BUFFER_OK) {
            // BUFFER_STOPPED hata değil, süre dolmuş demek.
            if (result == BUFFER_ERROR) {
                log_event(LOG_ERROR, settings->name, "%s tamponuna eklenemedi",
                          output->name);
            }
            break;
        }
        context->added++;
        sleep_ms(settings->interval_ms);
    }
    return NULL;
}
