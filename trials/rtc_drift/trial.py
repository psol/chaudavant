#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Runs the trial of the external RTC of the M5Paper. Called by run.sh, see README.md.

usage: trial.py start | night | finish
"""
import json
import statistics
import subprocess
import sys
import time
from pathlib import Path

import serial
from serial.tools import list_ports

HERE = Path(__file__).resolve().parent
FIRMWARE = HERE / "rtc_drift.bin"
RESULTS = HERE / "results.txt"
USB_BRIDGES = (0x1A86, 0x10C4)  # CH9102 et CP2104. Le Metro (0x303A) n'est jamais choisi.
EDGES = 15
TIMEOUT_S = 60


def stop(text):
    raise SystemExit("\nARRÊT : " + text)


def say(text):
    print(text, flush=True)
    with RESULTS.open("a") as file:
        file.write(text + "\n")


def find_port():
    ports = [port.device for port in list_ports.comports() if port.vid in USB_BRIDGES]
    if len(ports) != 1:
        stop("%d M5Paper trouvé(s) en USB, il en faut un. Vérifier le câble, puis recommencer."
             % len(ports))
    return ports[0]


def flash(port):
    print("Installation du firmware, environ 20 secondes...", flush=True)
    # 0x10000 : seulement l'application. La calibration du toucher reste en place.
    done = subprocess.run([sys.executable, "-m", "esptool", "--chip", "esp32", "-p", port, "-b",
                           "460800", "write_flash", "0x10000", str(FIRMWARE)])
    if done.returncode != 0:
        stop("le firmware n'est pas installé. Recommencer la même commande.")


def read_line(port, deadline):
    while time.time() < deadline:
        line = port.readline()
        if line:
            return time.time(), line.decode("utf-8", "replace").strip()
    stop("le M5Paper ne répond pas. Recommencer la même commande.")


def wait_for(port, prefixes):
    deadline = time.time() + TIMEOUT_S
    while True:
        _, line = read_line(port, deadline)
        if line.startswith("ERREUR"):
            stop(line)
        if line.startswith(prefixes):
            return line


def command(port, text):
    port.write((text + "\n").encode())
    # « sleep » finit par la veille : sa réponse est VEILLE.
    return wait_for(port, ("FAIT " + text, "VEILLE"))


def connect(name):
    port = serial.Serial(name, 115200, timeout=0.5)
    # Redémarrage : en veille profonde, le M5Paper est muet. L'horloge et les relevés n'en souffrent pas.
    port.dtr, port.rts = False, True
    time.sleep(0.1)
    port.rts = False
    port.reset_input_buffer()
    wait_for(port, "PRET")
    return port


def computer_error():
    try:
        return subprocess.run(["sntp", "time.apple.com"], capture_output=True, text=True,
                              timeout=20).stdout.strip()
    except (OSError, subprocess.TimeoutExpired) as error:
        return "inconnu, %s" % error


def measure(port, step):
    print("Comparaison des horloges, environ 20 secondes...", flush=True)
    offsets, reliable = [], True
    deadline = time.time() + TIMEOUT_S
    while len(offsets) < EDGES:
        now, line = read_line(port, deadline)
        if line.startswith("SECONDE"):
            _, seconds, state = line.split()
            offsets.append((int(seconds) - now) * 1000)
            reliable = reliable and state == "ok"
    result = {"step": step, "time": round(now, 3), "gap_ms": round(statistics.median(offsets), 1),
              "spread_ms": round(max(offsets) - min(offsets), 1), "reliable": reliable,
              "computer_error": computer_error()}
    say("MESURE " + json.dumps(result, ensure_ascii=False))
    return result


def previous(steps):
    lines = RESULTS.read_text().splitlines() if RESULTS.exists() else []
    found = [json.loads(line[7:]) for line in lines if line.startswith("MESURE ")]
    # Une commande recommencée ne se compare pas à elle-même.
    found = [measure for measure in found if measure["step"] in steps]
    if not found:
        stop("aucune mesure de départ dans %s. Commencer par « start »." % RESULTS)
    return found[-1]


def print_drift(before, after, state):
    hours = (after["time"] - before["time"]) / 3600
    drift = (after["gap_ms"] - before["gap_ms"]) / 1000
    say("RÉSULTAT, contrôleur %s : %+.2f s en %.1f h, soit %+.2f s par jour. Heure %s."
        % (state, drift, hours, drift * 24 / hours,
           "fiable" if after["reliable"] else "ANNONCÉE NON FIABLE"))


def save_records(port):
    port.write(b"log\n")
    count = 0
    while True:
        _, line = read_line(port, time.time() + TIMEOUT_S)
        if line.startswith("RELEVE "):
            count += 1
            say(line)
        if line == "FIN":
            break
    wait_for(port, "FAIT log")
    return count


def start(name):
    if RESULTS.exists():
        RESULTS.rename(RESULTS.with_name("results-%d.txt" % time.time()))
    flash(name)
    port = connect(name)
    time.sleep(1 - time.time() % 1)
    command(port, "set %d" % round(time.time()))
    if not measure(port, "start")["reliable"]:
        stop("l'horloge RTC annonce une heure non fiable, juste après son réglage.")
    command(port, "off")
    if save_records(port) != 1:
        stop("le premier relevé n'est pas enregistré.")
    print("\nC'EST LANCÉ. Débrancher le M5Paper, maintenant ou plus tard : il s'éteint et travaille seul.\n"
          "Le rebrancher au Mac après 24 heures ou plus, puis lancer « night » ou « finish ».")


def night(name):
    before = previous(("start",))
    port = connect(name)
    print_drift(before, measure(port, "night"), "éteint")
    save_records(port)
    command(port, "sleep")
    print("\nC'EST LANCÉ. Laisser le M5Paper branché, au Mac ou à un chargeur, puis lancer « finish ».")


def finish(name):
    before = previous(("start", "night"))
    port = connect(name)
    print_drift(before, measure(port, "finish"),
                "éteint" if before["step"] == "start" else "en veille profonde")
    save_records(port)
    command(port, "stop")
    print("\nFINI. Tout est dans %s" % RESULTS)


if __name__ == "__main__":
    STEPS = {"start": start, "night": night, "finish": finish}
    if len(sys.argv) != 2 or sys.argv[1] not in STEPS:
        stop("écrire start, night ou finish.")
    STEPS[sys.argv[1]](find_port())
