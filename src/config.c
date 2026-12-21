// Yapılandırma dosyasını satır satır okuyup Config yapısını doldurur.
#include "config.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_LINE 256

// Satırdaki // yorumunu ve tüm boşluk karakterlerini (\r, \n, tab, boşluk)
// temizler.
static void clean_line(char *line) {
  char *comment = strstr(line, "//");
  if (comment != NULL) {
    *comment = '\0';
  }

  char *dst = line;
  for (char *src = line; *src != '\0'; src++) {
    if (!isspace((unsigned char)*src)) {
      *dst++ = *src;
    }
  }
  *dst = '\0';
}

// Pozitif tamsayı ayrıştırır. Geçerliyse true döner ve sonucu out'a yazar.
static bool parse_positive_int(const char *str, int *out) {
  if (str == NULL || *str == '\0') {
    return false;
  }

  char *end = NULL;
  errno = 0;
  long val = strtol(str, &end, 10);
  if (errno != 0 || *end != '\0' || val <= 0 || val > INT_MAX) {
    return false;
  }

  *out = (int)val;
  return true;
}

// Tampon adına göre buffers dizisindeki indisi döner, yoksa NO_BUFFER.
static int find_buffer(const Config *config, const char *name) {
  for (int i = 0; i < config->buffer_count; i++) {
    if (strcmp(config->buffers[i].name, name) == 0) {
      return i;
    }
  }
  return NO_BUFFER;
}

// İş parçacığı adına göre indisi döner, yoksa -1.
static int find_thread(const Config *config, const char *name) {
  for (int i = 0; i < config->thread_count; i++) {
    if (strcmp(config->threads[i].name, name) == 0) {
      return i;
    }
  }
  return -1;
}

// İş parçacığı varsa indisini döner, yoksa yeni kayıt açar.
static int find_or_add_thread(Config *config, const char *name, int line_no) {
  int idx = find_thread(config, name);
  if (idx != -1) {
    return idx;
  }

  if (strlen(name) == 0 || strlen(name) >= MAX_NAME) {
    fprintf(stderr,
            "Yapılandırma hatası (satır %d): geçersiz iş parçacığı adı '%s'\n",
            line_no, name);
    return -1;
  }
  if (config->thread_count >= MAX_THREADS) {
    fprintf(stderr,
            "Yapılandırma hatası (satır %d): en fazla %d iş parçacığı "
            "desteklenir\n",
            line_no, MAX_THREADS);
    return -1;
  }

  idx = config->thread_count++;
  ThreadConfig *tc = &config->threads[idx];
  snprintf(tc->name, sizeof tc->name, "%s", name);
  tc->type = (name[0] == 'P') ? THREAD_PRODUCER : THREAD_CONSUMER;
  tc->input = NO_BUFFER;
  tc->output = NO_BUFFER;
  tc->interval_ms = 0;
  return idx;
}

// Tampon tanımı satırını işler. Örnek: A[22]
static bool parse_buffer_line(Config *config, const char *line, int line_no) {
  const char *lbracket = strchr(line, '[');
  const char *rbracket = strchr(line, ']');

  if (lbracket == NULL || rbracket == NULL || rbracket < lbracket ||
      rbracket[1] != '\0') {
    fprintf(stderr,
            "Yapılandırma hatası (satır %d): geçersiz tampon biçimi '%s'\n",
            line_no, line);
    return false;
  }

  size_t name_len = (size_t)(lbracket - line);
  if (name_len == 0 || name_len >= MAX_NAME) {
    fprintf(stderr, "Yapılandırma hatası (satır %d): geçersiz tampon adı\n",
            line_no);
    return false;
  }

  char name[MAX_NAME];
  memcpy(name, line, name_len);
  name[name_len] = '\0';

  if (find_buffer(config, name) != NO_BUFFER) {
    fprintf(stderr,
            "Yapılandırma hatası (satır %d): '%s' tamponu zaten tanımlı\n",
            line_no, name);
    return false;
  }
  if (config->buffer_count >= MAX_BUFFERS) {
    fprintf(stderr,
            "Yapılandırma hatası (satır %d): en fazla %d tampon desteklenir\n",
            line_no, MAX_BUFFERS);
    return false;
  }

  char cap_str[32];
  size_t cap_len = (size_t)(rbracket - lbracket - 1);
  if (cap_len == 0 || cap_len >= sizeof cap_str) {
    fprintf(stderr, "Yapılandırma hatası (satır %d): geçersiz tampon boyutu\n",
            line_no);
    return false;
  }
  memcpy(cap_str, lbracket + 1, cap_len);
  cap_str[cap_len] = '\0';

  int capacity = 0;
  if (!parse_positive_int(cap_str, &capacity)) {
    fprintf(stderr,
            "Yapılandırma hatası (satır %d): tampon boyutu pozitif tamsayı "
            "olmalı\n",
            line_no);
    return false;
  }

  BufferConfig *bc = &config->buffers[config->buffer_count++];
  snprintf(bc->name, sizeof bc->name, "%s", name);
  bc->capacity = capacity;
  return true;
}

// Bağlantı satırını işler. Örnekler: P1>A, A>C1, B>C3>A
static bool parse_connection_line(Config *config, const char *line, int line_no,
                                  bool has_connection[]) {
  char buf[MAX_LINE];
  snprintf(buf, sizeof buf, "%s", line);

  char *parts[4];
  int count = 0;
  char *p = buf;

  while (p != NULL && count < 4) {
    parts[count++] = p;
    char *gt = strchr(p, '>');
    if (gt != NULL) {
      *gt = '\0';
      p = gt + 1;
    } else {
      p = NULL;
    }
  }

  if (count == 2) {
    // P1>A (üretici) veya A>C1 (tüketici)
    if (parts[0][0] == 'P') {
      int out_buf = find_buffer(config, parts[1]);
      if (out_buf == NO_BUFFER) {
        fprintf(stderr,
                "Yapılandırma hatası (satır %d): tanımsız tampon '%s'\n",
                line_no, parts[1]);
        return false;
      }
      int tid = find_or_add_thread(config, parts[0], line_no);
      if (tid < 0) {
        return false;
      }
      config->threads[tid].type = THREAD_PRODUCER;
      config->threads[tid].input = NO_BUFFER;
      config->threads[tid].output = out_buf;
      has_connection[tid] = true;
      return true;
    }
    if (parts[1][0] == 'C') {
      int in_buf = find_buffer(config, parts[0]);
      if (in_buf == NO_BUFFER) {
        fprintf(stderr,
                "Yapılandırma hatası (satır %d): tanımsız tampon '%s'\n",
                line_no, parts[0]);
        return false;
      }
      int tid = find_or_add_thread(config, parts[1], line_no);
      if (tid < 0) {
        return false;
      }
      config->threads[tid].type = THREAD_CONSUMER;
      config->threads[tid].input = in_buf;
      config->threads[tid].output = NO_BUFFER;
      has_connection[tid] = true;
      return true;
    }
  } else if (count == 3) {
    // B>C3>A (tükettiğini başka tampona üreten tüketici)
    if (parts[1][0] == 'C') {
      int in_buf = find_buffer(config, parts[0]);
      int out_buf = find_buffer(config, parts[2]);
      if (in_buf == NO_BUFFER) {
        fprintf(stderr,
                "Yapılandırma hatası (satır %d): tanımsız tampon '%s'\n",
                line_no, parts[0]);
        return false;
      }
      if (out_buf == NO_BUFFER) {
        fprintf(stderr,
                "Yapılandırma hatası (satır %d): tanımsız tampon '%s'\n",
                line_no, parts[2]);
        return false;
      }
      int tid = find_or_add_thread(config, parts[1], line_no);
      if (tid < 0) {
        return false;
      }
      config->threads[tid].type = THREAD_CONSUMER;
      config->threads[tid].input = in_buf;
      config->threads[tid].output = out_buf;
      has_connection[tid] = true;
      return true;
    }
  }

  fprintf(stderr, "Yapılandırma hatası (satır %d): geçersiz bağlantı '%s'\n",
          line_no, line);
  return false;
}

// Süre veya aralık satırını işler. Örnekler: t:20, P1:10, C1:10
static bool parse_colon_line(Config *config, const char *line, int line_no,
                             bool has_interval[]) {
  const char *colon = strchr(line, ':');
  if (colon == NULL || strchr(colon + 1, ':') != NULL) {
    fprintf(stderr, "Yapılandırma hatası (satır %d): geçersiz biçim '%s'\n",
            line_no, line);
    return false;
  }

  size_t key_len = (size_t)(colon - line);
  if (key_len == 0 || key_len >= MAX_NAME) {
    fprintf(stderr, "Yapılandırma hatası (satır %d): geçersiz anahtar\n",
            line_no);
    return false;
  }

  char key[MAX_NAME];
  memcpy(key, line, key_len);
  key[key_len] = '\0';

  int val = 0;
  if (!parse_positive_int(colon + 1, &val)) {
    fprintf(stderr, "Yapılandırma hatası (satır %d): '%s' için geçersiz sayı\n",
            line_no, key);
    return false;
  }

  if (strcmp(key, "t") == 0) {
    config->duration_s = val;
    return true;
  }

  if (key[0] != 'P' && key[0] != 'C') {
    fprintf(stderr,
            "Yapılandırma hatası (satır %d): bilinmeyen iş parçacığı '%s'\n",
            line_no, key);
    return false;
  }

  int tid = find_or_add_thread(config, key, line_no);
  if (tid < 0) {
    return false;
  }
  config->threads[tid].interval_ms = val;
  has_interval[tid] = true;
  return true;
}

int config_load(const char *path, Config *config) {
  if (path == NULL || config == NULL) {
    return -1;
  }

  memset(config, 0, sizeof *config);

  FILE *fp = fopen(path, "r");
  if (fp == NULL) {
    fprintf(stderr, "Yapılandırma dosyası açılamadı: %s\n", path);
    return -1;
  }

  bool has_connection[MAX_THREADS] = {false};
  bool has_interval[MAX_THREADS] = {false};
  char line[MAX_LINE];
  int line_no = 0;
  bool ok = true;

  while (fgets(line, sizeof line, fp) != NULL) {
    line_no++;
    clean_line(line);
    if (line[0] == '\0') {
      continue;
    }

    if (strchr(line, '[') != NULL) {
      ok = parse_buffer_line(config, line, line_no);
    } else if (strchr(line, '>') != NULL) {
      ok = parse_connection_line(config, line, line_no, has_connection);
    } else if (strchr(line, ':') != NULL) {
      ok = parse_colon_line(config, line, line_no, has_interval);
    } else {
      fprintf(stderr,
              "Yapılandırma hatası (satır %d): anlaşılamayan satır '%s'\n",
              line_no, line);
      ok = false;
    }

    if (!ok) {
      break;
    }
  }

  fclose(fp);
  if (!ok) {
    return -1;
  }

  // Genel doğrulamalar
  if (config->buffer_count == 0) {
    fprintf(stderr, "Yapılandırma hatası: en az bir tampon tanımlanmalı\n");
    return -1;
  }
  if (config->duration_s <= 0) {
    fprintf(stderr,
            "Yapılandırma hatası: çalışma süresi (t:...) belirtilmemiş\n");
    return -1;
  }
  if (config->thread_count < 3) {
    fprintf(stderr,
            "Yapılandırma hatası: en az 3 iş parçacığı olmalı (bulunan: %d)\n",
            config->thread_count);
    return -1;
  }

  for (int i = 0; i < config->thread_count; i++) {
    if (!has_connection[i]) {
      fprintf(
          stderr,
          "Yapılandırma hatası: '%s' için tampon bağlantısı tanımlanmamış\n",
          config->threads[i].name);
      return -1;
    }
    if (!has_interval[i]) {
      fprintf(stderr,
              "Yapılandırma hatası: '%s' için süre (ms) tanımlanmamış\n",
              config->threads[i].name);
      return -1;
    }
  }

  return 0;
}

void config_print(const Config *config) {
  if (config == NULL) {
    return;
  }

  printf("=== Yapılandırma ===\n");
  printf("Süre: %d sn\n", config->duration_s);
  printf("Tamponlar (%d):", config->buffer_count);
  for (int i = 0; i < config->buffer_count; i++) {
    printf(" %s[%d]", config->buffers[i].name, config->buffers[i].capacity);
  }
  printf("\nİş parçacıkları (%d):\n", config->thread_count);
  for (int i = 0; i < config->thread_count; i++) {
    const ThreadConfig *tc = &config->threads[i];
    if (tc->type == THREAD_PRODUCER) {
      printf("  %s (Üretici) -> %s, aralık: %d ms\n", tc->name,
             config->buffers[tc->output].name, tc->interval_ms);
    } else if (tc->output == NO_BUFFER) {
      printf("  %s (Tüketici) <- %s, süre: %d ms\n", tc->name,
             config->buffers[tc->input].name, tc->interval_ms);
    } else {
      printf("  %s (Tüketici/Üretici) %s -> %s, süre: %d ms\n", tc->name,
             config->buffers[tc->input].name, config->buffers[tc->output].name,
             tc->interval_ms);
    }
  }
}
