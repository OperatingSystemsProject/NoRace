#!/usr/bin/env bash
# Deney 3 ve Deney 5'i normal ve --unsafe modda çalıştırır.
# Proje klasöründen çalıştırılır: bash scripts/deadlock_deneyleri.sh
#
# Beklenen: --unsafe modda kilitlenme olur ve çözülür, normal modda hiç olmaz.
# Tam loglar logs/ klasörüne yazılır, ekrana kısa özet basılır.
set -u

cd "$(dirname "$0")/.." || exit 1
make || exit 1
mkdir -p logs

run() {
    local name=$1; shift
    local log="logs/${name}.txt"
    local out="logs/${name}_ekran.txt"

    echo "=================================================="
    echo " $name: ./norace $*"
    echo "=================================================="
    ./norace "$@" --log "$log" > "$out"
    local status=$?

    echo "çıkış kodu        : $status"
    echo "kilit döngüsü     : $(grep -c 'KİLİTLENME #' "$log")"
    echo "tampon kilitlenme : $(grep -c 'KİLİTLENME (tampon kaynaklı' "$log")"
    echo "kurtarılan kurban : $(grep -c 'beklemekten vazgeçiyor' "$log")"
    echo "bloke uyarısı     : $(grep -c '] izleyici: bloke:' "$log")"
    echo "çekişme uyarısı   : $(grep -c '] izleyici: çekişme:' "$log")"
    echo "--- ilk kilitlenme ---"
    grep -m1 -A4 'KİLİTLENME #' "$log" || echo "(yok)"
    echo "--- izleyici özeti ve tutarlılık ---"
    grep -E 'izleyici: özet|eklenen .* alınan' "$log"
    echo
}

run deney3_unsafe configs/deney3.txt --unsafe
run deney3_safe   configs/deney3.txt
run deney5_safe   configs/deney5.txt
run deney5_unsafe configs/deney5.txt --unsafe
