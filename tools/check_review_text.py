#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Contrôle qu'un texte à relire n'oublie aucun changement des documents.

    python3 tools/check_review_text.py FICHIER
    python3 tools/check_review_text.py FICHIER --base COMMIT

L'agent rédige FICHIER, hors du dépôt. Le script le compare aux changements des fichiers Markdown et
liste ce qui manque :

- un besoin ou une hypothèse, nouveau ou modifié, qui n'y est pas en entier, dans son texte actuel ;
- une ligne ajoutée ou modifiée ailleurs ;
- le titre d'une section supprimée, ou un passage supprimé sans remplacement ;
- le nom d'un fichier Markdown modifié.

Il affiche aussi « À VÉRIFIER » devant une ligne retirée qui ressemble peu à ce qui la remplace : l'agent
décide s'il faut la citer. La mise en page ne compte pas. Un simple renvoi vers un nouvel identifiant n'est pas exigé. Le code de
sortie est 1 s'il manque quelque chose. Le script ne juge pas les commentaires de l'agent.
"""
import argparse
import os
import pathlib
import re
import subprocess
import sys

IDENTIFIER = re.compile(r"\b[A-Z]{3}-\d\d\b")


def git(*arguments, check=True):
    return subprocess.run(["git", "-c", "core.quotePath=false", *arguments], check=check,
                          capture_output=True, text=True).stdout


def flat(text):
    """Le texte sans mise en page : ni retour à la ligne, ni citation, ni niveau de titre."""
    return " ".join(re.sub(r"^((> ?)+|#+ )", "", text, flags=re.M).split())


def without_identifiers(text):
    return IDENTIFIER.sub("", flat(text))


def read_sections(text):
    """Les sections, sans leurs sous-sections : titre -> contenu, titre compris."""
    sections, title, fenced = {}, "", False
    for line in text.splitlines():
        fenced ^= line.startswith("```")
        if not fenced and re.match(r"#+ ", line):
            title = flat(line)
        sections[title] = sections.get(title, "") + line + "\n"
    return sections


def read_hunks(base, path):
    """Les morceaux de git diff : lignes retirées, lignes ajoutées."""
    hunks = []
    for line in git("diff", "-U0", "--no-ext-diff", "--no-renames", base, "--", path).splitlines():
        if line.startswith("@@"):
            hunks.append(([], []))
        elif hunks and line[0] in "+-" and flat(line[1:]):
            hunks[-1][line[0] == "+"].append(line[1:])
    return hunks


def removed_sections(old, new):
    after = read_sections(new)
    return flat(" ".join(text for title, text in read_sections(old).items() if title not in after))


def find_missing(old, new, hunks, review):
    """Ce que le texte à relire devrait contenir et ne contient pas."""
    before, after = read_sections(old), read_sections(new)
    missing = [f"section supprimée, non citée : {title}" for title in before
               if title not in after and title not in review]
    whole = ""
    for title, content in after.items():
        changed = without_identifiers(content) != without_identifiers(before.get(title, ""))
        if IDENTIFIER.match(title) and changed:
            whole += " " + flat(content)
            if flat(content) not in review:
                missing.append(f"besoin ou hypothèse absent, incomplet ou périmé : {title}")
    gone = removed_sections(old, new)
    old_masked = without_identifiers(old)
    for removed, added in hunks:
        for line in added:
            # Une ligne déjà présente avant a bougé, ou ne change que d'identifiant.
            if flat(line) not in review and flat(line) not in whole and \
                    without_identifiers(line) not in old_masked:
                missing.append(f"ligne ajoutée : {line.strip()}")
        for line in removed if not added else ():
            if flat(line) not in review and flat(line) not in gone and flat(line) not in flat(new):
                missing.append(f"ligne supprimée : {line.strip()}")
    return missing


def find_doubtful(hunks, review, gone):
    """Les lignes retirées dont presque aucun mot ne se retrouve dans ce qui les remplace."""
    doubtful = []
    for removed, added in hunks:
        kept = set(re.findall(r"\w{4,}", " ".join(added)))
        for line in removed if added else ():
            words = re.findall(r"\w{4,}", line)
            shared = sum(word in kept for word in words)
            if flat(line) not in review and flat(line) not in gone and shared * 2 < len(words):
                doubtful.append(line.strip())
    return doubtful


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("review", type=pathlib.Path)
    parser.add_argument("--base", default="HEAD")
    arguments = parser.parse_args()
    root = pathlib.Path(git("rev-parse", "--show-toplevel").strip())
    file = arguments.review.resolve()
    if file.is_relative_to(root):
        sys.exit("ERREUR : le texte à relire reste hors du dépôt, il ne se commite pas.")
    review = flat(file.read_text(encoding="utf-8"))
    os.chdir(root)

    untracked = git("ls-files", "--others", "--exclude-standard").splitlines()
    paths = git("diff", "--name-only", "--no-renames", arguments.base).splitlines() + untracked
    paths = sorted(path for path in paths if path.endswith(".md"))
    errors = 0
    for path in paths:
        document = pathlib.Path(path)
        new = document.read_text(encoding="utf-8") if document.exists() else ""
        old = "" if path in untracked else git("show", f"{arguments.base}:{path}", check=False)
        hunks = [([], new.splitlines())] if path in untracked else read_hunks(arguments.base, path)
        missing = find_missing(old, new, hunks, review)
        if path not in review:
            missing.insert(0, "fichier non cité")
        for entry in missing:
            print(f"ERREUR : {path} : {entry}")
        for line in find_doubtful(hunks, review, removed_sections(old, new)):
            print(f"À VÉRIFIER : {path} : passage remplacé ou supprimé : {line}")
        errors += len(missing)
    print(f"{len(paths)} documents modifiés, {errors} oubli(s) dans le texte à relire.")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
