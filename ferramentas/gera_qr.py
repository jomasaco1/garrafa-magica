#!/usr/bin/env python3
"""Gera o QR de uma garrafa, sem internet, a partir do texto da consola serie.

Preparar (uma vez):  python3 -m venv .venv && .venv/bin/pip install segno
Usar:                .venv/bin/python ferramentas/gera_qr.py
                     e colar a linha que tem "a espera da app. QR: {...}"
Cria qr_garrafa.svg e qr_garrafa.png na pasta atual. Sao unicos de cada
garrafa e servem para a configurar: nao os publicar.
"""
import json
import re
import sys

CAMPOS = {
    "ver": r"v1",
    "name": r"PROV_[0-9a-f]{6}",
    "username": r"wifiprov",
    "pop": r"[0-9a-f]{8}",
    "transport": r"ble",
}


def le(linha):
    """Devolve o texto do QR tal como a placa o escreveu, ou para com um erro."""
    m = re.search(r"\{[^{}]*\}", linha)
    if not m:
        sys.exit("Nao encontrei o texto {...}. Cola a linha inteira da consola.")
    try:
        d = json.loads(m.group())
    except ValueError:
        sys.exit("O texto esta incompleto ou alterado. Copia-o outra vez.")
    for campo, forma in CAMPOS.items():
        if not re.fullmatch(forma, str(d.get(campo, ""))):
            sys.exit(f"O campo «{campo}» falta ou nao esta certo. Copia a linha outra vez.")
    return m.group(), d


def main():
    try:
        import segno
    except ImportError:
        sys.exit("Falta a biblioteca segno: ve as instrucoes no inicio deste ficheiro.")
    texto, d = le(" ".join(sys.argv[1:]) or input("Cola aqui a linha da consola: "))
    qr = segno.make(texto, error="m", micro=False)
    qr.save("qr_garrafa.svg", scale=10, border=4, light="white")
    qr.save("qr_garrafa.png", scale=30, border=4, dpi=600)
    print("Criados: qr_garrafa.svg e qr_garrafa.png")
    print(f"Sem QR, na app: aparelho {d['name']}, codigo {d['pop']}")


if __name__ == "__main__":
    main()
