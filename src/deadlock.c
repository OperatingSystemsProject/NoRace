// Kilitlenmeyi bulur ve çözer.
//
// Düzenli aralıklarla "kim kimi bekliyor" grafiği çıkarıyoruz: Ti'nin beklediği kilidi
// Tj tutuyorsa Ti -> Tj. Grafikte döngü varsa kilitlenme var demektir. Döngüdekilerden
// biri kurban seçilir, elindeki kilidi bırakır ve işini baştan dener.
//
// Bunun yanında uzun süredir bekleyenlere, aynı kaynağı bekleyen kalabalıklara ve
// tamponlar yüzünden oluşan kilitlenmelere (Deney 5) de bakıyoruz.
#include "deadlock.h"

#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "common/utils.h"
#include "lock.h"
#include "logger.h"
#include "metrics.h"

#define MONITOR_NAME       "izleyici"

// Kaç ms'de bir kontrol yapılacağı. Kısa olursa kilitlenme daha çabuk çözülür ama
// izleyici daha sık uyanır.
#define CHECK_INTERVAL_MS  100

// Bundan uzun bekleyen iş parçacığını "bloke" sayıyoruz.
#define BLOCKED_MS         1000

// Çekişme logunu aynı kaynak için en fazla bu aralıkla yazıyoruz, yoksa log dolar.
#define CONTENTION_LOG_MS  1000

// DFS'te düğümlerin renkleri.
typedef enum {
    WHITE,   // henüz ziyaret edilmedi
    GRAY,    // şu anki DFS yolunun üzerinde
    BLACK    // bitti, buradan başlayan döngü yok
} Color;

// Bunlara yalnızca izleme iş parçacığı dokunuyor, stop() da join'den sonra okuyor.
// O yüzden mutex gerekmiyor. Sadece monitor_running iki iş parçacığı arasında
// paylaşıldığı için atomic.
static const Config *monitor_config = NULL;
static pthread_t     monitor_thread;
static atomic_bool   monitor_running;

static long total_checks       = 0;  // yapılan kontrol sayısı
static long lock_deadlocks     = 0;  // bulunan kilit döngüsü (kilitlenme) sayısı
static long buffer_deadlocks   = 0;  // bulunan tampon kaynaklı kilitlenme sayısı
static long blocked_reports    = 0;  // "uzun süre bloke" uyarısı sayısı
static long contention_checks[MAX_BUFFERS];      // kilitte çekişme görülen kontrol
static int  max_lock_waiters[MAX_BUFFERS];       // aynı anda en çok bekleyen
static long buffer_contention_checks[MAX_BUFFERS];
static int  max_buffer_waiters[MAX_BUFFERS];
static double last_contention_log[MAX_BUFFERS];

// Aynı beklemeyi iki kez loglamamak için, logladığımız beklemenin başlangıç zamanı.
static double reported_lock_wait[MAX_THREADS];
static double reported_buffer_wait[MAX_THREADS];

// Son kontrolde tampon kilitlenmesinde görülenler, aynısını tekrar saymamak için.
static bool last_buffer_deadlock[MAX_THREADS];

static const char *thread_name(int thread_id)
{
    return monitor_config->threads[thread_id].name;
}

// Kilidin adından tamponun config'teki sırasını bulur, yoksa NO_BUFFER.
static int buffer_index_of(const LockSnapshot *snap, int lock_id)
{
    for (int i = 0; i < monitor_config->buffer_count; i++) {
        if (strcmp(monitor_config->buffers[i].name, snap->lock_name[lock_id]) == 0) {
            return i;
        }
    }
    return NO_BUFFER;
}

// next[t]: t'nin beklediği iş parçacığı, kimseyi beklemiyorsa NO_THREAD.
// Bir iş parçacığı aynı anda tek kilit bekleyebildiği için her düğümden en fazla
// bir kenar çıkıyor.
static void build_wait_for_graph(const LockSnapshot *snap, int next[])
{
    for (int t = 0; t < snap->thread_count; t++) {
        next[t] = NO_THREAD;
        int lock_id = snap->waiting_for[t];
        if (lock_id != NO_LOCK && lock_id < snap->lock_count) {
            int holder = snap->owner[lock_id];
            if (holder != NO_THREAD && holder != t) {
                next[t] = holder;
            }
        }
    }
}

// En kısa süredir bekleyeni kurban seçiyoruz, böylece en az emek boşa gidiyor.
static int choose_victim(const LockSnapshot *snap, const int cycle[], int length)
{
    int victim = cycle[0];

    for (int i = 1; i < length; i++) {
        if (snap->waiting_since[cycle[i]] > snap->waiting_since[victim]) {
            victim = cycle[i];
        }
    }
    return victim;
}

// Bulunan döngüyü loglar, sayar ve bir kurban seçer.
static void handle_cycle(const LockSnapshot *snap, const int cycle[], int length)
{
    char path[256] = "";

    // Kurban zaten seçilmiş ama henüz uyanmamışsa bu aynı kilitlenme, tekrar saymıyoruz.
    for (int i = 0; i < length; i++) {
        if (snap->victim_pending[cycle[i]]) {
            return;
        }
    }

    // "C3 -> C4 -> C3" şeklinde yazıyoruz.
    for (int i = 0; i < length; i++) {
        strncat(path, thread_name(cycle[i]), sizeof path - strlen(path) - 1);
        strncat(path, " -> ", sizeof path - strlen(path) - 1);
    }
    strncat(path, thread_name(cycle[0]), sizeof path - strlen(path) - 1);

    lock_deadlocks++;
    metrics_record_deadlock();
    log_event(LOG_DEADLOCK, MONITOR_NAME, "KİLİTLENME #%ld bulundu (döngüsel bekleme): %s",
              lock_deadlocks, path);

    // Döngüdeki her iş parçacığının hangi kilidi tutup hangisini beklediği.
    for (int i = 0; i < length; i++) {
        int t = cycle[i];
        int wanted = snap->waiting_for[t];
        const char *held = "-";

        for (int l = 0; l < snap->lock_count; l++) {
            if (snap->owner[l] == t) {
                held = snap->lock_name[l];
            }
        }
        log_event(LOG_DEADLOCK, MONITOR_NAME,
                  "  %s: %s kilidini tutuyor, %s kilidini bekliyor (%s'de, %.0f ms)",
                  thread_name(t), held, snap->lock_name[wanted],
                  thread_name(snap->owner[wanted]), now_ms() - snap->waiting_since[t]);
    }

    int victim = choose_victim(snap, cycle, length);
    log_event(LOG_DEADLOCK, MONITOR_NAME,
              "kurtarma: %s kurban seçildi, kilidini bırakıp işlemini baştan deneyecek",
              thread_name(victim));
    lock_set_victim(victim);
}

// DFS ile döngüleri arar, bulduğu döngü sayısını döner. Her düğümden tek kenar
// çıktığı için kenarı takip etmek yetiyor. Gri bir düğüme geri gelirsek döngü bulduk,
// siyah bir düğüme gelirsek o yol daha önce incelenmiş demektir.
static int find_cycles(const LockSnapshot *snap, const int next[])
{
    Color color[MAX_THREADS];
    int   path[MAX_THREADS];
    int   found = 0;

    for (int t = 0; t < snap->thread_count; t++) {
        color[t] = WHITE;
    }

    for (int start = 0; start < snap->thread_count; start++) {
        int length = 0;
        int node = start;

        while (node != NO_THREAD && color[node] == WHITE) {
            color[node] = GRAY;
            path[length++] = node;
            node = next[node];
        }

        // Gri düğüme döndük: path içinde o düğümden sona kadarki kısım döngü.
        if (node != NO_THREAD && color[node] == GRAY) {
            int first = 0;
            while (path[first] != node) {
                first++;
            }
            handle_cycle(snap, &path[first], length - first);
            found++;
        }

        for (int i = 0; i < length; i++) {
            color[path[i]] = BLACK;
        }
    }
    return found;
}

// Bir kilidi ya da tamponu uzun süredir bekleyenleri loglar.
static void report_blocked_threads(const LockSnapshot *snap, double now)
{
    for (int t = 0; t < snap->thread_count; t++) {
        int lock_id = snap->waiting_for[t];

        if (lock_id != NO_LOCK && now - snap->waiting_since[t] >= BLOCKED_MS &&
            reported_lock_wait[t] != snap->waiting_since[t]) {
            reported_lock_wait[t] = snap->waiting_since[t];
            blocked_reports++;
            int holder = snap->owner[lock_id];
            log_event(LOG_INFO, MONITOR_NAME,
                      "bloke: %s, %s kilidini %.0f ms'dir bekliyor (tutan: %s)",
                      thread_name(t), snap->lock_name[lock_id],
                      now - snap->waiting_since[t],
                      holder == NO_THREAD ? "-" : thread_name(holder));
        }

        int buf = snap->buffer_wait[t];
        if (buf != NO_LOCK && now - snap->buffer_wait_since[t] >= BLOCKED_MS &&
            reported_buffer_wait[t] != snap->buffer_wait_since[t]) {
            reported_buffer_wait[t] = snap->buffer_wait_since[t];
            blocked_reports++;
            log_event(LOG_INFO, MONITOR_NAME,
                      "bloke: %s, %s tamponunda %.0f ms'dir %s bekliyor",
                      thread_name(t), snap->lock_name[buf],
                      now - snap->buffer_wait_since[t],
                      snap->buffer_wait_space[t] ? "yer (tampon dolu)" : "öğe (tampon boş)");
        }
    }
}

// Aynı kilidi ya da tamponu birden çok iş parçacığının beklediği durumları sayar.
static void report_contention(const LockSnapshot *snap, double now)
{
    for (int l = 0; l < snap->lock_count; l++) {
        int lock_waiters = 0;
        int space_waiters = 0;
        int item_waiters = 0;

        for (int t = 0; t < snap->thread_count; t++) {
            if (snap->waiting_for[t] == l) {
                lock_waiters++;
            }
            if (snap->buffer_wait[t] == l) {
                if (snap->buffer_wait_space[t]) {
                    space_waiters++;
                } else {
                    item_waiters++;
                }
            }
        }

        if (lock_waiters > max_lock_waiters[l]) {
            max_lock_waiters[l] = lock_waiters;
        }
        if (space_waiters + item_waiters > max_buffer_waiters[l]) {
            max_buffer_waiters[l] = space_waiters + item_waiters;
        }
        if (lock_waiters >= 2) {
            contention_checks[l]++;
        }
        if (space_waiters + item_waiters >= 2) {
            buffer_contention_checks[l]++;
        }

        // Çekişme kilitlenme değil, o yüzden LOG_LOCK ile yazıyoruz. --log verilince
        // ekrana değil dosyaya gidiyor, toplamı program sonunda özette görünüyor.
        if (lock_waiters >= 2 && now - last_contention_log[l] >= CONTENTION_LOG_MS) {
            last_contention_log[l] = now;
            log_event(LOG_LOCK, MONITOR_NAME,
                      "çekişme: %s kilidini %d iş parçacığı bekliyor (tutan: %s)",
                      snap->lock_name[l], lock_waiters,
                      snap->owner[l] == NO_THREAD ? "-" : thread_name(snap->owner[l]));
        } else if (space_waiters + item_waiters >= 2 &&
                   now - last_contention_log[l] >= CONTENTION_LOG_MS) {
            last_contention_log[l] = now;
            log_event(LOG_LOCK, MONITOR_NAME,
                      "çekişme: %s tamponunda %d iş parçacığı bekliyor "
                      "(%d yer, %d öğe bekliyor)", snap->lock_name[l],
                      space_waiters + item_waiters, space_waiters, item_waiters);
        }
    }
}

// Tamponlar yüzünden oluşan kilitlenmeyi arar (Deney 5).
//
// Tampon beklemesinde tek bir sahip yok: dolu tamponda bekleyen üreticiyi o tamponun
// tüketicilerinden herhangi biri kurtarabilir. Bu yüzden döngü aramak yetmiyor.
// Bloke olmayanlar ilerleyebilir sayılıyor. Bekleyen biri de, onu kurtarabilecek biri
// ilerleyebiliyorsa ilerleyebilir. Değişiklik kalmayana kadar böyle devam ediyoruz;
// sonunda ilerleyemeyen kalırsa birbirlerini sonsuza kadar bekliyorlar demektir.
// Kısa beklemeler normal olduğu için yalnızca BLOCKED_MS'den uzun olanlara bakıyoruz.
static void find_buffer_deadlock(const LockSnapshot *snap, double now)
{
    bool blocked[MAX_THREADS];
    bool can_progress[MAX_THREADS];
    int  count = snap->thread_count;

    for (int t = 0; t < count; t++) {
        bool on_lock = snap->waiting_for[t] != NO_LOCK &&
                       now - snap->waiting_since[t] >= BLOCKED_MS;
        bool on_buffer = snap->buffer_wait[t] != NO_LOCK &&
                         now - snap->buffer_wait_since[t] >= BLOCKED_MS;
        blocked[t] = on_lock || on_buffer;
        can_progress[t] = !blocked[t];
    }

    bool changed = true;
    while (changed) {
        changed = false;
        for (int t = 0; t < count; t++) {
            if (can_progress[t]) {
                continue;
            }
            bool ok = false;

            if (snap->waiting_for[t] != NO_LOCK) {
                int holder = snap->owner[snap->waiting_for[t]];
                ok = holder == NO_THREAD || can_progress[holder];
            } else {
                // Tampon doluysa o tampondan tüketen, boşsa ona üreten biri kurtarabilir.
                int buf = buffer_index_of(snap, snap->buffer_wait[t]);
                for (int u = 0; u < count && buf != NO_BUFFER; u++) {
                    const ThreadConfig *other = &monitor_config->threads[u];
                    bool helps;

                    if (snap->buffer_wait_space[t]) {
                        helps = other->input == buf;
                    } else {
                        helps = other->output == buf;
                    }
                    if (helps && can_progress[u]) {
                        ok = true;
                        break;
                    }
                }
            }
            if (ok) {
                can_progress[t] = true;
                changed = true;
            }
        }
    }

    // İlerleyemeyenleri topluyoruz. Yalnızca kilit bekleyenlerden oluşan döngüyü
    // find_cycles zaten saydı, o yüzden içinde tampon bekleyen biri olmalı.
    // Önceki kontrolde de takılı olanlar aynı kilitlenmedir, onu tekrar saymıyoruz.
    char list[256] = "";
    bool has_buffer_wait = false;
    bool is_new = false;

    for (int t = 0; t < count; t++) {
        bool stuck = blocked[t] && !can_progress[t];

        if (stuck) {
            if (list[0] != '\0') {
                strncat(list, ", ", sizeof list - strlen(list) - 1);
            }
            strncat(list, thread_name(t), sizeof list - strlen(list) - 1);
            if (snap->buffer_wait[t] != NO_LOCK) {
                has_buffer_wait = true;
            }
            if (!last_buffer_deadlock[t]) {
                is_new = true;
            }
        }
        last_buffer_deadlock[t] = stuck;
    }

    if (has_buffer_wait && is_new) {
        buffer_deadlocks++;
        metrics_record_deadlock();
        log_event(LOG_DEADLOCK, MONITOR_NAME,
                  "KİLİTLENME (tampon kaynaklı döngüsel bağımlılık): %s; bunları "
                  "uyandırabilecek herkes de bloke. Semafor beklemesi geri alınamadığı "
                  "için otomatik kurtarma yapılamıyor.", list);
    }
}

int deadlock_check(void)
{
    LockSnapshot snap;
    int          next[MAX_THREADS];

    if (monitor_config == NULL) {
        return 0;
    }

    lock_get_snapshot(&snap);
    double now = now_ms();
    total_checks++;

    build_wait_for_graph(&snap, next);
    int cycles = find_cycles(&snap, next);

    report_blocked_threads(&snap, now);
    report_contention(&snap, now);
    find_buffer_deadlock(&snap, now);
    return cycles;
}

static void *monitor_run(void *arg)
{
    (void)arg;
    while (atomic_load(&monitor_running)) {
        sleep_ms(CHECK_INTERVAL_MS);
        deadlock_check();
    }
    return NULL;
}

int deadlock_monitor_start(const Config *config)
{
    if (config == NULL) {
        return -1;
    }
    monitor_config = config;
    total_checks = 0;
    lock_deadlocks = 0;
    buffer_deadlocks = 0;
    blocked_reports = 0;
    for (int i = 0; i < MAX_BUFFERS; i++) {
        contention_checks[i] = 0;
        max_lock_waiters[i] = 0;
        buffer_contention_checks[i] = 0;
        max_buffer_waiters[i] = 0;
        last_contention_log[i] = -CONTENTION_LOG_MS;
    }
    for (int i = 0; i < MAX_THREADS; i++) {
        reported_lock_wait[i] = -1.0;
        reported_buffer_wait[i] = -1.0;
        last_buffer_deadlock[i] = false;
    }

    atomic_store(&monitor_running, true);
    if (pthread_create(&monitor_thread, NULL, monitor_run, NULL) != 0) {
        atomic_store(&monitor_running, false);
        return -1;
    }
    log_event(LOG_INFO, MONITOR_NAME, "kilitlenme izlemesi başladı (%d ms'de bir kontrol)",
              CHECK_INTERVAL_MS);
    return 0;
}

void deadlock_monitor_stop(void)
{
    atomic_store(&monitor_running, false);
    pthread_join(monitor_thread, NULL);

    // join'den sonra okuyoruz, sayaçları değiştiren kimse kalmadı.
    log_event(LOG_INFO, MONITOR_NAME,
              "özet: %ld kontrol, %ld kilit döngüsü, %ld tampon kaynaklı kilitlenme, "
              "%ld bloke uyarısı", total_checks, lock_deadlocks, buffer_deadlocks,
              blocked_reports);
    for (int i = 0; i < monitor_config->buffer_count && i < MAX_BUFFERS; i++) {
        log_event(LOG_INFO, MONITOR_NAME,
                  "özet: %s kilidi: %ld kontrolde çekişme, aynı anda en çok %d bekleyen; "
                  "%s tamponu: %ld kontrolde çekişme, en çok %d bekleyen",
                  monitor_config->buffers[i].name, contention_checks[i],
                  max_lock_waiters[i], monitor_config->buffers[i].name,
                  buffer_contention_checks[i], max_buffer_waiters[i]);
    }
}
