// Performans ölçümlerini toplar ve program sonunda özet rapor yazar.
#include "metrics.h"

#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <sys/resource.h>

// Her iş parçacığı yalnızca kendi indeksindeki yapıya yazdığı için kilit
// gerekmez.
typedef struct {
  long produced;
  long consumed;
  double buffer_wait_ms;
  long buffer_wait_count;
  double lock_wait_ms;
  long lock_wait_count;
} ThreadMetrics;

static const Config *metrics_config = NULL;
static ThreadMetrics stats[MAX_THREADS];
static atomic_long deadlock_count;
static struct rusage start_rusage;

// timeval yapısını saniyeye çevirir (CPU kullanımı hesabı için).
static double tv_to_sec(struct timeval tv) {
  return (double)tv.tv_sec + (double)tv.tv_usec / 1000000.0;
}

int metrics_init(const Config *config) {
  if (config == NULL || config->thread_count > MAX_THREADS) {
    return -1;
  }

  metrics_config = config;
  memset(stats, 0, sizeof stats);
  atomic_init(&deadlock_count, 0);
  getrusage(RUSAGE_SELF, &start_rusage);
  return 0;
}

// ---------------- SAYAÇLAR ----------------

void metrics_record_produce(int thread_id) {
  if (thread_id >= 0 && thread_id < MAX_THREADS) {
    stats[thread_id].produced++;
  }
}

void metrics_record_consume(int thread_id) {
  if (thread_id >= 0 && thread_id < MAX_THREADS) {
    stats[thread_id].consumed++;
  }
}

void metrics_record_wait(int thread_id, WaitType type, double ms) {
  if (thread_id < 0 || thread_id >= MAX_THREADS) {
    return;
  }

  if (type == WAIT_BUFFER) {
    stats[thread_id].buffer_wait_ms += ms;
    stats[thread_id].buffer_wait_count++;
  } else if (type == WAIT_LOCK) {
    stats[thread_id].lock_wait_ms += ms;
    stats[thread_id].lock_wait_count++;
  }
}

void metrics_record_deadlock(void) { atomic_fetch_add(&deadlock_count, 1); }

// ---------------- RAPOR ----------------

void metrics_report(double elapsed_s) {
  if (metrics_config == NULL) {
    return;
  }
  if (elapsed_s <= 0.0) {
    elapsed_s = 0.001;
  }

  struct rusage end_rusage;
  getrusage(RUSAGE_SELF, &end_rusage);

  double user_s =
      tv_to_sec(end_rusage.ru_utime) - tv_to_sec(start_rusage.ru_utime);
  double sys_s =
      tv_to_sec(end_rusage.ru_stime) - tv_to_sec(start_rusage.ru_stime);
  double cpu_pct = ((user_s + sys_s) / elapsed_s) * 100.0;

  long total_produced = 0;
  long total_consumed = 0;
  double total_buffer_ms = 0.0;
  long total_buffer_cnt = 0;
  double total_lock_ms = 0.0;
  long total_lock_cnt = 0;

  printf("\n==================== PERFORMANS RAPORU ====================\n");
  printf("%-8s %8s %8s %13s %12s %13s\n", "Thread", "Uretilen", "Tuketilen",
         "Tampon(ms)", "Kilit(ms)", "Bloke(ms)");
  printf("-----------------------------------------------------------\n");

  for (int i = 0; i < metrics_config->thread_count; i++) {
    const ThreadMetrics *m = &stats[i];
    double blocked_ms = m->buffer_wait_ms + m->lock_wait_ms;

    total_produced += m->produced;
    total_consumed += m->consumed;
    total_buffer_ms += m->buffer_wait_ms;
    total_buffer_cnt += m->buffer_wait_count;
    total_lock_ms += m->lock_wait_ms;
    total_lock_cnt += m->lock_wait_count;

    printf("%-8s %8ld %8ld %13.2f %12.2f %13.2f\n",
           metrics_config->threads[i].name, m->produced, m->consumed,
           m->buffer_wait_ms, m->lock_wait_ms, blocked_ms);
  }

  double total_wait_ms = total_buffer_ms + total_lock_ms;
  long total_wait_cnt = total_buffer_cnt + total_lock_cnt;
  double avg_wait_ms =
      total_wait_cnt > 0 ? (total_wait_ms / (double)total_wait_cnt) : 0.0;
  double throughput = (double)total_consumed / elapsed_s;
  long deadlocks = atomic_load(&deadlock_count);
  double dl_per_sec = (double)deadlocks / elapsed_s;

  printf("-----------------------------------------------------------\n");
  printf("Calisma suresi      : %.2f sn\n", elapsed_s);
  printf("Toplam uretim       : %ld oge\n", total_produced);
  printf("Toplam tuketim      : %ld oge\n", total_consumed);
  printf("Verim (Throughput)  : %.2f oge/sn\n", throughput);
  printf("Ortalama bekleme    : %.3f ms (islem basina)\n", avg_wait_ms);
  printf("Toplam bloke suresi : %.2f ms (tampon: %.2f ms, kilit: %.2f ms)\n",
         total_wait_ms, total_buffer_ms, total_lock_ms);
  printf("Kilitlenme (Deadlock): %ld kez (%.3f /sn)\n", deadlocks, dl_per_sec);
  printf("CPU kullanimi       : %.2f%% (user: %.3f sn, sys: %.3f sn)\n",
         cpu_pct, user_s, sys_s);
  printf("===========================================================\n");
}
