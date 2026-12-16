// Programın başlangıcı ve kapanışı.
// Kullanım: ./norace <yapılandırma dosyası> [--unsafe] [--log <dosya>]
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "buffer.h"
#include "common/context.h"
#include "common/utils.h"
#include "config.h"
#include "consumer.h"
#include "deadlock.h"
#include "lock.h"
#include "logger.h"
#include "metrics.h"
#include "producer.h"

// Komut satırından gelenler.
typedef struct {
    const char *config_path;
    const char *log_path;      // --log verilmediyse NULL
    bool        unsafe_mode;
} Options;

// Bütün iş parçacıkları bunları paylaşıyor. main'in içinde tanımlamadık çünkü
// büyükler, fonksiyonun yığınında (stack) boşuna yer kaplarlardı.
static SystemContext app;
static ThreadContext contexts[MAX_THREADS];
static pthread_t     threads[MAX_THREADS];

// ---------------- BAŞLATMA ----------------

static bool parse_options(int argc, char *argv[], Options *options)
{
    memset(options, 0, sizeof *options);

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--unsafe") == 0) {
            options->unsafe_mode = true;
        } else if (strcmp(argv[i], "--log") == 0 && i + 1 < argc) {
            options->log_path = argv[++i];
        } else if (argv[i][0] != '-' && options->config_path == NULL) {
            options->config_path = argv[i];
        } else {
            return false;
        }
    }
    return options->config_path != NULL;
}

static void destroy_buffers(int count)
{
    for (int i = 0; i < count; i++) {
        buffer_destroy(&app.buffers[i]);
    }
}

static bool create_buffers(void)
{
    for (int i = 0; i < app.config.buffer_count; i++) {
        if (buffer_init(&app.buffers[i], &app.config.buffers[i],
                        &app.config, &app.running) != 0) {
            log_event(LOG_ERROR, "main", "%s tamponu oluşturulamadı",
                      app.config.buffers[i].name);
            destroy_buffers(i);   // yalnızca buraya kadar oluşanları
            return false;
        }
    }
    return true;
}

// Başlatabildiği iş parçacığı sayısını döner.
static int start_threads(void)
{
    for (int i = 0; i < app.config.thread_count; i++) {
        bool producer = app.config.threads[i].type == THREAD_PRODUCER;

        contexts[i].thread_id = i;
        contexts[i].system = &app;
        if (pthread_create(&threads[i], NULL,
                           producer ? producer_run : consumer_run,
                           &contexts[i]) != 0) {
            log_event(LOG_ERROR, "main", "%s başlatılamadı",
                      app.config.threads[i].name);
            return i;
        }
    }
    return app.config.thread_count;
}

// ---------------- KAPANIŞ ----------------

// Önce "dur" diyoruz, sonra semaforda uyuyanları uyandırıyoruz. Ters sırada yapsaydık
// uyanan iş parçacığı running'i hâlâ true görüp çalışmaya devam edebilirdi.
static void stop_threads(int started)
{
    atomic_store(&app.running, false);
    for (int i = 0; i < app.config.buffer_count; i++) {
        buffer_wake_all(&app.buffers[i], app.config.thread_count);
    }
    for (int i = 0; i < started; i++) {
        pthread_join(threads[i], NULL);
    }
}

// Eklenen her öğe ya alınmış ya da hâlâ bir tamponda olmalı. Sayılar tutmuyorsa bir
// yarış durumu yüzünden öğe kaybolmuş ya da iki kez alınmış demektir.
static bool check_totals(void)
{
    long added = 0;
    long removed = 0;
    long remaining = 0;

    for (int i = 0; i < app.config.thread_count; i++) {
        added += contexts[i].added;
        removed += contexts[i].removed;
    }
    for (int i = 0; i < app.config.buffer_count; i++) {
        remaining += buffer_count(&app.buffers[i]);
    }

    bool consistent = added == removed + remaining;
    log_event(consistent ? LOG_INFO : LOG_ERROR, "main",
              "eklenen %ld = alınan %ld + tamponda kalan %ld: %s",
              added, removed, remaining, consistent ? "doğru" : "TUTMUYOR");
    return consistent;
}

// ---------------- ÇALIŞTIRMA ----------------

// Tamponlar hazırken çağrılır: iş parçacıklarını süre dolana kadar çalıştırır.
static bool run_system(void)
{
    bool monitoring = deadlock_monitor_start(&app.config) == 0;

    if (!monitoring) {
        // Kilitler bilerek ters sırada alınıyorsa izleme olmadan başlamıyoruz:
        // ilk kilitlenmede kurtaracak kimse olmaz, program sonsuza kadar asılı kalır.
        if (app.config.unsafe_mode) {
            log_event(LOG_ERROR, "main",
                      "kilitlenme izlemesi başlatılamadı, --unsafe çalıştırılamaz");
            return false;
        }
        log_event(LOG_ERROR, "main", "kilitlenme izlemesi başlatılamadı, onsuz devam");
    }

    double start = now_ms();
    int    started = start_threads();
    bool   all_started = started == app.config.thread_count;

    if (all_started) {
        log_event(LOG_INFO, "main", "%d iş parçacığı başladı, süre %d sn%s",
                  started, app.config.duration_s,
                  app.config.unsafe_mode ? ", --unsafe açık" : "");
        sleep_ms(app.config.duration_s * 1000);
    }
    double elapsed_s = (now_ms() - start) / 1000.0;

    log_event(LOG_INFO, "main", "iş parçacıkları durduruluyor");
    stop_threads(started);

    // İzlemeyi en son durduruyoruz. Daha önce durdursaydık ve o anda iki iş parçacığı
    // kilitlenmiş olsaydı onları kurtaracak kimse kalmaz, pthread_join hiç bitmezdi.
    if (monitoring) {
        deadlock_monitor_stop();
    }

    bool consistent = check_totals();
    metrics_report(elapsed_s);
    return all_started && consistent;
}

int main(int argc, char *argv[])
{
    Options options;
    bool    ok = false;

    if (!parse_options(argc, argv, &options)) {
        fprintf(stderr, "Kullanım: %s <yapılandırma dosyası> "
                        "[--unsafe] [--log <dosya>]\n", argv[0]);
        return EXIT_FAILURE;
    }
    if (config_load(options.config_path, &app.config) != 0) {
        fprintf(stderr, "%s okunamadı.\n", options.config_path);
        return EXIT_FAILURE;
    }
    app.config.unsafe_mode = options.unsafe_mode;
    atomic_init(&app.running, true);

    if (logger_init(options.log_path) != 0) {
        fprintf(stderr, "%s log dosyası açılamadı, klasörü var mı?\n",
                options.log_path);
        return EXIT_FAILURE;
    }
    // Ölçüm olmadan da sistem doğru çalışır, o yüzden burada durmuyoruz.
    if (metrics_init(&app.config) != 0) {
        log_event(LOG_ERROR, "main", "ölçümler başlatılamadı, onsuz devam");
    }

    if (lock_system_init(&app.config) != 0) {
        log_event(LOG_ERROR, "main", "kilit kayıtları hazırlanamadı");
    } else {
        if (create_buffers()) {
            ok = run_system();
            destroy_buffers(app.config.buffer_count);
        }
        lock_system_destroy();
    }

    logger_close();
    return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
