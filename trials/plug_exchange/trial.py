#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Pilote l'essai plug_exchange depuis le Mac. Demande pyserial, fourni avec ESP-IDF.

    trial.py setup <port> <fin du nom de la prise>   # Met cette prise en service.
    trial.py auto <port>       # La suite de l'essai, sans personne. Environ 35 minutes.
    trial.py paper <port>      # Mémoire et vitesse du M5Paper, sans personne. Environ 15 minutes.
    trial.py state <port>      # L'état en flash et la commande slots, avec 20 arrêts brusques. Environ 10 minutes.
    trial.py lost <port> <fin du nom de la prise>    # Abîme l'état en flash, puis remet la prise en service.
    trial.py listen <port> <secondes> [commande ...] # Envoie des commandes, puis écoute.

Tout ce que la carte affiche est ajouté à journal.log, à côté de ce script.
"""
import pathlib
import random
import re
import sys
import time

import serial

LOG = pathlib.Path(__file__).resolve().parent / "journal.log"
SHOWN = ("JOURNAL", "EXCHANGE", "CORRECT", "ABANDONED", "CLOCK", "MEMORY", "SPEED", "SHOW", "WEB", "FAILED", "Guru", "plug_exchange", "Étape", "Échec",
         "Mise en service", "Prise", "Le WiFi", "Le contrôleur", "STATE", "SAVED", "C'est fait", "Refusé", "Rien n'est", "1 :", "2 :", "3 :", "4 :", "5 :")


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
            rest = self.buffer.decode(errors="replace")
            if until == "Nom : " and until in rest:  # Une question attend sa réponse sur la même ligne.
                return rest
        return None

    def send(self, command, seconds=2, until=None):
        self.log.write(f"\n### {time.strftime('%H:%M:%S')} {command}\n".encode())
        print(f"{time.strftime('%H:%M:%S')} > {command}", flush=True)
        self.port.write(command.encode() + b"\n")
        return self.listen(seconds, until)

    def reset(self):
        """Arrête la carte net, à n'importe quel moment d'une écriture, puis la redémarre. Le M5Paper a une batterie : débrancher l'USB
        ne l'arrête pas."""
        self.port.rts = True
        time.sleep(0.1)
        self.port.rts = False

    def started(self):
        """Attend la fin du démarrage. Rend la ligne qui dit si l'état a été lu."""
        state = self.listen(30, "STATE")
        self.listen(30, "last contact")
        return state

    def slots(self, command="slots", name=None):
        """Rend le texte affiché par la commande, liste comprise."""
        mark = len(self.log_text())
        self.send(command, 140, "Nom : " if name else "1 : ")  # Un échange peut être en cours.
        if name:
            self.send(name, 10, "1 : ")
        self.listen(2)
        return self.log_text()[mark:]

    def slots_refused(self):
        mark = len(self.log_text())
        self.send("slots", 140, "Le contrôleur est occupé")
        return self.log_text()[mark:]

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
    board.send(f"plan {first} {second}", 30)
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


def state(board):
    failures = []

    def check(what, passed):
        print("CHECK", "ok    " if passed else "FAILED", what, flush=True)
        if not passed:
            failures.append(what)

    text = board.slots("slots add 14:00 15:30", "Été indien")
    check("add, with accents", "C'est fait" in text and re.search(r"\d : Été indien, de 14:00 à 15:30", text))
    if failures:  # La suite change cette plage.
        return
    number = re.findall(r"(\d) : Été indien", text)[-1]
    check("same name refused", "porte déjà ce nom" in board.slots("slots add 16:00 17:00", "Été indien"))
    check("wide name refused", "ne peut pas montrer" in board.slots("slots add 16:00 17:00", "Mmmmmmmmmmmmmmmmmmmm"))
    check("bad hours refused", "Refusé : la plage va" in board.slots("slots add 16:00 16:05", "Musique"))

    board.send("plug wifi on", 140, "Le WiFi")
    check("other mode refused", "Le contrôleur est occupé" in board.slots_refused())
    board.send("plug wifi off", 60, "Le WiFi")
    board.listen(20)

    old, before, after = "Été indien", 0, 0
    for cut in range(20):
        new = f"Essai {cut}"
        board.send(f"slots rename {number}", 140, "Nom : ")
        board.port.write(new.encode() + b"\n")
        time.sleep(random.uniform(0, 0.4))  # Un enregistrement suit aussitôt le nom, d'autres suivent avec l'échange.
        board.reset()
        line = board.started() or "nothing"
        found = re.findall(rf"^\W*{number} : (.+), de 14:00 à 15:30", board.slots(), re.M)
        name = found[-1] if found else None
        check(f"cut {cut}: {line}, {name}", line.endswith("STATE read") and name in (old, new))
        before, after = before + (name == old), after + (name == new)
        old = name or old
    print(f"Arrêts : {before} avant l'enregistrement, {after} après")
    check("removed", "C'est fait" in board.slots(f"slots remove {number}"))
    board.send("clock")
    print("Fin,", len(failures), "échec(s)", failures)


def lost(board, name):
    def check(what, passed):
        print("CHECK", "ok    " if passed else "FAILED", what, flush=True)

    def without_plug():
        return board.send("plug wifi on", 10, "Aucune prise n'est en service") is not None

    mark = len(board.log_text())
    board.send("spoil", 1)
    check("unreadable", (board.started() or "").endswith("STATE UNREADABLE"))
    check("example slots", "1 : Félix, de 7:00 à 8:00" in board.slots())
    check("noted in the journal", "état enregistré en flash illisible" in board.log_text()[mark:])
    check("no plug", without_plug())
    board.send("restart", 1)
    check("read again", (board.started() or "").endswith("STATE read"))
    check("still no plug", without_plug())
    setup(board, name)
    board.send("restart", 1)
    board.started()
    board.listen(10)
    check("plug kept", not without_plug())
    board.send("plug wifi off", 60, "Le WiFi")


def paper(board):
    board.send("restart", 30)  # Les mesures se font au démarrage.
    board.send("plan 9:00-10:00 11:00-12:00", 30)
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
    if len(sys.argv) < 3 or sys.argv[1] not in ("setup", "auto", "paper", "state", "lost", "listen") or (sys.argv[1] not in ("auto", "paper", "state") and len(sys.argv) < 4):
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
        elif sys.argv[1] == "state":
            state(board)
        elif sys.argv[1] == "lost":
            lost(board, sys.argv[3])
        else:
            for command in sys.argv[4:]:
                board.send(command)
            board.listen(float(sys.argv[3]))


if __name__ == "__main__":
    main()
