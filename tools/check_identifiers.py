#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Contrôle les identifiants des besoins et des hypothèses.

    python3 tools/check_identifiers.py
    python3 tools/check_identifiers.py --expect IDENTIFIANT=ÉTAT ...

Tout est lu dans specs/ : les thèmes, les identifiants, le lieu de vérification de
chaque besoin et les identifiants retirés. La seule liste à tenir est
tools/not_yet_tested.txt, les besoins qui attendent leur test.

Le code de sortie est 1 si une erreur est trouvée. Le script affiche aussi le prochain
numéro libre de chaque thème, en comptant les identifiants retirés.

Avec --expect, il vérifie en plus qu'il voit chaque identifiant dans l'état annoncé. On s'en
sert après un changement dans specs/, car un besoin mal mis en forme peut passer inaperçu :

    untested   vérifié sur l'hôte, sans test
    tested     vérifié sur l'hôte, avec un test
    not-host   non vérifié sur l'hôte, sans test sur l'hôte
    retired    inscrit dans retired.md et absent des besoins
"""
import argparse
import pathlib
import re
import sys

REQUIREMENT_FILES = ("specs/requirements.md", "specs/ux.md")
RETIRED_FILE = "specs/retired.md"
NOT_YET_FILE = "tools/not_yet_tested.txt"
# Seuls les tests sur l'hôte comptent : un essai sur le banc ne remplace pas un test unitaire.
HOST_TESTS = "test/host"

HYPOTHESIS_THEME = "HYP"
STATES = {
    "untested": "vérifié sur l'hôte, sans test",
    "tested": "vérifié sur l'hôte, avec un test",
    "not-host": "non vérifié sur l'hôte, sans test sur l'hôte",
    "retired": "retiré",
}
PLACES = {"hôte", "banc", "humain", "aucune"}
CODE_SUFFIXES = {".c", ".h", ".cc", ".cpp", ".cxx", ".hpp", ".py", ".sh"}
SKIPPED_FOLDERS = re.compile(r"\..*|build(-.*)?|managed_components|specs|docs")


def without_code_blocks(text):
    """Retire les blocs de code : ils contiennent les exemples de format."""
    return re.sub(r"^```.*?^```[^\n]*$", "", text, flags=re.M | re.S)


def read_themes(text):
    """Les thèmes du tableau « Thèmes »."""
    return re.findall(r"^\|\s*`([A-Z]{3})`\s*\|", text, re.M)


def read_entries(text):
    """Les couples (titre, contenu) des sections dont le titre ressemble à un identifiant."""
    sections = re.split(r"^(#{1,6} .*)$", text, flags=re.M)
    return [(title.strip(), body)
            for title, body in zip(sections[1::2], sections[2::2])
            if re.match(r"#+ +[A-Za-z]+[-_]\d", title)]


def read_places(body):
    """Les lieux de vérification cités par un besoin, ou un ensemble vide."""
    field = re.search(r"^\*\*Vérification\s*:\*\*(.*?)(?:\n\s*\n|\Z)", body, re.M | re.S)
    return PLACES & set(re.findall(r"\w+", field[1].lower())) if field else set()


def read_retired(text):
    return re.findall(r"^\|\s*`?([A-Z]{3}-\d\d)`?\s*\|", text, re.M)


def cited_identifiers(text, themes):
    """Les identifiants cités, écrits avec un tiret ou, dans un nom, avec un souligné."""
    if not themes:
        return set()
    pattern = rf"(?<![A-Za-z0-9])({'|'.join(sorted(themes))})[-_](\d\d)(?!\d)"
    return {f"{theme}-{number}" for theme, number in re.findall(pattern, text)}


def test_names(text):
    """Les noms des fonctions de test, sans celles qui sont en commentaire."""
    text = re.sub(r"/\*.*?\*/|//[^\n]*", " ", text, flags=re.S)
    return re.findall(r"\btest_\w+(?=\s*\()", text)


def code_files(folder):
    """Les fichiers de code du projet, hors dossiers cachés, compilés ou tiers."""
    for path in sorted(folder.iterdir()) if folder.is_dir() else ():
        if path.is_dir():
            if not SKIPPED_FOLDERS.fullmatch(path.name):
                yield from code_files(path)
        elif path.suffix in CODE_SUFFIXES:
            yield path


def duplicates(items):
    return sorted({item for item in items if items.count(item) > 1})


def observed_state(identifier, live, retired, host, tested):
    """Ce que le script voit d'un identifiant : un état de STATES, ou une phrase."""
    if identifier in live and identifier in retired:
        return "à la fois défini et retiré"
    if identifier in retired:
        return "retired"
    if identifier not in live:
        return "introuvable"
    if identifier in host:
        return "tested" if identifier in tested else "untested"
    return "non vérifié sur l'hôte, mais avec un test" if identifier in tested else "not-host"


def check(root, expected=()):
    """Renvoie (erreurs, lignes du bilan). `expected` contient des couples (identifiant, état)."""
    errors = []

    def read(name):
        return (root / name).read_text(encoding="utf-8")

    # Identifiants définis
    themes, live, host = [], [], set()
    for name in REQUIREMENT_FILES:
        text = without_code_blocks(read(name))
        file_themes = read_themes(text)
        themes += file_themes
        for title, body in read_entries(text):
            match = re.match(r"### (([A-Z]{3})-\d\d) ", title)
            if not match:
                errors.append(f"{name} : identifiant mal formé dans « {title} »")
                continue
            identifier, theme = match[1], match[2]
            live.append(identifier)
            if theme not in file_themes:
                errors.append(f"{identifier} : le thème {theme} n'est pas déclaré dans {name}")
            if theme == HYPOTHESIS_THEME:
                continue
            places = read_places(body)
            if not places:
                errors.append(f"{identifier} : pas de lieu de vérification reconnu "
                              f"({', '.join(sorted(PLACES))})")
            if "hôte" in places:
                host.add(identifier)
    if not live:
        errors.append("aucun identifiant trouvé dans " + " ni ".join(REQUIREMENT_FILES))

    retired = read_retired(without_code_blocks(read(RETIRED_FILE)))
    errors += [f"thème {t} : déclaré deux fois" for t in duplicates(themes)]
    errors += [f"{i} : défini deux fois" for i in duplicates(live)]
    errors += [f"{i} : retiré deux fois" for i in duplicates(retired)]
    errors += [f"{i} : retiré, mais réutilisé" for i in sorted(set(live) & set(retired))]
    known_themes = set(themes) | {i[:3] for i in live + retired}

    # Citations dans le code et les tests
    tested = set()
    for path in code_files(root):
        name = path.relative_to(root).as_posix()
        text = path.read_text(encoding="utf-8", errors="replace")
        cited = cited_identifiers(text, known_themes)
        errors += [f"{i} : retiré, mais encore cité dans {name}"
                   for i in sorted(cited & set(retired))]
        errors += [f"{i} : cité dans {name}, mais défini nulle part"
                   for i in sorted(cited - set(retired) - set(live))]
        if name.startswith(HOST_TESTS + "/"):
            tested |= cited_identifiers("\n".join(test_names(text)), known_themes)

    # Besoins vérifiés sur l'hôte
    waiting = []
    for number, line in enumerate(read(NOT_YET_FILE).splitlines(), 1):
        if not line.strip() or line.startswith("#"):
            continue
        match = re.fullmatch(r"([A-Z]{3}-\d\d)\s+#\d+\s*", line)
        if match:
            waiting.append(match[1])
        else:
            errors.append(f"{NOT_YET_FILE}, ligne {number} : attendu « identifiant #ticket »")
    errors += [f"{i} : deux fois dans {NOT_YET_FILE}" for i in duplicates(waiting)]
    waiting = set(waiting)
    errors += [f"{i} : vérifié sur l'hôte, mais sans test dans {HOST_TESTS}/ ni ligne dans "
               f"{NOT_YET_FILE}" for i in sorted(host - tested - waiting)]
    errors += [f"{i} : a un test, à retirer de {NOT_YET_FILE}"
               for i in sorted(host & tested & waiting)]
    errors += [f"{i} : dans {NOT_YET_FILE}, mais n'est pas un besoin vérifié sur l'hôte"
               for i in sorted(waiting - host)]

    # États annoncés
    seen = []
    for identifier, state in expected:
        observed = observed_state(identifier, live, retired, host, tested)
        if observed == state:
            seen.append(f"Vu : {identifier}, {STATES[state]}.")
        else:
            errors.append(f"{identifier} : attendu « {STATES[state]} », "
                          f"vu « {STATES.get(observed, observed)} »")

    # Bilan
    numbers = {theme: 0 for theme in themes}
    for identifier in live + retired:
        theme, number = identifier.split("-")
        numbers[theme] = max(numbers.get(theme, 0), int(number))
    report = [
        f"{len(set(live))} identifiants définis, {len(set(retired))} retirés.",
        f"{len(host)} besoins vérifiés sur l'hôte : {len(host & tested)} testés, "
        f"{len(host & waiting - tested)} en attente de leur test.",
        "Prochains numéros libres : "
        + ", ".join(f"{theme}-{last + 1:02d}" for theme, last in numbers.items()),
    ]
    return errors, report + seen


def expectation(text):
    """Lit un argument de --expect, de la forme IDENTIFIANT=ÉTAT."""
    identifier, _, state = text.partition("=")
    if not re.fullmatch(r"[A-Z]{3}-\d\d", identifier) or state not in STATES:
        raise argparse.ArgumentTypeError(
            f"« {text} » : attendu IDENTIFIANT=ÉTAT, avec un état parmi {', '.join(STATES)}")
    return identifier, state


def main():
    parser = argparse.ArgumentParser(
        description="Contrôle les identifiants des besoins et des hypothèses.")
    parser.add_argument("--root", type=pathlib.Path, help="racine du dépôt à contrôler",
                        default=pathlib.Path(__file__).resolve().parent.parent)
    parser.add_argument("--expect", nargs="+", default=[], type=expectation,
                        metavar="IDENTIFIANT=ÉTAT",
                        help="vérifie l'état vu par le script : " + ", ".join(STATES))
    arguments = parser.parse_args()
    errors, report = check(arguments.root, arguments.expect)
    print("\n".join(report))
    for error in errors:
        print("ERREUR :", error)
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
