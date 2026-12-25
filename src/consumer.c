#include "consumer.h"

#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>

#include "buffer.h"
#include "common/context.h"
#include "common/utils.h"
#include "logger.h"

// Öğeyi alır, işler, çıkış tamponu varsa oraya ekler.
static BufferResult consume_one(ThreadContext *context,
                                const ThreadConfig *settings)
{
    SystemContext *system = context->system;
    int            item;

    BufferResult result = buffer_get(&system->buffers[settings->input], &item,
                                     context->thread_id);
    if (result != BUFFER_OK) {
        return result;
    }
    context->removed++;

    // Hesaplama yapıyormuş gibi bekliyoruz. Bu sırada elimizde hiçbir kilit yok;
    // kilidi tutarak uyusaydık diğer bütün iş parçacıkları da bizi beklerdi.
    sleep_ms(settings->interval_ms);

    if (settings->output == NO_BUFFER) {
        return BUFFER_OK;
    }
    result = buffer_put(&system->buffers[settings->output], item,
                        context->thread_id);
    if (result == BUFFER_OK) {
        context->added++;
    }
    return result;
}

// Aynı işin --unsafe hali: alma ve ekleme iki kilit birden tutularak yapılır.
static BufferResult consume_one_nested(ThreadContext *context,
                                       const ThreadConfig *settings)
{
    SystemContext *system = context->system;
    int            item;

    BufferResult result = buffer_transfer_nested(&system->buffers[settings->input],
                                                 &system->buffers[settings->output],
                                                 &item, context->thread_id);
    if (result != BUFFER_OK) {
        return result;
    }
    context->removed++;
    context->added++;
    sleep_ms(settings->interval_ms);
    return BUFFER_OK;
}

void *consumer_run(void *arg)
{
    ThreadContext      *context  = arg;
    SystemContext      *system   = context->system;
    const ThreadConfig *settings = &system->config.threads[context->thread_id];

    // Yalnızca iki farklı tamponla çalışan tüketiciler iki kilit isteyebilir. Aynı
    // tampondan alıp ona ekleyen, iç içe kilit isteseydi kendi tuttuğu kilidi beklerdi.
    bool nested = system->config.unsafe_mode && settings->output != NO_BUFFER &&
                  settings->output != settings->input;

    while (atomic_load(&system->running)) {
        BufferResult result = nested ? consume_one_nested(context, settings)
                                     : consume_one(context, settings);
        if (result != BUFFER_OK) {
            // BUFFER_STOPPED hata değil, süre dolmuş demek.
            if (result == BUFFER_ERROR) {
                log_event(LOG_ERROR, settings->name, "tampon işlemi başarısız oldu");
            }
            break;
        }
    }
    return NULL;
}
