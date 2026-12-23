#!/bin/bash
# ./compila.sh          compila
# ./compila.sh limpo    recomeca do zero (regenera o sdkconfig)
# JOBS=1 ./compila.sh   para computadores com pouca memoria
set -eo pipefail
cd "$(dirname "$0")"
export IDF_PATH="${IDF_PATH:-$HOME/esp/esp-idf}"
source "$IDF_PATH/export.sh"
./prepara_mbedtls.sh
if [ "$1" = limpo ]; then rm -rf build sdkconfig; fi
if [ ! -f sdkconfig ]; then idf.py set-target esp32c6; else idf.py reconfigure; fi
ninja ${JOBS:+-j"$JOBS"} -C build
idf.py size
echo "Pronto: build/fita_c6.bin"
