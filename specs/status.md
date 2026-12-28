# État de l'extraction du brief

Ce rapport sert à valider que [brief.md](brief.md) est entièrement repris, ou écarté exprès.

- **Étape 1 :** les règles de travail, jusqu'à la section « Tâches à créer ».
- **Étape 2 :** les besoins, l'UX, la conception et les tests, à partir de
  [cette section](#étape-2--besoins-et-conception).

## Étape 1 : règles de travail

**Statut : approuvé par le mainteneur.** Les règles sont dans les fichiers cités plus bas.
Ce rapport garde le classement et les raisons.
Source : les 40 consignes du tableau de [brief.md](brief.md), numérotées ici dans l'ordre
du tableau. Ces numéros ne servent qu'à la discussion, ce ne sont pas des identifiants
de besoins.

Bilan : 13 à garder, 19 à adapter, 6 à abandonner, 2 pour plus tard. Une fois fusionnées,
les 32 consignes retenues donnent 21 règles.

## Classement

### A. Documentation et traçabilité

| N° | Consigne | Avis | Raison |
|---|---|---|---|
| 1 | Séparer besoins, solution et décisions | Garder | Fonde l'organisation de `specs`. |
| 2 | Identifiants stables | Adapter | Format `PLG-01`. Citation obligatoire dans le nom des tests, utile dans les commits, facultative dans le code. |
| 3 | Journal des identifiants retirés | Adapter | Règle C. Journal dans `specs/retired.md`, contrôlé par un script que GitHub exécute sur les PR. |
| 4 | Ni historique ni dates dans les besoins | Garder | Git conserve déjà l'historique. |
| 5 | Documentation de solution à jour | Adapter | Règle D, avec 10. Déjà dans `AGENTS.md`, à ne pas répéter. |
| 6 | Pas de modification d'un document de référence sans accord | Adapter | Règle E. |
| 7 | « À trancher par un essai » réservé aux vraies inconnues | Adapter | Règle F, avec 20 et 21. |

### B. Plans de travail

| N° | Consigne | Avis | Raison |
|---|---|---|---|
| 8 | Aucune connaissance durable dans un plan | Adapter | Règle G, avec 39. Il n'y a plus de plan : les connaissances durables vont dans `specs`. |
| 9 | Étapes du plan renumérotées sans trou | Abandonner | Sans objet : les tâches sont des tickets GitHub, au numéro stable. |
| 10 | Un commit cohérent par sujet | Adapter | Règle D, avec 5. |
| 11 | Séparer analyse et implémentation | Adapter | Une session d'analyse ne modifie pas le code, mais elle met à jour la documentation. |
| 12 | Documenter les options écartées | Adapter | Règle H, noter les vrais choix, pas chaque micro-décision. |

### C. Tests et qualité

| N° | Consigne | Avis | Raison |
|---|---|---|---|
| 13 | Un test pour tout bogue testable sans matériel | Garder | Règle I, avec 17. |
| 14 | Couverture des besoins vérifiée automatiquement | Adapter | Règle C, avec 3. Limitée aux besoins testables sur l'hôte et au firmware principal. |
| 15 | Vérifier l'existant avant de tester | Adapter | Règle J, avec 23. |
| 16 | Logique délicate dans une fonction pure | Garder | Règle K, avec 28, 30 et 33. |
| 17 | Tests d'abord sur les logiques risquées | Garder | Règle I, avec 13 : écrire les tests d'abord, seulement avant un changement risqué. |
| 18 | Régression de test temporairement acceptée | Garder | Règle L, avec 19. Mettre au point l'UX demande souvent des régressions temporaires. |
| 19 | Ne jamais commiter un comportement incorrect | Adapter | Règle L, avec 18. Irréalisable telle quelle : c'est une affaire de jugement. |
| 20 | Tester plutôt que déduire | Adapter | Règle F, avec 7 et 21. « Quand c'est rapide » est essentiel. |
| 21 | Gain mesuré avant toute complexité | Adapter | Règle F, avec 7 et 20. Trop dur pour un projet maker : on ne peut pas tout mesurer. |

### D. Essais et validation

| N° | Consigne | Avis | Raison |
|---|---|---|---|
| 22 | Annoncer l'observation, une étape à la fois | Garder | Deviendra une skill sur les essais manuels. |
| 23 | Ne pas retester, regrouper les manipulations | Adapter | Règle J, avec 15. |
| 24 | Délais réductibles, réglages ajustables | Plus tard | À reprendre avec la conception du firmware et du banc de test. |
| 25 | Rigueur proportionnée au contexte | Abandonner | Invérifiable. Son effet concret est dans 14. |
| 26 | Documenter un cas impossible à tester | Garder | Rend l'écart visible. |
| 27 | Séparer tests techniques et tests d'usage | Abandonner | Remplacée par la règle J, qui répartit les tests entre l'hôte, le banc et l'humain. |

### E. Architecture et code

| N° | Consigne | Avis | Raison |
|---|---|---|---|
| 28 | Architecture modulaire si la solution est incertaine | Adapter | Règle K, avec 16, 30 et 33. Raisons : la testabilité d'abord, puis l'évolution de l'UX. |
| 29 | État constaté plutôt que délai arbitraire | Garder | Écran lent et prise distante : le cas sera fréquent. |
| 30 | Pas d'état partagé modifié par plusieurs composants | Garder | Règle K, avec 16, 28 et 33. Il s'agit de composants logiciels. |
| 31 | Diagrammes en texte | Garder | GitHub affiche Mermaid. |
| 32 | Code en anglais, documentation en français | Adapter | Specs et commentaires en français ; noms dans le code, `AGENTS.md`, skills, README et commits en anglais. |
| 33 | Constantes séparées de la logique | Garder | Règle K, avec 16, 28 et 30. |

### F. Git, outillage et conduite de projet

| N° | Consigne | Avis | Raison |
|---|---|---|---|
| 34 | Fusion selon la granularité des commits | Abandonner | Le mainteneur fait les fusions et en parle dans le fil. |
| 35 | Vérifier avant une opération destructive | Abandonner | Même raison que 34. |
| 36 | Périmètre strict sur une machine tierce | Adapter | La session Mac ne voit pas le dépôt : la règle figure dans la consigne que la session cloud lui transmet. |
| 37 | Critères validés avant une comparaison | Abandonner | Trop contraignante : généralise une demande particulière. |
| 38 | Capacité de l'agent selon la tâche | Plus tard | Sans objet tant qu'aucun agent n'est défini. |
| 39 | Transférer puis effacer les notes temporaires | Garder | Règle G, avec 8. |
| 40 | Planifier le retrait des traces de diagnostic | Adapter | Un ticket GitHub est créé quand on ajoute la trace. |

## Règles fusionnées

Les lettres ne servent qu'à la discussion.

- **C (3, 14). Identifiants contrôlés.** Un script, exécuté par GitHub sur chaque PR, échoue
  si un besoin testable sur l'hôte n'a pas de test, ou si un identifiant de `retired.md` est
  réutilisé ou encore cité dans le code. Le script s'écrit plus tard, dans son propre ticket.
- **D (5, 10). Un commit, un sujet complet.** Documentation comprise. Déjà dans `AGENTS.md`.
- **E (6). Accord sur les specs.** Le fond d'un changement des specs se discute
  d'abord dans le fil. La session montre ensuite le texte modifié et attend l'accord avant
  de commiter. Une correction de forme ou le résultat d'un essai s'écrit sans discussion
  préalable, mais se montre aussi avant le commit. La démarche est décrite dans une skill
  `specs`, que le mainteneur ou l'agent peut lancer.
- **F (7, 20, 21). Lever un doute au moindre coût.** Si un test s'écrit et
  s'exécute en quelques minutes, sans risque pour le matériel, on teste au lieu de discuter.
  S'il est long ou risqué, on s'appuie sur la documentation et on note l'hypothèse. Si le
  mainteneur peut trancher, on lui pose la question. Seul le reste attend un essai d'usage.
- **G (8, 39). Connaissances durables dans `specs`.** Ce qui est acquis dans un fil ou un
  ticket est reporté dans `specs`, qui devient la seule source.
- **H (12). Options écartées.** On note une option écartée, en une ou deux
  phrases, si la réexaminer coûterait nettement plus que lire la note : elle a demandé une
  recherche, un essai ou une vraie discussion. On ne note pas un nom, un détail local ou un
  choix qu'on referait sans hésiter.
- **I (13, 17). Tests des bogues et des changements risqués.** Un bogue testable sur l'hôte
  reçoit un test qui échoue sans la correction. Avant de modifier une logique risquée, on
  écrit d'abord les tests qui fixent le comportement voulu.
- **J (15, 23). Essais humains.** On ne demande à un humain que ce qu'une
  machine ne peut pas juger.
  - L'hôte vérifie la logique et les régressions, à chaque PR.
  - Le banc vérifie l'intégration avec la prise, les durées longues et les régressions sur
    la carte. Une vérification d'intégration ne se fait à la main que si elle est unique et
    plus courte que son automatisation.
  - Après un flash, la session Mac contrôle le démarrage dans le journal série. L'humain
    n'a rien à vérifier.
  - L'humain juge l'utilisabilité de ce qui vient de changer.
  - Avant un essai, la session liste ce qui est déjà prouvé et l'exclut. Elle ne teste
    qu'une valeur représentative par comportement, et regroupe les manipulations.
  - Une crainte de régression donne d'abord un test automatique. À défaut, la session peut
    proposer de refaire un test déjà prouvé, avec sa raison en une ligne ; le mainteneur
    accepte ou non.
- **K (16, 28, 30, 33). Logique et état au centre.** Forte cohésion, faible
  couplage : la logique et l'état ne sont pas éparpillés.
  - La logique est faite de fonctions pures, sans dépendance au matériel, testées sur l'hôte.
  - L'état d'application est unique, dans une structure découpée par domaine. Seule
    la fonction de transition le modifie, en réponse à une action de la file. L'écran le
    lit et n'écrit rien.
  - Une donnée va dans cet état si on l'affiche, si on l'enregistre ou si une
    transition en dépend. Sinon, elle reste privée dans son composant.
  - Aucune variable globale modifiable n'est partagée.
  - Le matériel et l'écran passent par une interface courte, pour changer l'UX sans toucher
    à la logique.
  - Les valeurs ajustables sont dans des tables de constantes.
- **L (18, 19). Bogues et régressions.**
  - Une petite correction à faible risque se fait tout de suite.
  - Avant une correction qui demande un refactoring, la session propose de commiter l'état
    actuel, pour pouvoir revenir en arrière.
  - Une régression temporaire est acceptable pendant la mise au point de l'UX, après accord.
    Le test est désactivé avec un message qui cite le ticket chargé de le réactiver. Il
    n'est jamais supprimé en silence, et la CI reste verte.
  - Pour les autres besoins, aucune régression par défaut.
  - Dans le doute, on en discute.

## Manques et contradictions

Questions posées au mainteneur une à la fois.

1. **Langue. Tranchée.** Les specs et les commentaires du code sont en français. Les noms
   dans le code, `AGENTS.md`, les skills, le README et les commits sont en anglais.
2. **Identifiants. Tranchée.** Trois lettres majuscules pour le thème, un tiret, un numéro
   propre au thème : `PLG-01`. Un besoin garde son identifiant s'il change de section.
   Dans un nom de test : `test_PLG_01_…`.
3. **Dossier `specs`. Tranchée.** Chaque fichier est créé dès
   maintenant avec son rôle et le format de ses entrées, sans contenu produit.
   - `requirements.md` : les besoins, hors UX, au format Volere réduit : description,
     justification, critère de satisfaction, vérification.
   - `ux.md` : les besoins d'affichage et d'interaction, mis à jour souvent, et les
     hypothèses à lever par des essais. Un thème d'identifiants n'est que dans un seul
     des deux fichiers.
     Une hypothèse porte un identifiant `HYP-01`.
     Une fois levée, elle passe dans `retired.md` avec sa conclusion et, si elle est
     confirmée, le besoin qui en découle.
   - `design.md` : la solution actuelle (matériel, composants, états, échanges avec la prise), les
     décisions, les options écartées et leur raison. Il évolue avec le produit.
   - `retired.md` : les identifiants retirés, leur libellé, la date et leur remplaçant.
   - `development.md` : les règles de développement (code, compilation), stables
     dans le temps. En cas de doute entre les deux : si la phrase reste vraie quand on
     remplace un composant ou un élément matériel, elle va ici ; sinon, dans `design.md`.
   - `testing.md` : ce qu'on teste où, les règles de test et les compromis acceptés.
   - `glossary.md` : le vocabulaire. Un composant est logiciel, au sens
     d'ESP-IDF ; le reste est un élément matériel.
   - `hardware.md` : ce que nos essais apprennent sur le matériel, en complément des
     fiches techniques. Plusieurs fichiers si nécessaire.
4. **Tâches. Tranchée.** Un ticket GitHub par tâche. Pas de fichier de plan dans le dépôt.
   Une connaissance durable ne reste pas dans un ticket : elle va dans `specs`.
5. **Pull requests. Tranchée.** Le code, les tests, les scripts et la CI passent par une PR.
   Les documents, relus dans la conversation, vont directement sur `main` à la demande
   du mainteneur. Il fait lui-même les fusions, sans squash.
6. **Compilation. Tranchée.** La session cloud compile le firmware principal avant d'ouvrir
   ou de mettre à jour une PR qui y touche, et note le résultat dans la PR.
7. **Essais. Tranchée.** La session note le constat et les vérifications que le correctif
   invaliderait, puis le mainteneur choisit de corriger tout de suite ou de finir la
   campagne.
8. **Transfert de firmware. Tranchée.** Une mise à jour n'écrit que
   l'application et garde les réglages enregistrés. Le fichier complet sert à la première
   installation ou quand les partitions changent.
   La région reste écrite en dur dans la commande du Mac. Le nom du bucket, qui ne doit
   pas figurer dans le dépôt, est lu dans le Trousseau avec la commande `security`,
   comme les clés.
9. **Sort du brief. Tranchée.** Il est supprimé quand tout son contenu est repris dans
   `specs` ou écarté avec l'accord du mainteneur. Ce rapport suit le même sort, au même
   moment. D'ici là, les deux restent : les besoins doivent encore en être extraits.

## Emplacement des règles

Chaque règle n'a qu'un seul emplacement, sauf J, partagée entre la
répartition des tests et la conduite d'un essai. Les
lettres et les numéros renvoient aux sections précédentes.

| Emplacement | Qui le lit | Règles |
|---|---|---|
| `AGENTS.md` | Toutes les sessions | 2, 11, 32, D, F, G, H ; carte de `specs`, tickets, PR |
| `specs/development.md` | Sessions qui écrivent du code | 29, 40, K, L ; compilation avant une PR |
| `specs/testing.md` | Sessions qui préparent, écrivent ou exécutent des tests | C, I, J (répartition) |
| Skill `specs` | Sessions qui modifient les specs | 1, 4, 31, E ; vie des identifiants et des hypothèses |
| Skill `manual-test` | Sessions qui guident un essai | 22, 26, J (conduite) ; bogue trouvé pendant un essai |
| Skill `firmware` | Sessions qui livrent un firmware | 36 ; brouillon du brief corrigé, consigne pour la session Mac |

`AGENTS.md` demande de lire `development.md` avant de coder, `testing.md` avant de tester,
et d'utiliser la skill `specs`
avant de modifier `specs`. Les fichiers `requirements.md`, `ux.md`, `design.md`,
`retired.md`, `hardware.md` et `glossary.md` sont créés avec leur rôle et le format de leurs entrées. Le
choix de l'état unique est la première décision notée dans `design.md`.

## Tâches à créer

Une tâche est un ticket GitHub, réalisé une fois par un agent. Ce qui se répète est une
règle ou une étape d'un workflow. Tickets à créer après accord ; rien n'est développé ici.

1. Écrire le script de contrôle des identifiants, qui donne aussi le prochain numéro libre
   (règle C).
2. Écrire le workflow GitHub des PR : tests sur l'hôte, script de contrôle et ligne SPDX
   (hors logo et code tiers). Il ne compile pas le firmware et ne se relance pas après la
   fusion ; un nouveau commit annule l'exécution précédente.
3. Mettre en place le banc de test, matériel livré. Un thermomètre est disponible pour les
   essais où l'échauffement de la prise compte.
4. Reprendre la consigne 24 à la conception du firmware, et la 38 si des agents sont
   définis.

La détection des secrets avant une poussée est déjà une consigne d'`AGENTS.md`.

## Étape 2 : besoins et conception

**Statut : besoins approuvés par le mainteneur.** Restent à valider la reprise complète du brief
et les tickets, qui ne sont pas encore créés.

### Où est passé chaque passage du brief

| Passage | Destination |
|---|---|
| Matériel, sécurité du 220 V | `design.md`, Matériel |
| Logiciel, CI, commits, transfert de firmware, consignes A à F | Commit 88d49e1 : `AGENTS.md`, `development.md`, `testing.md`, skills, tickets 1, 2 et 4 |
| Leçons de retimer, composants, file, état | `design.md`, Composants et Gestes répétitifs |
| Ce qui survit à l'extinction | `design.md`, Conservation de l'état |
| Types de tests, montage du banc, voltmètre | `testing.md` |
| Metro qui donne des instructions au M5Paper | `testing.md` |
| Flashage série, OTA, I2C | `testing.md`, ticket H |
| Bluetooth plutôt que WiFi | `SEC-01`, `design.md`, ticket A |
| Programmation dans la prise, précision, dérive | `EXE-01` à `EXE-03`, `HOR-01` |
| Contrôle régulier, écart, coupure de courant (hypothèses) | `design.md`, Contrôle de la prise (provisoire), ticket I |
| Énergie | `NRJ-01`, `design.md`, ticket F |
| Connexions entrantes, mots de passe | `SEC-02`, `SEC-03` |
| Pas d'application | `SRV-01`. vaut aussi pour l'usage quotidien |
| Saisie confirmée par l'écran, rafraîchissement | `SAI-02`, `design.md` |
| Plages, union, minuit, modification | `PLG-01` à `PLG-04` |
| Plages multiples peut-être impossibles | solution de repli dans le ticket B |
| Mise en service, remplacement | `SRV-01`, `SRV-02`. le mode est affiché à l'écran |
| Préchauffage, soleil, type d'appareil, allumage manuel, infrarouge | `requirements.md`, Après la v1 |
| Horloge, heure d'été | `HOR-01`, `HOR-02` |
| Problèmes affichés, journal | `AFF-04`, `JRN-01` |
| Modèle mental, tableau de bord, zones, veille, barre de 24 heures | `ux.md`, `AFF-01` à `AFF-07` |
| Jauge de temporisation | `AFF-02` |
| Pas de mode, pas de confirmation, annulation, verrouillage | `SAI-03` à `SAI-06` |
| Nombre de plages | `REP-01` |
| Hypothèses 1, 2 et 3 | `HYP-01` à `HYP-03`, ticket D |
| Tactile, eInk, molette | `HYP-04` à `HYP-06`, tickets C et E. la molette peut déplacer la sélection |
| Saisie et mots de passe, options 1 à 5 | `design.md`, Saisie du réseau et des noms |
| Prochaines étapes | Tickets à créer, plus bas |

### Non repris, volontairement

Ces éléments du brief ne figurent dans aucun autre document.

| Élément | Raison |
|---|---|
| Noms, horaires et situations tirés de la vie du mainteneur | Le dépôt est public. Remplacés par des exemples neutres. |
| Détail de la gestion d'état de retimer, comparaison avec Redux | Propre à retimer. Seuls les principes utiles ici sont dans `design.md`. |
| Détail du protocole série d'esptool, estimation de 200 à 300 lignes de C, exemple `esf-demo` | Documenté par Espressif. Le ticket H repart d'ESP Serial Flasher. |
| Liens vers les boutiques des fabricants | Les liens vers la documentation suffisent. |
| Terme « modèle de plage » | Synonyme de « plage », voir le vocabulaire. |
| Détails graphiques : icône classique de batterie, forme des boutons | Se décident avec les prototypes. |
| Capteurs autres que la température dans le journal | Le brief ne précise que la température. |
| Liste des plages saisie par la console | Les heures se règlent à l'écran. Les noms sont fixés dans le firmware en v1. |
| Description d'agents pour le flux de travail | Aucun agent n'est défini. Suivi dans le ticket 4. |

### Repoussé après la v1

Commande manuelle, préchauffage, lever et coucher du soleil, type d'appareil, saisie depuis un
navigateur, télécommande de l'appareil et campagne de fiabilité longue. Les raisons et les
règles déjà connues sont dans `requirements.md`, section « Après la v1 ».

### Ce qui diffère du brief

| Sujet | Brief | Maintenant |
|---|---|---|
| Dérive de l'horloge | À détecter et corriger avant 1 minute | `HOR-01` fixe le résultat, la correction relève de la solution |
| Bluetooth | Un besoin | Une solution. Le besoin est `SEC-01` |
| WiFi de la prise | Coupé après la mise en service | Coupé en usage normal, activable quelques minutes (`SRV-03`) |
| Programmation de la prise | Durée non précisée | Une seule journée, envoyée la veille au soir (`EXE-03`) |
| Journal | Température | Aussi la batterie, les envois, les erreurs et les corrections d'horloge |
| Verrouillage | Peut accompagner la veille | Réalisé par l'extinction de la carte |
| Nombre de plages | Un besoin, de trois à six | Un repère de conception (`REP-01`) |
| Vérification de la prise, reprise après coupure | Hypothèses | Appliquées en v1 à titre provisoire, voir `design.md` |

### Ajouté, absent du brief

- **Besoins :** `PLG-05` (conservation), `SRV-03` (WiFi temporaire), `SAI-01` (choix en un geste,
  que le brief présente comme le cœur du projet sans en faire un besoin).
- **Hypothèses :** `HYP-07` (bouton de la prise), `HYP-08` (rallumer à la molette).
- **Valeurs proposées par l'agent :** 24 heures sans contrôleur (`EXE-01`), 30 jours à l'heure
  (`HOR-01`), 30 jours d'autonomie (`NRJ-01`), 30 minutes entre deux mesures (`JRN-01`),
  2 minutes de retard d'affichage (`AFF-06`), 30 minutes de WiFi (`SRV-03`).

### Décidé pendant l'échange

| Décision | Destination |
|---|---|
| But du projet, l'UX décide | `ux.md`, skill `specs`, une ligne dans `AGENTS.md` |
| Critères en liste numérotée, éléments séparés | Format de `requirements.md` et de `ux.md` |
| Une seule journée dans la prise, 10 intervalles, envoi le soir | `EXE-03`, `design.md` |
| L'écran montre ce que la prise exécute | `AFF-03`, point 3 |
| Trois niveaux de repos, réveil par le RTC, appui de 2 secondes | `design.md`, `hardware.md`, ticket F |
| Une utilisation par jour | `HYP-08` |
| Geste prévisible, filtre de la file | `SAI-02`, `design.md`, ticket K |
| Verrouillage par extinction | `SAI-06`, `design.md` |
| Commande manuelle après la v1, journal en v1 | `requirements.md` |
| Exemples neutres | Tous les fichiers, règle dans la skill `specs` |
| Noms modifiables plus tard, par WiFi | `PLG-01`, `requirements.md`, Après la v1 |
| WiFi de la prise permis quelques minutes | `SRV-03`, `SEC-01`, ticket A |
| Campagne de fiabilité après la v1 | Périmètre de la v1, `testing.md`, ticket I |

### À savoir pour la validation

- Le comportement de la prise vient de la documentation de Shelly. Rien n'est encore essayé.
- La documentation et le code de retimer n'ont pas été relus à cette étape. Ce qui en est dit
  vient du brief et du mainteneur.
- L'autonomie en veille profonde vient d'un titre d'article, pas d'une mesure.

### Tickets à créer

Les lettres seront remplacées par les numéros de GitHub.

| Ticket | Sujet | Jalon |
|---|---|---|
| A | Essayer la prise en BLE | v1 |
| B | Essayer la programmation de la prise sans serveur de temps | v1 |
| C | Rechercher des contrôles adaptés à l'eInk | v1 |
| D | Comparer les présentations à l'écran | v1 |
| E | Comparer les réglages d'une heure | v1 |
| F | Mesurer l'énergie et le réveil du M5Paper | v1 |
| G | Vérifier le Bluetooth sur le M5Paper | v1 |
| H | Flasher le M5Paper depuis le Metro | Après la v1 |
| I | Mener la campagne de fiabilité | Après la v1 |
| J | Écrire la logique des plages | v1 |
| K | Écrire la file d'actions | v1 |
| L | Écrire la mise à l'heure du contrôleur | v1 |
| M | Écrire le journal microSD | v1 |
| N | Écrire les échanges avec la prise | v1 |
| O | Écrire l'état et ses transitions | v1 |
| P | Assembler le firmware principal | v1 |
| Q | Essayer le produit en usage réel | v1 |

Les tickets 3 et 4 renvoient à `brief.md` et à ce rapport. À corriger avant de les supprimer.
Le ticket 3 cède son essai Bluetooth au ticket A.
