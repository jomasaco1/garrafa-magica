#!/bin/bash
# Cria components/mbedtls: copia do ESP-IDF 6.0.3 com a correcao oficial DIG-694.
# Sem ela, o ESP32-C6 pode rebentar ao abrir ligacoes TLS (a voz e a app usam TLS).
set -euo pipefail
cd "$(dirname "$0")"
ORIGEM="${IDF_PATH:?Falta o IDF_PATH: corre primeiro o export.sh do ESP-IDF}/components/mbedtls"
DESTINO=components/mbedtls
PATCH="$PWD/patches/mbedtls_dig694.patch"

if [ -f "$DESTINO/.pronto" ]; then echo "mbedtls ja preparado"; exit 0; fi
if [ ! -f "$ORIGEM/mbedtls/CMakeLists.txt" ]; then
    echo "O ESP-IDF esta incompleto. Corre: git -C \"$IDF_PATH\" submodule update --init --recursive" >&2
    exit 1
fi
if grep -q get32_le "$ORIGEM/esp_crt_bundle/esp_crt_bundle.c"; then
    echo "Este ESP-IDF ja traz a correcao: a copia nao e precisa."
    rm -rf "$DESTINO"
    exit 0
fi
rm -rf "$DESTINO"
mkdir -p components
cp -r "$ORIGEM" "$DESTINO"
if ! patch -s -p1 -d "$DESTINO" < "$PATCH"; then
    rm -rf "$DESTINO"
    echo "A correcao nao serve nesta versao do ESP-IDF. Usa a 6.0.3." >&2
    exit 1
fi
touch "$DESTINO/.pronto"
echo "mbedtls preparado em $DESTINO"
