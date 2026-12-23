#!/bin/bash
# Corre no PC os testes das contas (nao precisa da placa nem do ESP-IDF)
set -euo pipefail
cd "$(dirname "$0")/.."
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
for f in testes/testa_*.c; do
    extra=""; [ "$f" = testes/testa_efeitos.c ] && extra=main/efeitos.c
    gcc -Wall -fsanitize=address,undefined -Imain -o "$T/t" "$f" $extra
    "$T/t"
done
echo "Todos os testes passaram"
