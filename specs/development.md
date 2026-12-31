# Règles de développement

Ce document porte les règles stables : elles restent vraies quand on remplace un composant
ou un élément matériel. La solution du moment est décrite dans [design.md](design.md), et les tests
dans [testing.md](testing.md).

## ESP-IDF

- Le firmware est développé avec ESP-IDF 6, en C ou en C++.
- Le code, les exemples et la documentation d'ESP-IDF, FreeRTOS compris, sont dans
  `$IDF_PATH`. On y cherche avant d'aller sur le web.

## Logique et état

Le principe est « forte cohésion, faible couplage ». La logique et l'état ne sont pas
éparpillés dans les composants.

- La logique est faite de fonctions pures, sauf la fonction de transition, qui modifie l'état sur place. Elle ne dépend ni
  d'ESP-IDF ni du matériel.
  L'heure et les événements lui sont fournis de l'extérieur.
- L'état d'application est unique, dans une structure découpée par domaine. Seule
  la fonction de transition le modifie, en réponse à une action. Celles des autres tâches viennent de la file, celles de
  la boucle principale [n'y passent pas](design.md#tâches-et-synchronisation).
- Une donnée va dans l'état d'application si on l'affiche, si on l'enregistre ou si une
  transition en dépend. Sinon, elle reste privée dans son composant. Exemple : le nom d'une
  plage est dans l'état d'application, le délai d'attente du Bluetooth reste dans son composant.
- Un composant technique signale un changement par une action. Il ne modifie jamais
  l'état d'application.
- On n'enregistre pas dans l'état ce qui se calcule d'après lui.
- L'écran se dessine à partir de la vue, que calcule une fonction pure d'après l'état. Le dessin ne contient aucune règle du produit et
  n'écrit rien dans l'état. Voir [state_machine.md](state_machine.md#la-vue).
- Le dessin produit une image en mémoire, sans ESP-IDF ni matériel. Le même code donne ainsi les
  [écrans de référence](testing.md#les-écrans-de-référence) sur l'hôte.
- Aucune variable globale modifiable n'est partagée entre composants.
- Le matériel et l'écran passent par une interface courte, pour changer l'UX ou un élément
  matériel sans toucher à la logique.
- Les valeurs ajustables (durées, seuils, pas) sont dans des tables de constantes, séparées
  de la logique.
- Pour synchroniser deux composants, on utilise un état constaté, comme « dessin terminé »,
  ou une file filtrée, jamais un délai arbitraire.

## Bogues et régressions

- Une petite correction à faible risque se fait tout de suite.
- Avant une correction qui demande un refactoring, la session propose de commiter l'état
  actuel, pour pouvoir revenir en arrière.
- Une régression temporaire est acceptable pendant la mise au point de l'UX, avec l'accord
  du mainteneur. Le test est désactivé, avec un message qui cite le ticket chargé de le
  réactiver. Il n'est jamais supprimé en silence, et la CI reste verte.
- Pour les autres besoins, aucune régression n'est acceptée par défaut.
- Dans le doute, on en discute.
- Ajouter une trace de diagnostic pour un incident, c'est aussi créer le ticket
  qui la retirera.

## Avant une PR

- Les tests sur l'hôte passent, ainsi que `tools/check_identifiers.py` et
  `tools/check_licenses.py`. GitHub les relance sur chaque PR.
- Si la PR touche au firmware principal, la session cloud le compile avant d'ouvrir ou de
  mettre à jour la PR, et note le résultat dans la PR. La CI ne compile pas le firmware.
