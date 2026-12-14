// Programın başlangıcı ve kapanışı.
// Kullanım: ./norace <yapılandırma dosyası> [--unsafe] [--log <dosya>]
#include <stdio.h>
#include <stdlib.h>

// TODO:
//   Başlatma
//     1. komut satırını oku, config_load çağır, unsafe_mode'u ayarla
//     2. logger_init, metrics_init, lock_system_init
//     3. running = true yap, her tampon için buffer_init
//     4. deadlock_monitor_start
//     5. her iş parçacığı için pthread_create (producer_run ya da consumer_run)
//
//   Çalışma
//     6. duration_s saniye bekle
//
//   Kapanış
//     7. running = false
//     8. her tampon için buffer_wake_all
//     9. bütün iş parçacıkları için pthread_join
//    10. deadlock_monitor_stop
//    11. metrics_report, üretilen = tüketilen + tamponda kalan mı diye kontrol et
//    12. buffer_destroy, lock_system_destroy, logger_close
//
// Kapanışta sıra önemli. İzlemeyi join'den önce durdursaydık ve o anda iki iş
// parçacığı kilitlenmiş olsaydı, onları kurtaracak kimse kalmaz, join hiç bitmezdi.
int main(int argc, char *argv[])
{
    if (argc < 2) {
        fprintf(stderr, "Kullanım: %s <yapılandırma dosyası> "
                        "[--unsafe] [--log <dosya>]\n", argv[0]);
        return EXIT_FAILURE;
    }
    fprintf(stderr, "Proje iskeleti: main.c henüz yazılmadı.\n");
    return EXIT_FAILURE;
}
