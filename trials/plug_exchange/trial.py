#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Pilote l'essai plug_exchange depuis le Mac. Demande pyserial, fourni avec ESP-IDF.

    trial.py setup <port> <fin du nom de la prise>   # Met cette prise en service.
    trial.py auto <port>       # La suite de l'essai, sans personne. Environ 35 minutes.
    trial.py paper <port>      # Mémoire et vitesse du M5Paper, sans personne. Environ 15 minutes.
    trial.py listen <port> <secondes> [commande ...] # Envoie des commandes, puis écoute.

Tout ce que la carte affiche est ajouté à journal.log, à côté de ce script.
"""
import pathlib
import re
import sys
import time

import serial

LOG = pathlib.Path(__file__).resolve().parent / "journal.log"
SHOWN = ("JOURNAL", "EXCHANGE", "CORRECT", "ABANDONED", "CLOCK", "MEMORY", "SPEED", "SHOW", "WEB", "FAILED", "Guru", "plug_exchange", "Étape", "Échec",
         "Mise en service", "Prise", "Le WiFi", "1 :", "2 :", "3 :", "4 :")


class Board:
    def __init__(self, name, log):
        self.name, self.log, self.buffer, self.port = name, log, b"", None
        self.open()

    def open(self):
        self.port = serial.Serial(baudrate=115200, timeout=0.05)
        self.port.port = self.name
        self.port.dtr = self.port.rts = False  # Pour ne pas faire redémarrer la carte.
        self.port.open()

    def listen(self, seconds, until=None):
        """Rend la première ligne qui contient `until`, ou None."""
        end = time.time() + seconds
        while time.time() < end:
            try:
                data = self.port.read(4096)
            except serial.SerialException:  # La carte redémarre : le port disparaît un instant.
                self.port.close()
                time.sleep(1)
                try:
                    self.open()
                except serial.SerialException:
                    pass
                continue
            self.log.write(data)
            self.buffer += data
            *lines, self.buffer = self.buffer.split(b"\n")
            found = None
            for line in lines:
                text = line.decode(errors="replace").rstrip()
                text = text.lstrip("> ")
                if text.startswith(SHOWN):
                    print(time.strftime("%H:%M:%S"), text[:400], flush=True)
                if until and not found and until in text:
                    found = text
            if found:
                return found
        return None

    def send(self, command, seconds=2, until=None):
        self.log.write(f"\n### {time.strftime('%H:%M:%S')} {command}\n".encode())
        print(f"{time.strftime('%H:%M:%S')} > {command}", flush=True)
        self.port.write(command.encode() + b"\n")
        return self.listen(seconds, until)

    def press(self, button):
        """Réveille l'écran, ouvre la feuille, puis appuie. Chaque échange prend quelques secondes."""
        self.send("wheel up", 20)
        self.send("wheel up", 2)
        self.send(f"press {button}", 20)

    def tap_slot(self, slot):
        self.send("wheel up", 20)
        self.send("wheel down", 2)
        self.send(f"slot {slot}", 30)  # Le contrôleur attend 10 secondes avant d'envoyer.


def setup(board, name):
    board.listen(1)
    board.send("plug setup", 15, "signal")
    board.listen(1)
    text = (board.log_text()).rsplit("plug setup", 1)[-1]
    for number, found in re.findall(r"(\d) : (\S+), signal", text):
        if found.lower().endswith(name.lower()):
            board.send(number, 60, "Mise en service")
            board.listen(20)
            return
    board.listen(30)


def clock_text(seconds):
    return time.strftime("%H:%M", time.localtime(seconds))


def auto(board):
    board.send("trace on")
    board.send("clock")
    start = (int(time.time()) // 300 + 2) * 300  # Dans 5 à 10 minutes.
    first = f"{clock_text(start)}-{clock_text(start + 900)}"
    second = f"{clock_text(start + 1200)}-{clock_text(start + 2100)}"
    board.send(f"slots {first} {second}", 30)
    board.send("trace on")
    board.press("on")
    board.press("off")

    board.listen(max(0, start + 90 - time.time()))
    board.press("off")      # Pendant la plage, allumée par la tâche de la prise.
    board.press("back")
    board.tap_slot(0)       # La retirer éteint,
    board.tap_slot(0)       # la choisir rallume.
    board.send("shift 300")
    board.press("retry")
    board.send("plug wifi on", 20)
    board.send("plug wifi off", 30)

    for _ in range(12):     # Fiabilité de la liaison.
        board.send("restart", 20)
    board.listen(max(0, start + 960 - time.time()))
    board.send("restart", 20)  # La prise s'est éteinte seule à la fin de la plage.
    board.listen(max(0, start + 1260 - time.time()))
    board.send("trace on")
    board.send("restart", 20)  # Elle s'est allumée seule pour la seconde.
    board.press("off")
    board.send("clock")
    print("Fin")


def paper(board):
    board.send("restart", 30)  # Les mesures se font au démarrage.
    board.send("slots 9:00-10:00 11:00-12:00", 30)
    board.press("on")
    board.press("off")
    for _ in range(5):         # Le WiFi s'allume pendant une connexion à la prise : le pire moment.
        board.send("shift 300")
        board.press("retry")
    board.send("clock")        # `lowest` repart à zéro au redémarrage.
    for _ in range(10):
        board.send("restart", 20)
    board.send("clock")
    print("Fin")


def main():
    if len(sys.argv) < 3 or sys.argv[1] not in ("setup", "auto", "paper", "listen") or (sys.argv[1] not in ("auto", "paper") and len(sys.argv) < 4):
        sys.exit(__doc__)
    with LOG.open("ab", buffering=0) as log:
        board = Board(sys.argv[2], log)
        board.log_text = lambda: LOG.read_bytes().decode(errors="replace")
        if sys.argv[1] == "setup":
            setup(board, sys.argv[3])
        elif sys.argv[1] == "auto":
            auto(board)
        elif sys.argv[1] == "paper":
            paper(board)
        else:
            for command in sys.argv[4:]:
                board.send(command)
            board.listen(float(sys.argv[3]))


if __name__ == "__main__":
    main()
