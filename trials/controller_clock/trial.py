#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Pilote l'essai controller_clock depuis le Mac. Demande pyserial, fourni avec ESP-IDF.

    trial.py wifi <port>   # Console pour taper le réseau et son mot de passe. Ctrl+Q pour sortir.
    trial.py auto <port>   # La suite de l'essai, sans personne.
    trial.py read <port>   # Une seule lecture, par exemple box coupée.

Tout ce que la carte affiche est ajouté à journal.log, à côté de ce script. Ce qui est tapé n'y va jamais.
"""
import os
import pathlib
import re
import select
import sys
import termios
import time
import tty

import serial

LOG = pathlib.Path(__file__).resolve().parent / "journal.log"
QUIT = b"\x11"  # Ctrl+Q


def open_port(name):
    port = serial.Serial(baudrate=115200, timeout=0.05)
    port.port = name
    port.dtr = port.rts = False  # Pour ne pas faire redémarrer la carte.
    port.open()
    return port


def wifi(port, log):
    keyboard = sys.stdin.fileno()
    previous = termios.tcgetattr(keyboard)
    received, typed, passwords, asking = b"", b"", [], False
    print("Taper wifi puis Entrée. Pour sortir : Ctrl+Q\n")
    port.write(b"\n")
    try:
        tty.setraw(keyboard)
        while True:
            data = port.read(256)
            if data:
                log.write(data)
                received += data
                os.write(sys.stdout.fileno(), data.replace(b"\r\n", b"\n").replace(b"\n", b"\r\n"))
                if "Mot de passe, non affiché".encode() in data or received.endswith("ouvert) : ".encode()):
                    asking, typed = True, b""
            if select.select([keyboard], [], [], 0)[0]:
                key = os.read(keyboard, 256)
                if QUIT in key:
                    break
                port.write(key)
                if asking:
                    typed += key
                    if b"\r" in typed or b"\n" in typed:
                        passwords.append(re.split(rb"[\r\n]", typed)[0])
                        asking = False
    finally:
        termios.tcsetattr(keyboard, termios.TCSADRAIN, previous)
    checked = [password for password in passwords if len(password) >= 8]
    leaked = any(password in received for password in checked)
    line = f"SEC-03 : {len(checked)} mots de passe tapés, " + ("ÉCHEC, affiché par la carte" if leaked else "jamais affichés")
    print("\n" + line)
    log.write(line.encode() + b"\n")


def run(port, log, command, expected, timeout):
    """Envoie une commande et rend la première ligne qui commence par `expected`."""
    port.write(command.encode() + b"\n")
    print(f"> {command}")
    end, buffer = time.time() + timeout, b""
    while time.time() < end:
        data = port.read(256)
        now = time.time()
        log.write(data)
        buffer += data
        *lines, buffer = buffer.split(b"\n")
        for line in lines:
            text = line.decode(errors="replace").strip()
            if text.startswith(("HEURE", "LECTURE", "Prêt", "VEILLE")):
                gap = re.match(r"HEURE (\d+)", text)
                print(text + (f" ; carte - Mac : {int(gap[1]) - now:+.1f} s" if gap else ""))
            if text.startswith(expected):
                return text
    print(f"ÉCHEC : pas de réponse à {command} après {timeout} s")
    sys.exit(1)


def read(port, log):
    run(port, log, "read", "HEURE", 40)


def auto(port, log):
    def do(command, expected="HEURE", timeout=40):
        run(port, log, command, expected, timeout)
        time.sleep(0.5)

    do("clock")
    do("read")
    do("shift 300")
    do("read")          # Correction attendue : -300 s.
    do("shift 300")
    do("sleep 60", timeout=90)  # Au réveil, la carte affiche son heure : 300 s d'avance.
    do("read")
    do("sleep 60", timeout=90)  # À l'heure, à 2 s près.
    print("Fin")


if __name__ == "__main__":
    actions = {"wifi": wifi, "auto": auto, "read": read}
    if len(sys.argv) != 3 or sys.argv[1] not in actions:
        sys.exit(__doc__)
    with open_port(sys.argv[2]) as device, LOG.open("ab", buffering=0) as journal:
        actions[sys.argv[1]](device, journal)
