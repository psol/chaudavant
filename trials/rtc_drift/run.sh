#!/bin/bash
# SPDX-License-Identifier: MPL-2.0
# Finds or installs esptool, then runs trial.py. usage: run.sh start | night | finish
cd "$(dirname "$0")" || exit 1
for python in .venv/bin/python "$HOME"/.espressif/python_env/*/bin/python \
              "$HOME"/.espressif/tools/python/*/venv/bin/python; do
    if [ -x "$python" ] && "$python" -c "import esptool, serial" 2>/dev/null; then
        exec "$python" trial.py "$@"
    fi
done
echo "Installation d'esptool dans ce dossier, une seule fois..."
python3 -m venv .venv && .venv/bin/python -m pip install --quiet esptool pyserial || {
    echo "ARRÊT : esptool n'a pas pu être installé."
    exit 1
}
exec .venv/bin/python trial.py "$@"
