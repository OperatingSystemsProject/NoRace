// İş parçacıklarına başlarken verdiğimiz bilgiler.
// main.c doldurur, üretici ve tüketiciler okur.
#ifndef CONTEXT_H
#define CONTEXT_H

#include <stdatomic.h>

#include "buffer.h"
#include "common/types.h"

// Programın tamamında bir tane var, bütün iş parçacıkları aynısını paylaşır.
typedef struct {
    Config      config;
    Buffer      buffers[MAX_BUFFERS];  // config.buffers ile aynı sırada

    // Süre dolunca false olur. Birden çok iş parçacığı aynı anda okuduğu için
    // düz bool değil atomic_bool.
    atomic_bool running;
} SystemContext;

// Her iş parçacığı için bir tane.
typedef struct {
    int            thread_id;  // system->config.threads içindeki indis
    SystemContext *system;
} ThreadContext;

#endif
