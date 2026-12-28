#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Vérifie que chaque fichier de code commence par la ligne de licence du projet.

    python3 tools/check_licenses.py

Deux exceptions, d'après AGENTS.md et assets/logo/AGENTS.md :
- le code tiers, réuni dans un dossier third_party/, garde sa propre licence ;
- un fichier qui dessine le logo porte la mention du logo, jamais la ligne de licence.

Le code de sortie est 1 si une ligne manque.
"""
import pathlib
import subprocess
import sys

LICENSE = "SPDX-License-Identifier: MPL-2.0"
LOGO_NOTICE = "chaudavant logo. Not covered by the MPL"
THIRD_PARTY = "third_party"
CODE_SUFFIXES = {".c", ".h", ".cc", ".cpp", ".cxx", ".hpp", ".py", ".sh", ".cmake", ".yml", ".yaml"}
CODE_NAMES = {"CMakeLists.txt"}
# La ligne suit parfois un shebang ou l'ouverture d'un commentaire.
FIRST_LINES = 5

root = pathlib.Path(__file__).resolve().parent.parent
# Les fichiers suivis et les nouveaux, sans ceux que .gitignore écarte.
listing = subprocess.run(["git", "ls-files", "-z", "--cached", "--others", "--exclude-standard"],
                         cwd=root, capture_output=True, check=True, text=True).stdout
paths = [pathlib.Path(name) for name in listing.split("\0") if name]
code = [path for path in paths
        if (path.suffix in CODE_SUFFIXES or path.name in CODE_NAMES)
        and THIRD_PARTY not in path.parts and (root / path).is_file()]

missing = []
for path in code:
    start = (root / path).read_text(encoding="utf-8", errors="replace").splitlines()[:FIRST_LINES]
    if not any(LICENSE in line or LOGO_NOTICE in line for line in start):
        missing.append(path)

print(f"{len(code)} fichiers de code contrôlés.")
for path in missing:
    print(f"ERREUR : {path} : il manque « {LICENSE} » au début")
sys.exit(1 if missing else 0)
