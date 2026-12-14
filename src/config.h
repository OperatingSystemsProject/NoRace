// Yapılandırma dosyasını okuyup Config yapısını doldurur.
#ifndef CONFIG_H
#define CONFIG_H

#include "common/types.h"

// Başarılıysa 0 döner. Dosyada hata varsa kaçıncı satırda olduğunu ekrana yazar
// ve -1 döner.
int config_load(const char *path, Config *config);

// Okunan ayarları ekrana yazar. Dosyanın doğru okunduğunu görmek için.
void config_print(const Config *config);

#endif
