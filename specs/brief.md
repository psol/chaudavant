# Brief pour chaudavant

chaudavant pilote une prise électrique connectée selon des plages horaires préréglées.
Les horaires changeant souvent, l'essentiel est de régler rapidement celui du lendemain.

L'usage visé est la commande d'un chauffage d'appoint, mais la prise peut tout aussi bien
alimenter un éclairage ou une machine-outil. chaudavant n'est pas un thermostat : il agit
principalement sur des horaires.

Le document référence un autre projet, retimer, qui a été mon premier projet
de développement sur ESP32 avec un assistant IA. L'expérience a été riche et a permis
d'identifier des pratiques à généraliser, continuer ou, au contraire, abandonner.

Ce document est le matériel de départ, pas une spécification finalisée.

Note que le document se termine par "Fin de document." Tant que tu n'as pas lu cette
indication, tu n'as pas lu le document entier.

## Environnement

### Matériel

#### M5Paper v1.1

ESP32 (support BLE), eInk (haute résolution), tactile, RTC, thermomètre, carte MicroSD
EOL mais largement disponible. L'écran est plus dense que le modèle qui le remplacera.
**Rôle :** contrôleur interactif de la prise Shelly, l'écran eInk permet d'afficher
la programmation choisie toute la journée avec une faible consommation
[Description](https://shop.m5stack.com/products/m5paper-esp32-development-kit-v1-1-960x540-4-7-eink-display-235-ppi?variant=39966887903404)
[Technique](https://docs.m5stack.com/en/core/Paper_v1.1)

#### Shelly Plug M Gen3

WiFi and BLE API, 13A, horloge interne
**Rôle :** allume et éteint l'appareil contrôlé
**Sécurité :** contrôle direct du 220V par un produit commercial testé, aucun fil/contact
avec le contrôleur
[Description](https://www.shelly.com/products/shelly-plug-m-gen3-white)
[Documentation](https://www.shelly.com/blogs/documentation/shelly-plug-m-gen3)
[API](https://shelly-api-docs.shelly.cloud/gen2/)

#### Adafruit Metro ESP32-S3

ESP32-S3, alimentation de qualité, carte SD
**Rôle :** pilote les campagne de tests automatique (hardware-in-the-loop HIL), flashe
le firmware de test sur le M5Paper
[Description](https://www.adafruit.com/product/5500)
[Technique](https://learn.adafruit.com/adafruit-metro-esp32-s3)

### Logiciel et développement

Développement sur l'environnement cloud, où ESP-IDF est installé.
Les firmware compilés passent à une session sur le Mac qui les flashent.

Développement via ESP-IDF 6, en C ou en C++.

Généralement l'idée est de reprendre les principes qui ont bien fonctionné pour retimer.
Ils sont décrit dans le [CLAUDE.md](https://raw.githubusercontent.com/psol/retimer/refs/heads/master/CLAUDE.md),
section "Chaîne de développement" et [DEVELOPMENT.md](https://raw.githubusercontent.com/psol/retimer/refs/heads/master/docs/DEVELOPMENT.md).
En particulier on conserve la logique de tests unitaires sur l'hôte et la validation
de la couverture de tests par GitHub (GitHub exécute les tests et un script pour valider
que tous les besoins testables sur l'hôte ont au moins un test).

Chaque bogue testable sur l'hôte donne lieu à un test unitaire.

Je cite, en particulier, un passage de DEVELOPMENT.md :

> La pratique Arduino (flasher un programme de test et lire la console) marche, mais
> elle est lente […] La pratique courante en embarqué est de séparer la logique
> du matériel et de tester la logique sur l'ordinateur (tests sur l'hôte),
> en quelques secondes.

Chaque besoin porte un identifiant stable. Un identifiant n'est jamais réutilisé,
ni re-numéroté. Seul un besoin reformulé sans changer de comportement conserve
son identifiant.

Un besoin abandonné est inscrit au journal des identifiants retirés et le script validé
lors du PR par GitHub vérifie que son identifiant n'est plus utilisé.

Le CI minimise les déclenchements inutiles : quand un PR est validé, il est inutile
de le faire tourner sur la fusion dans master.

Par contre on change ce qui a mal fonctionné à savoir :

- un environnement spécifique pour le développement ESP32-IDF6 est configuré,
  il comprends les outils de développement, l'accès complet aux sites techniques et
  un accès à Amazon S3 pour la transmission de firmware
- le dossier `docs` est traditionnellement utilisé pour GitHub Page, on utilisera donc
  `specs` pour, par exemple, `specs/spec.md`
- la CI couvre le firmware principal, les firmwares temporaires destinés à valider
  des points techniques ou fonctionnels n'ont pas besoin de la même couverture
- la CI n'a pas besoin de compiler le firmware, tourner les tests suffit et devrait
  accélérer le flux de travail
- la compilation du firmware se fait en session cloud, il est transmis à une session
  Mac via AWS S3. La session Mac doit simplement flasher et, éventuellement, guider
  les tests et suivre le journal
- moins de commits intermédiaires. On a validé que les fichiers d'une session cloud
  étaient conservé plusieurs heures, il n'est donc pas nécessaire de faire un commit
  à chaque modification mineure

Ce changement enlève également la contrainte de faire tourner toute la chaîne sur Mac.
En pratique, ça n'a pas été un problème mais cette contrainte est maintenant inutile.

#### Commits

Concernant les commits, lorsque chaque modification --y compris les plus mineures--
donne lieu à un commit, on aboutit à un arbre de commits que je trouve illisible.
Pour moi un commit doit marquer la fin d'une étape, un point de développement vers
lequel on veut pouvoir revenir qui a été un minimum discuté et peut-être même testé.
Grâce à l'échange de firmware par S3, la session cloud peut envoyer deux ou trois firmware
pour des tests avant de faire un commit "signifiant."
Bien entendu en cas d'arrêt prolongé de la session, il faut faire un commit pour ne pas
risquer de perdre l'état d'avancement. Je le signalerai.

Les documents en court de rédaction, specs, procédure de développement, etc. se relisent
sans pousser un commit. Le commit vient sur une version validée et correcte du document.

Action : définir un cadre de commits, voir les bonnes pratiques.

#### Transfert de firmware

Ce qui suit a été testé et configuré, tant dans l'environnement de développement que
sur le Mac. Ci-dessous, un brouillon de description pour AGENTS.md

Action : faut-il mettre ce contenu dans AGENTS.md, dans des consignes de développement
ou plutôt créer des skills ? Le texte me parait long et il n'est utile qu'aux sessions
qui développent. Les sessions de recherche ou de tests n'en ont pas besoin.

```markdown
## Environnement

- Sessions cloud sur l'environnement `esp32-idf6` : ESP-IDF v6.1.1, pour ESP32
  et ESP32-S3. Si `/opt/esp/env.sh` n'existe pas, s'arrêter et le signaler :
  la session n'est sans doute pas sur le bon environnement.
- Activer ESP-IDF dans chaque commande : `. /opt/esp/env.sh && idf.py …`.
  Le message « fatal: not a git repository » est normal.
- Code, exemples et documentation d'ESP-IDF, FreeRTOS compris, sont dans
  `$IDF_PATH` : y chercher avant d'aller sur le web.

## Qui fait quoi

- **Session cloud** : écrit le code, compile, lance les tests unitaires.
- **Session Mac** : flashe et lit le journal série.
  Une session Mac ne compile jamais et ne modifie pas le code.
- **CI** : GitHub Actions uniquement, lance les tests sur les PR.
- **Tests sur l'hôte** : tests exécutés sans carte, en session cloud ou en CI.

## Compiler

Un dossier et un `sdkconfig` par puce :

\`\`\`bash
idf.py -B build-esp32s3 -D SDKCONFIG=build-esp32s3/sdkconfig -D IDF_TARGET=esp32s3 build
idf.py -B build-esp32s3 merge-bin -o firmware.bin
\`\`\`

- Garder les options `-D` à chaque compilation : elles sont indispensables si le
  dossier de la puce n'existe pas encore.
- Les réglages durables vont dans `sdkconfig.defaults` (communs) et
  `sdkconfig.defaults.<puce>`, jamais seulement dans `build-<puce>/sdkconfig`,
  qui est perdu avec le dossier. Mettre `build-*/` dans `.gitignore`.

## Livrer un firmware

- Déposer `build-<puce>/firmware.bin` sur S3, sous le nom
  `<projet>/<projet>-<puce>-<AAAAMMJJTHHMMSSZ>.bin`.
- Donner dans la conversation le nom, la taille et le SHA-256.
- Le proxy signe les envois ; les variables AWS sont factices :

\`\`\`bash
curl -fsS --aws-sigv4 "aws:amz:$FIRMWARE_S3_REGION:s3" \
  --user "$AWS_ACCESS_KEY_ID:$AWS_SECRET_ACCESS_KEY" -T "$fichier" \
  "https://$FIRMWARE_S3_BUCKET.s3.$FIRMWARE_S3_REGION.amazonaws.com/<projet>/$nom"
\`\`\`

- Flasher sur le Mac :
  `esptool --chip <puce> -p <port> write-flash 0x0 <fichier>`.
  Le fichier réuni efface aussi les réglages enregistrés en flash (NVS).

## Git

- Ne pas commiter pendant la discussion : un commit propre quand on a convergé.
- Ne pousser qu'à la demande. Sur « sauvegarde », pousser un brouillon sur une
  branche à part.

## Passer le relais au Mac

- La session locale ne connaît ni la conversation ni forcément ce fichier. Lui
  donner une consigne complète : nom du fichier, SHA-256, puce, commandes
  exactes, et ce qu'elle doit renvoyer.
- Toujours lui rappeler : ne rien compiler, ne pas modifier le code, ne rien
  commiter, s'arrêter à la première erreur et la donner telle quelle.
- Flasher seulement si l'empreinte est identique.
- Recopier dans la conversation le résultat et les lignes utiles du journal
  série. Ne jamais renvoyer Benoît vers « l'output de la session locale ».
- Télécharger sur le Mac (clés dans le Trousseau, ne jamais les afficher) :

\`\`\`bash
printf 'user = "%s:%s"\n' \
  "$(security find-generic-password -a firmware -s firmware-s3-id -w)" \
  "$(security find-generic-password -a firmware -s firmware-s3-secret -w)" |
curl -fsS -K - --aws-sigv4 "aws:amz:eu-north-1:s3" -o "$nom" \
  "https://$FIRMWARE_S3_BUCKET.s3.$FIRMWARE_S3_REGION.amazonaws.com/<projet>/$nom"
shasum -a 256 "$nom"
\`\`\`
```

#### Consignes de développement

Principes de méthode de travail donnés par Benoît au fil des échanges sur le
projet retimer, généralisés pour être réutilisables sur un autre projet (les
exemples restent tirés de retimer mais les consignes elles-mêmes ne
dépendent d'aucune solution technique particulière).

Quand plusieurs fils ont reçu des consignes proches ou identiques, elles sont
rassemblées en une seule ligne.

Il faut étudier ces consignes et voir comment les traduire en règles, skills ou agents
qui pourront être utilisé tout au long du projet.

**Statut : matière à trier, pas des règles.** Ce tableau est un rapport extrait des
fils d'échange de retimer. Il décrit ce qui s'y pratiquait, y compris ce que
chaudavant change. Aucune consigne ne s'applique avant d'avoir été revue et retenue.
En cas de conflit, le reste de ce document l'emporte. Il en va de même pour les
fichiers CLAUDE.md et DEVELOPMENT.md de retimer.

##### A. Documentation et traçabilité des besoins

| Consigne | Contexte | Description | Exemple |
|---|---|---|---|
| Séparer besoins, solution technique et décisions d'implémentation | Récurrent : organisation de SPEC.md / EINK.md / coreink.md | Un document de besoins décrit ce que fait le système, jamais comment (ni composant, ni mécanisme). Les décisions de solution technique vont dans un document séparé. Un choix fait parmi plusieurs variantes d'implémentation (sans changer le besoin) est noté comme décision d'implémentation, pas comme un besoin numéroté. Chaque fait n'est écrit qu'à un seul endroit ; les autres documents y renvoient. | La jauge de démarrage (quelle variante visuelle retenue) a été documentée comme décision d'implémentation, pas comme nouveau besoin numéroté ; un document séparé décrit les besoins propres à l'écran utilisé, pour que le document de besoins générique n'ait pas à changer si l'écran change. |
| Identifiants stables pour chaque besoin | Dès la rédaction de SPEC.md | Chaque exigence porte un identifiant stable, jamais réutilisé ni renuméroté. On le cite dans les commits, les pull requests, les tests et le code, y compris dans les noms des tests, pour pouvoir tracer un test jusqu'au besoin qu'il vérifie. Une exigence reformulée sans changer de comportement garde son identifiant ; une exigence dont le comportement change est retirée et remplacée par un nouvel identifiant. | Identifiants `GEN-xx`, `CMD-xx`, `ECH-xx`… ; nom de test `test_ECH_05_ETA_16_reminder_restarts_from_ack`. |
| Journal des identifiants retirés, vérifié par l'outillage | Nettoyage de la documentation technique | Un identifiant retiré d'un document de besoins passe dans un journal séparé (libellé d'origine, date, ce qui le remplace) plutôt que de rester barré dans le document vivant. Un script automatique échoue si un identifiant du journal est réutilisé ou encore cité dans le code, et peut indiquer le prochain numéro libre. | `docs/identifiants-retires.md` + `tools/coverage.py`. |
| Pas d'historique ni de dates dans les documents de besoins vivants | Relecture de SPEC.md / EINK.md | Un document de besoins ne porte ni historique, ni date, ni état d'avancement : c'est du bruit qui nuit à la lecture. On garde uniquement les justifications argumentées (ex. résultat d'un essai), sans leur date. | — |
| Documentation de solution tenue synchronisée avec le code | À chaque changement de logique en cours de route | Quand une implémentation s'écarte de ce qui était prévu, la documentation de solution technique est mise à jour dans la même PR, et on vérifie explicitement qu'aucune trace de l'ancien mécanisme ne subsiste (code, commentaires, doc). | — |
| Ne pas modifier un document de référence avant accord | Conception d'une machine à états, revue de cohérence | On ne met pas à jour un document de référence (besoins, solution) tant que la compréhension mutuelle n'est pas stabilisée par la discussion, et pas sans l'accord du propriétaire du document. On écrit une fois que c'est clair, pour éviter des allers-retours. | — |
| Réserver « à trancher par un essai » aux vraies inconnues d'usage | Revue de SPEC.md | Une catégorie de questions « à valider en essai » n'accueille que ce qui ne peut réellement être décidé qu'en situation réelle. Toute question qu'on peut trancher par la discussion se pose directement au responsable produit, sans attendre un essai. | `OUV-xx` dans SPEC.md, réservé aux questions d'usage ; les autres questions sont tranchées directement et deviennent des exigences fermes. |

##### B. Plans de travail

| Consigne | Contexte | Description | Exemple |
|---|---|---|---|
| Un plan de travail ne contient aucune connaissance durable | Gestion de PLAN.md | Un document de planification temporaire reflète la compréhension au moment de la planification et l'avancement en cours, jamais les connaissances acquises en cours de route (décisions, chiffres, justifications), qui vont dans la documentation permanente. Il est vidé/réinitialisé à la fin de chaque itération pour en accueillir une nouvelle. | — |
| Numérotation des étapes du plan | Réorganisation de PLAN.md | Les étapes d'un plan sont numérotées de façon strictement séquentielle, sans trou ni doublon, quitte à tout renuméroter pour rester lisible. Une étape identifiée en cours de route mais pas encore réalisée est ajoutée en fin de liste, pas insérée au milieu du travail en cours. | — |
| Un commit cohérent par sujet | Revue de pull requests | Les changements touchant un même sujet/document vont dans un seul commit cohérent. Des correctifs additionnels décidés en cours de route (hors du plan initial de l'étape) vont dans un commit séparé dédié, plutôt que mélangés aux commits d'étape. | — |
| Séparer planification/diagnostic de l'implémentation | Phases d'analyse avant développement | Une session d'analyse ou de diagnostic est explicitement cadrée comme « on planifie, on n'implémente pas » avant de passer à l'action, pour ne pas mélanger réflexion et changement de code. | — |
| Documenter les options écartées et pourquoi | Discussions d'architecture et d'optimisation | Une piste technique écartée (y compris « faute de données ou de temps pour la mesurer ») est notée avec sa raison, pour ne pas avoir à refaire la même discussion plus tard. | — |

##### C. Tests et qualité

| Consigne | Contexte | Description | Exemple |
|---|---|---|---|
| Tout bogue/logique complexe testable sans le matériel a un test automatique | Règle appliquée à chaque correction | Tout bogue qui peut se tester sans le système cible reçoit un test automatique ajouté avec sa correction, qui échoue sans elle. Si la logique en cause est mêlée au code dépendant du matériel, on l'en extrait d'abord dans un composant indépendant, testable sur l'hôte de développement. | — |
| Couverture des besoins par les tests, vérifiée automatiquement | Mise en place de l'outillage de suivi | Un contrôle automatisé vérifie que chaque besoin documenté est relié à au moins un test, sauf exception explicitement justifiée et catégorisée (description pure, vérifiable seulement sur le matériel cible, pas encore implémenté). Ce contrôle est mis en place tôt dans le plan plutôt qu'à la fin, pour prévenir les oublis plutôt que les constater après coup. | `tools/coverage.py`. |
| Vérifier l'existant avant de tester ou corriger | Avant chaque campagne d'essai manuel | Avant de tester ou corriger manuellement, on vérifie si le cas n'est pas déjà couvert par un test automatique existant, ou déjà validé lors d'une campagne d'essai précédente, pour ne rien dupliquer inutilement. | — |
| Isoler la logique délicate dans une fonction pure testée séparément | Filtre de cohérence entre deux réglages liés | Une logique de décision sensible (ex. un filtre de cohérence) est isolée dans une fonction pure, testée seule, plutôt que dispersée dans le code de traitement des événements, pour rester lisible et testable — sans imposer une implémentation précise, l'objectif étant la clarté et la testabilité. | — |
| Tests d'abord sur les logiques risquées | Avant de toucher à une logique sensible (ex. gestion d'un état critique) | Avant de modifier un comportement risqué, on écrit d'abord des tests sur l'hôte qui figent le comportement voulu, plutôt que d'itérer directement sur le système réel. | — |
| Rendre explicite toute régression de test temporairement acceptée | Changement de comportement en plusieurs étapes | Une régression de test acceptée consciemment, parce qu'une étape ultérieure du plan la corrigera, est rendue explicite dans le code (test désactivé avec un message renvoyant à l'étape qui le réactivera). La CI doit rester verte malgré elle, sans rouge ignoré ni suppression silencieuse du test. | — |
| Ne jamais committer un comportement connu comme incorrect | Découverte d'un bogue pendant une étape | Même temporairement, on ne commit pas un comportement qu'on sait incorrect : on corrige avant de committer plutôt que de reporter. | — |
| Tester plutôt que déduire quand c'est rapide | Hypothèse sur un comportement du système | Plutôt que de documenter une hypothèse non vérifiée comme acquise, on construit un test ciblé simple si c'est possible rapidement, au lieu de se fier à un raisonnement déductif. | Petit programme dédié pour observer le déclenchement réel d'une alarme plutôt que de supposer son comportement. |
| Exiger un gain mesuré avant d'ajouter de la complexité | Évaluation d'une optimisation technique | Avant d'adopter une optimisation (performance, consommation…), on exige un gain mesuré ou au moins mesurable, qu'on met en balance avec la complexité ajoutée et l'effet sur l'expérience d'usage ; on refuse la complexité si le gain est nul ou incertain, ou s'il n'est fondé que sur une source non fiable (vidéo, intuition). | — |

##### D. Essais et validation terrain

| Consigne | Contexte | Description | Exemple |
|---|---|---|---|
| Observation annoncée avant chaque étape d'essai manuel | Chaque campagne d'essai guidée à distance | Avant chaque étape d'un essai manuel, on annonce précisément ce qu'il faut observer, une seule étape à la fois, et on attend la réponse avant de passer à la suivante — jamais après coup. Si une hypothèse testée se révèle fausse, on le note sans improviser de correctif sur le champ. | — |
| Ne pas re-tester ce qui est déjà validé, regrouper les manipulations | Campagnes d'essai successives | On ne rejoue pas manuellement ce qu'une campagne d'essai précédente a déjà validé ; on regroupe au maximum les manipulations pour qu'une seule opération couvre plusieurs vérifications. Si une correction en cours de route va de toute façon invalider des vérifications déjà faites ou en cours, on l'implémente tout de suite plutôt que de terminer puis refaire la campagne. | — |
| Délais réductibles et réglages ajustables pour les essais manuels | Cycles d'essai sur un système physique | Les délais/temporisations réels sont rendus réductibles par un paramètre de compilation dédié, pour accélérer les cycles d'essai. Pour un réglage perceptif fin (ressenti d'une commande), on prévoit un firmware/une version d'essai dont les paramètres se changent sans recompiler. | — |
| Rigueur de validation proportionnée au contexte réel | Audit qualité, protocole de mesure | On calibre la rigueur d'un protocole de validation à la nature réelle du projet (taille, criticité, nombre de contributeurs), sans appliquer des pratiques dimensionnées pour un usage différent (gros projet, validation scientifique lourde). Un rapport « rien à signaler » est un bon résultat en soi. | — |
| Accepter et documenter un cas impossible à tester correctement | Scénario trop coûteux à reproduire en essai | Quand un comportement ne peut pas être testé de façon réaliste (trop coûteux ou trop long), on l'accepte explicitement et on le documente comme point d'attention non vérifié, plutôt que de forcer un test disproportionné ou de laisser un écart implicite. | — |
| Séparer tests techniques et tests d'usage | Mise en place d'une phase d'essai en conditions réelles | Les tests techniques (le code respecte-t-il la spécification) sont traités séparément des tests d'usage sur le terrain (la spécification elle-même est-elle la bonne), avec un suivi et des conséquences distincts pour chaque type de retour. | — |

##### E. Architecture et code

| Consigne | Contexte | Description | Exemple |
|---|---|---|---|
| Architecture modulaire quand la solution est incertaine | Choix du matériel/de la plateforme pas encore arrêté | Tant que le matériel ou la solution technique n'est pas figé, on isole chaque bloc logique (saisie, affichage, minuterie, énergie…) derrière une interface courte et claire, pour pouvoir le réutiliser ou le remplacer sans toucher aux autres, sans viser nécessairement un portage complet. | — |
| État constaté plutôt que délai arbitraire | Synchronisation entre deux composants | Pour synchroniser deux composants ou réguler un flux trop rapide, on préfère un état constaté (ex. un indicateur « occupé/libre » positionné par celui qui fait le travail) ou une file filtrée (qui ne garde qu'un seul élément en attente) plutôt qu'un délai fixe ou arbitraire, qui dépend de la vitesse du système et devient fragile si elle change. | Un indicateur de rafraîchissement d'écran en cours remplace un minuteur fixe pour amortir les répétitions d'une commande ; une file d'événements ne garde qu'une seule répétition en attente plutôt que d'introduire un délai pour éviter l'engorgement. |
| Éviter l'état partagé modifié par plusieurs composants | Choix entre deux implémentations possibles | On évite qu'une même variable d'état mutable soit modifiée par deux composants différents ; on préfère qu'un seul composant la possède, ou qu'on passe par une fonction/un callback plutôt qu'un indicateur partagé. | — |
| Diagrammes versionnés en texte | Maintenance d'un diagramme d'architecture ou d'états | Un diagramme d'architecture ou d'états est gardé sous forme de texte versionnable, rendu nativement par la plateforme de documentation (dans le même fichier que la documentation), plutôt que comme image binaire à régénérer séparément : une seule source, des différences lisibles, rien à oublier de régénérer. | Diagramme Mermaid intégré au Markdown plutôt qu'une image PNG générée par un outil externe. |
| Code en langue de convention commune, documentation en langue de travail | Choix de langue pour le projet | Le code (noms de fichiers, fonctions, types, variables, constantes) est écrit dans une langue de convention partagée (typiquement l'anglais), même si l'équipe travaille dans une autre langue au quotidien ; les commentaires et la documentation restent dans la langue de travail de l'équipe. Les identifiants d'exigences, eux, restent inchangés partout, y compris dans le code. | — |
| Constantes ajustables séparées de la logique | Réglages fins pendant une phase d'essai | Les valeurs ajustables (seuils, pas, durées) sont placées dans des tables de constantes séparées de la logique, pour pouvoir les faire évoluer rapidement pendant les essais sans toucher au code qui les utilise. | — |

##### F. Git, outillage et conduite de projet

| Consigne | Contexte | Description | Exemple |
|---|---|---|---|
| Choisir la stratégie de fusion selon la granularité des commits | Fusion d'une pull request | On fusionne en conservant l'historique (merge) quand chaque commit a un sens propre et traçable ; on ne squash que lorsque de nombreux commits représentent en réalité peu de changement. | — |
| Vérifier l'absence de perte avant une opération destructive sur le dépôt | Suppression de branches obsolètes | Avant une opération destructive sur un dépôt partagé (suppression de branche, etc.), on vérifie explicitement, branche par branche, qu'aucun travail n'est perdu (fusion effective, contenu identique à la branche principale, pas de travail en cours dessus). | — |
| Périmètre strict pour une session agissant sur une machine tierce | Essais/flashage exécutés depuis l'ordinateur personnel de l'utilisateur | Une session qui agit sur une machine personnelle ou tierce se limite strictement au dossier de travail explicitement approuvé. Si un chemin ou un outil nécessaire se trouve hors de ce périmètre, elle s'arrête et demande, plutôt que de chercher ou d'agir ailleurs. | — |
| Critères d'évaluation validés avant une recherche comparative | Comparaison de solutions techniques (matériel, outils…) | Avant de lancer une recherche comparative large, on définit la liste des critères d'évaluation et on la fait valider. Dans le tableau de comparaison, on élimine d'abord les options sur les critères obligatoires/non négociables, puis on ne compare que les options restantes sur les critères secondaires. | — |
| Capacité de l'agent/outil proportionnée à la difficulté de la tâche | Délégation de tâches à des agents ou outils automatisés | On choisit la capacité d'un modèle ou d'un agent délégué en fonction de la difficulté réelle de la tâche : un outil plus capable (donc plus coûteux) quand la tâche l'exige, un outil plus économique quand elle est simple. | — |
| Transférer les notes temporaires stabilisées, puis les effacer | Notes prises en cours de discussion technique | Une découverte ou une clarification notée temporairement pendant le travail est transférée dans la documentation durable dès qu'elle est stabilisée, puis supprimée du pense-bête temporaire, pour éviter une double source de vérité. | — |
| Planifier le retrait des traces de diagnostic, sans le précipiter | Journal de diagnostic ajouté pour un incident ponctuel | Une trace de diagnostic ajoutée pour résoudre un incident ponctuel reste en place tant qu'elle peut servir à des essais ultérieurs ; son retrait est inscrit comme une tâche à part en fin d'itération, plutôt que fait à la hâte ou oublié. | — |

## Conception de haut niveau

Globalement, là aussi, on est content de la modularisation de retimer telle que décrite
dans son [CLAUDE.md](https://raw.githubusercontent.com/psol/retimer/refs/heads/master/CLAUDE.md),
section "Architecture logicielle."

En particulier, les composants permettent de séparer la logique métier, de la partie
matérielle qui est exposé par une couche d'abstraction légère.

En particulier je note :

- traduire les entrées en événements abstraits
- dessiner l'écran sur base d'un d'état
  le controleur de l'écran redessine totalement ou partiellement l'écran
- une machine à état transitionne d'un état d'interface à un autre
- le contrôleur est testable sur l'hôte
- l'état est isolé, dans la structure `ktimer_t`

### Gestion d'état dans retimer

Pour référence, la gestion d'état dans retimer a été soignée pour la fiabilité
du produit. L'état est instancié dans main et modifié par kitchen_timer.
Dans les grandes lignes :

#### Comment il transite

1. `input` produit une action abstraite, mise en file (`event_queue`).
2. `controller_apply` la traduit et appelle `ktimer_event`.
3. La table de transition `TABLE` choisit la ligne : état × événement → garde, effet,
   état suivant.
4. `fire` applique l'effet, puis le nouvel état.
5. Les échéances passent par la même table, via `ktimer_advance`.

#### Stocké ou dérivé

- Le temps restant n'est pas décompté en mémoire. On stocke l'instant de l'échéance,
  et `ktimer_view` calcule « la minuterie est sur x, le rappel sur y » pour `render_draw`.
- En mémoire RTC (veille profonde) : `ktimer_t` et l'image affichée.
- En flash (NVS) : le dernier programme, seul à survivre à l'extinction avec le journal
  et le motif du rafraîchissement de 24 h.

#### File d'événements

La file d'événements s'est avérée efficace pour gérer la lenteur de l'écran eInk.
Elle fait le tampon entre la saisie et la boucle principale. Il faut ce découplage parce
que la boucle est parfois bloquée, environ 330 ms par mise à jour de l'écran et plus
d'une seconde pendant une sonnerie. Sans file, un cran donné à ce moment-là serait perdu.
Un verrou dans main protège les deux côtés.

Elle filtre aussi la molette tenue. `input` signale un appui long à chaque lecture,
bien plus vite que l'écran ne peut suivre. La file n'en garde qu'un en attente
et ne le livre que 200 ms après la fin du dernier dessin. Chaque valeur est ainsi affichée
et lisible sous le contrôle des actions de l'utilisateur.

La file ne détient aucun état de la minuterie et ne connaît pas l'écran. main lui dit
seulement « un dessin vient de finir », ce qui la rend testable sur l'hôte sans la carte.

#### Comparaison avec redux

Redux est une librairie de gestion d'état bien connue pour la construction d'interface,
elle est utilisée comme point de comparaison.

- **Pareil :** le temps et les événements viennent de l'extérieur, il n'y a aucune
  entrée-sortie (la sonnerie et l'écriture en flash sont rendues comme des « signaux »),
  et tout se teste sur l'hôte. Un test vérifie même quelles cases de la table existent.
- **Mutation en place :** le « réducteur » modifie la structure au lieu d'en rendre
  une nouvelle.
- **Pas d'abonnement :** la boucle de main redessine elle-même, et lit directement
  `rtc.timer.state` pour l'arrêt et la veille.
- **Écritures hors table :** seulement à l'initialisation, plus une minuterie temporaire
  pour redessiner l'écran d'arrêt.
- **Autres états ailleurs :** `controller_t` (jauge, sonnerie différée), input et sa file,
  `eink_refresh_t`, la batterie. Ils concernent la saisie et le matériel, pas les valeurs
  de la minuterie.
- **Couplage à l'écran :** le niveau de précision affiché change certaines transitions
  (un premier appui révèle les secondes sans régler).

### Composants, gestion d'état et transition pour chaudavant

Une grande différence entre retimer et chaudavant est l'interaction avec la prise ce qui
signifie que l'état peut être modifié par la carte mais aussi par l'interaction avec
la prise. Autre différence : la structure de données est plus complexe que deux valeurs
de minuterie.

J'exquise quelques grandes catégories de composants à définir (chaque catégorie
contenant plusieurs composants). Il s'agit d'un premier brouillon a affiner :

- gestion des actions utilisateurs, des alarmes horloge et du RTC, transmis sous forme
  d'actions abstraites dans une file
- gestion de l'état de la prise, transmis sous forme d'action dans la même file
- gestion de la file, temporiser par rapport à l'affichage écran
- état et machine à état pour les transitions en réaction aux actions abstraites
- dessin de l'écran, uniquement sur base de l'état
- couche d'abstraction de l'énergie : mise en veille ou extinction de la carte, RTC
- optionnel : serveur web de saisie

## Banc de test HIL

J'identifie 4 types de tests :

- tests unitaires; pour l'essentiel ils tournent sur l'hôte et détectent les régressions
- tests d'utilisabilité
- tests d'intégration carte/prise, il s'agit de tester la logique métier in situ,
  en interaction entre la carte et la prise
- tests de bout en bout, les seuls tests depuis le contrôleur jusqu'à la prise

Les tests unitaires sont faciles à automatiser, je n'y reviens pas.

Les tests d'utilisabilité ne peuvent pas être automatisé. Il faut manipuler l'interface
pour juger de la lisibilité, l'enchaînement des actions, etc. Ces tests sont très
consommateurs en temps.

Les tests d'intégration sont également consommateurs en temps puisqu'il faut valider
que la prise va bien exécuter la programmation. Si on programme un allumage dans _x_
heures, il faut attendre _x_ heures et être disponible au moment de l'allumage.

Habituellement on combine les tests d'utilisabilité et d'intégration, en tests de bout
en bout. Ces tests sont très consommateurs en temps et complexes dans le cas de chaudavant
puisque la plupart des actions sont invisibles. On programme la prise via le contrôleur.
Il faut alors aller lire la valeur programmée, par exemple par WiFi. Et souvent attendre
quelques minutes ou quelques heures que l'action se déclenche.

L'objectif du banc de tests HIL est de séparer les tests d'utilisabilité et d'intégration,
puis d'automatiser les tests d'intégration. J'imagine des firmwares qui testent
les interactions sans aucune communication avec la prise. Et des firmwares qui testent
l'intégration avec la prise sans aucune interface utilisateur.

Il ne restera alors, en toute fin de développement, que quelques tests de bout en bout
pour valider le bon fonctionnement.

### Composition du banc de test HIL

Le matériel du banc de test n'est pas livré à l'heure d'écrire ces lignes.

Le banc de test est composé d'un contrôleur à tester, d'une prise et d'un Metro ESP32-S3.
Le Metro est reliée à la prise par un GPIO pour tester son comportement. Il peut être
relié au contrôleur via l'USB pour lui donner des instructions ou flasher un firmware.
 
Mac ──USB── Metro ESP32-S3 ──USB── M5Paper
                  │
                GPIO
                  └─── optocoupleur ── RS-15-5 ── Shelly Plug

La Metro tourne des tests longs, plusieurs heures, sans occuper le Mac. Le RS-15-5 et
l'optocoupleur permettent de vérifier directement l'intégration avec la prise.

En fonction des tests, on peut simplifier, à l'aide du voltmètre de M5Stack relié
directement au M5Paper par I2C. Le voltmètre étant relié à la prise, via l'alimentation
MeanWell RS-15-5 (dont le rôle est simplement d'abaisser le tension).

On peut également simplifier en tournant des tests de programmation de la prise depuis
la Metro connectée sur la prise. Ce qui peut-être utile tant que le M5Paper est utilisé
pour des tests d'utilisabilité.

### Flasher un firmware

Lors des tests, il sera sans doute utile de flasher des firmwares différents depuis
la Metro.

#### Flash série

La cible est le M5Paper : un ESP32 classique, derrière un pont USB-série CP2104 ou
CH9102 selon les exemplaires. La Metro doit donc être hôte USB et piloter ce pont.
L'exemple d'Espressif ci-dessous vise l'USB natif d'un ESP32-S3 : il sert
d'inspiration, pas de solution.
**A valider :** pilote du pont, passage automatique en mode téléchargement.
**Limite :** alimenté par l'USB, le M5Paper ne s'éteint pas. L'extinction et le réveil
par RTC se testent donc sans cette liaison.

Notons la [documentation](https://github.com/espressif/esp-serial-flasher/blob/master/examples/esp32_usb_cdc_acm_example/README.md)
montre comment un ESP32-S3 peut flasher un autre ESP. [D'autres exemples](https://github.com/Dzarda7/esf-demo)
sont disponibles.

Un examen du code [d'esptool](https://github.com/espressif/esptool) a montré :

Le flashage d'un ESP32 est un protocole série simple, sans cryptographie par défaut.

#### Ce qui se passe

1. On met la puce en mode téléchargement : G0 à la masse pendant qu'on relâche le reset
   (broche EN).
2. On échange des paquets sur le port série : une synchronisation, puis « efface cette
   zone », puis des blocs de 1 Ko.
3. Chaque bloc porte un contrôle d'erreur très basique (un XOR des octets). Un MD5 final,
   facultatif mais conseillé, vérifie l'ensemble.
4. On redémarre la puce.

Le chargeur qui répond est gravé dans la ROM de la puce
([protocole documenté par Espressif](https://docs.espressif.com/projects/esptool/en/latest/esp32s3/advanced-topics/serial-protocol.html)).
Un firmware raté ne l'efface donc pas. La cryptographie (secure boot, chiffrement de
la flash) ne s'active que si on la demande, et de façon irréversible : on n'y touche pas.

#### Ce que dit le code d'esptool

Le programme chargé en RAM (stub), la compression et le changement de vitesse sont
facultatifs. Ils servent surtout à aller vite.
Sans eux, un flasheur tient en 200 à 300 lignes de C (estimation de l'agent).
Espressif publie aussi [ESP Serial Flasher](https://github.com/espressif/esp-serial-flasher),
une bibliothèque C sous licence Apache-2.0.
esptool, lui, est sous GPL.
Les trois fichiers habituels (bootloader, partitions, application) se fusionnent
en un seul avec esptool merge-bin.

#### OTA

Si le flashage par USB/série n'est pas possible ou efficace, un déploiement OTA
via le WiFi est également envisageable.

Avec un _bootloader_ adapté, il est même possible de flasher le firmware via I2C.
Le principe est, par exemple, démontré dans le projet [twiboot](https://github.com/judasgutenberg/twiboot_for_arduino)
pour d'autres processeurs.

## Besoins non-fonctionnels hors UX (NFR)

Cette section contient des "proto-specs" à affiner.

La communication entre la prise et le contrôleur doit s'effectuer en bluetooth.
**Justification :** le WiFi passe sur le réseau local et un point d'attaque
possible, vu les rares/inexistantes mise à jour de la prise.
Même si la prise est le hotspot WiFi, il est toujours possible qu'un voisin s'y connecte
vu la portée du WiFi supérieure au Bluetooth.
**A valider :** l'hypothèse est qu'il est possible de piloter la prise en Bluetooth.
Il y a peu d'exemples de ce type disponible, c'est donc un point à valider. En fonction
de l'expérience, ce besoin devra peut-être être revu.

Pour les allumage/extinction différée, le contrôleur programme l'heure sur la prise
de telle sorte que la prise s'active automatiquement à l'heure voulue.
**Justification :** le contrôleur est alimenté par batterie au lieu du secteur et est,
par nature, moins testé donc moins fiable qu'une prise commerciale.

Néanmoins le contrôleur vérifie à intervale régulièrement la bonne programmation de la
prise. Il peut même la déclencher plus tôt que prévu en réponse à des stimuli extérieur.
**Justification :** le secteur peut tomber, auquel cas l'horloge de la prise doit être
remise à l'heure.
**A valider :** est-ce vraiment une bonne idée ? Si le contrôleur est bogué, il peut
provoquer un mauvais fonctionnement de l'ensemble.

La précision n'est pas critique. On pilote un chauffage, une lampe ou un autre appareil
familial donc un léger écart autour de l'heure programmée n'a aucun effet.
**Justification :** imaginons une lampe programmée  pour s'allumer à 6:00, qu'elle
s'allume à 6:00:00 ou 6:00:23 n'a aucun impact pratique. A la limite, même 5:59 ou 6:01
sont toujours acceptables.

Une dérive de l'horloge doit être détectée et corrigée avant qu'elle n'atteigne 1 minute.
**Justification :** une dérive est cumulative. Imaginons une dérive de 20 secondes par
jour. Après une semaine, on a près de 2 minutes de retard/avance sur la programmation.
En soit c'est passable mais le problème continue d'augmenter. En un mois, on est à 
8 minutes ce qui n'est plus acceptable.

La consommation d'énergie est minimisée pour devoir charger la batterie rarement.
**Justification :** charger la batterie, c'est ennuyeux.
**Solution :** le MCU, le contrôleur d'écran, etc. s'endorment en veille légère ou
profonde dès que possible, tenu compte du besoin de réactivité. La carte s'éteint
dès que possible, tenu compte du besoin de réactivité avec un réveil par RTC.
Voir la solution mise en œuvre dans retimer (https://github.com/psol/retimer).

Le contrôleur n'accepte les connexions entrantes WiFi que dans un mode spécifique.
**Justification :** sécurité, les connexions entrantes ne sont autorisées que lors
d'interactions spécifiques, affichées comme telles à l'écran.
Inspiration : un appareil Bluetooth n'accepte l'appairage qu'après une action spécifique
de l'utilisateur et présente une indication claire du mode spécifique.
**Note :** le controleur peut initier une connexion sortante, vers un serveur NTP.

Pas d'app. Ni le contrôleur, ni la prise dépendent d'une application sur téléphone.
**Justification :** c'est l'essence du projet : pas de distraction au coucher.

Aucun mot de passe dans le dépôt, le firmware, S3 ou les journaux.
**Justification :** sécurité.
**Note :** un mot de passe peut être enregistré non chiffré dans la mémoire du contrôleur.
Le risque, limité à un accès physique au contrôleur, est accepté.

La saisie doit être confirmée par l'affichage écran.
**Justification :** permet une sélection claire et donne confiance dans l'interface.
**Note :** c'est un point d'attention, vu la lenteur de rafraichissement de l'écran
eInk. Dans retimer, il a fallut travailler la sélection accélérée (bouton tenu) pour
la ralentir au rythme de l'écran, tout en assurant une certaine rapidité de sélection.

Rafraîchissement partiel pour la navigation, complet pour la validation.
**Justification :** le rafraîchissement partiel ne redessine que ce qui a changé,
il prend une fraction de seconde et ne clignote pas, ce qui donne une sensation
de réactivité. Le rafraîchissement complet, qui clignote en noir, est plus lent
mais il nettoie les traces laissés par des partiels.

Rafraichissement total toutes les 24 heures.
**Justification :** conseillé par le fabriquant pour la longévité de l'écran.

## Besoins fonctionnels

Cette section contient des "proto-specs" à affiner.

Comme souvent, les besoins fonctionnels sont très simples. La difficulté est sur
les besoins non-fonctionnels d'expérience d'utilisation.

Le contrôleur permet de programmer l'heure d'allumage et d'extinction de la prise.
**Justification :** permettre, la veille, de préparer le matériel électrique pour
le lendemain.

Le contrôleur permet de choisir l'équipement connecté dans une liste comprenant chauffage,
éclairage ou un appareil générique.
**Justification :** une traitement spécifique est possible pour certains équipements.

Le contrôleur permet de programmer plusieurs plages d'allumage/extinction sur une journée.
**Justification :** on peut avoir besoin de plusieurs cas sur une même journée, par
exemple dans un couple, une personne qui se rends au bureau et l'autre qui télétravaille.
**A valider:** la prise peut ne pas supporter ces plages multiples. Dans ce cas,
le contrôleur devra se réveiller après chaque plage pour programmer le suivant.

Deux plages qui se touchent à minuit s'enchaînent sans coupure.
**Justification :** simple application de l'union…

Le contrôleur permet de gérer des modèles de plages, selon les activités prévues.
**Justification :** typiquement les plages varient selon l'activité : télétravail,
se rendre au bureau, congé, week-end, etc. Le contrôleur permet de gérer la définition
de la plage associé à une activité.

Une plage a un nom et un seul intervalle allumage/extinction, dans la journée
(0:00 à 24:00).
**Justification :** en sélectionnant un plage, on choisit un réglage de la prise.

Plusieurs plages peuvent être actives le même jour. Si elles se chevauchent, la prise
reste allumée sur leur union.
**Justification :** le contrôleur calcule l'union plus rapidement qu'un utilisateur.

La mise en service de la prise se fait depuis le contrôleur, sans application, dans
un mode dédié et affiché comme tel : appairage Bluetooth, mise à l'heure, puis coupure
du WiFi de la prise (point d'accès compris). La même procédure sert à remplacer la prise.
**Justification :** un WiFi laissé actif annulerait le bénéfice du Bluetooth.
**A valider :** appairage sans WiFi ni application, reprise après une remise à zéro.

Lorsque la prise contrôle un chauffage, il est possible d'activer un mode optionnel
"préchauffage."
Le contrôleur se réveille quelques minutes avant l'heure prévue, vérifie la température
et, si elle est trop basse, déclenche l'allumage prématuré.
**Justification :** le but est une chaleur confortable à l'heure voulue. Si la température
est trop basse, il faut plus de temps de chauffe pour atteindre la température de confort.

Lorsque la prise contrôle un éclairage, il est possible d'activer un mode optionnel
"lever/coucher de soleil."
Le contrôleur ajuste l'heure d'extinction (le matin) ou d'allumage (le soir) en fonction
du lever/coucher du soleil.
**Justification :** l'éclairage peut s'éteindre quand la lumière naturelle prends
le relai.

L'horloge du contrôleur est correctement réglée.
**Justification :** l'horloge du contrôleur règle la plage attendue.
**Note :** une connexion régulière à un serveur NTP suffit.

Le contrôleur passe automatiquement de l'heure d'hiver à celle d'été, et vice-versa.
**Justification :** évite les erreurs.

Les problèmes restent affichés. Par exemple « Prise injoignable depuis _x_ ».
L'e-ink est parfait pour une alerte qui doit rester visible sans consommer.
**Justification :** confiance dans la solution.

Quand une carte microSD est disponible, le contrôleur tient un journal de ses capteurs.
**Justification :** pour permettre une analyse à postériori, le contrôleur tient
un journal régulier de son capteur de température.

Modifier une plage change tous les jours où elle est active.
**Justification :** l'affichage est le reflet fiable de l'activité de la prise.

Idée future : on pourrait combiner le contrôle de la prise avec une action vers l'appareil
allumé. Par exemple, couplé un émetteur IR ou 433MHz au contrôleur (M5Stack U002, U114),
et après allumage de la prise, envoyer des instructions à l'appareil via son interface
télécommande.

## Buts d'utilisabilité (UX)

Cette section contient des "proto-specs" à affiner.

Modèle mental de l'utilisateur :
L'utilisateur a des horaires de travail flexible. Il a donc besoin de programmer
la prise pour des plages horaires différentes selon l'horaire du jour (ou du lendemain).
L'utilisateur réalise une tâche importante pour le confort, régler correctement
l'allumage, mais à faible charge intellectuelle. Il doit l'a réaliser mais ce n'est pas
sa priorité du moment. L'utilisateur a une information simple mais critique : son horaire.
Télétravail, se rendre au bureau, week-end, congé, etc. et il veut communiquer
cette information avec aussi peu de friction que possible à la prise.
Occasionnellement il va prendre le temps de définir ou modifier les valeurs des plages
prédéfinies. Il peut également les renommer.

Pas de mode pour les actions normales. Un mode peut être utilisé pour des raisons de
sécurité (tel que l'activation de connexion entrante).
**Justification :** une interface qui utilise des modes oblige à ajuster le modèle mental
en fonction de l'activité ce qui introduit de la friction. Pour un besoin aussi simple,
ce ne devrait pas être nécessaire.

Pas de confirmation d'un choix, la temporisation et l'annulation comme mode de travail.
**Justification :** devoir confirmer/enregistrer ses actions, c'est une friction
supplémentaire dans une activité rapide. Le choix doit être enregistré soit immédiatement
soit après une courte temporisation selon la nature de la sélection. Une option
d'annulation sur une pile à _x_ élément permet de corriger rapidement une erreur.
**Note :** il n'est pas obligatoire de persister la pile d'actions entre les sessions.
Ce choix est laissé libre à l'implémentation.
Certaines actions peuvent être enregistrée instantanément, a priori les actions
locales au contrôleur comme la modification d'un réglage. D'autres actions peuvent
bénéficier d'une courte temporisation pour laisser à l'utilisateur le temps de corriger
une éventuelle erreur.

Il doit être possible de verrouiller la saisie. La saisie se verrouille automatiquement
après _x_ minutes d'inactivité.
**Justification :** éviter une fausse manipulation en déposant le contrôleur.
**Note :** ce comportement peut-être combiné avec une mise en veille.

L'information de la prise est affiché de manière fiable. Pendant la veille du contrôleur,
la prise peut se désynchroniser. Le contrôleur relit donc les données de la prise à
l'allumage et présente le comportement tel qu'il est programmé. Le contrôleur ne compte
pas sur sa propre mémoire pour l'affichage (pas de "j'ai programmé la prise pour 6:00
donc elle se déclenchera à 6:00" mais une lecture de confirmation).
**Justification :** la prise n'a pas d'écran mais c'est son comportement qui est important
donc le contrôleur ne peut pas se fier à sa mémoire.

Il est possible d'allumer/d'éteindre la prise avec un bouton bascule dédié.
L'allumage manuel suspend les plages jusqu'à l'extinction manuelle. Il peut durer
plusieurs jours si voulu, chauffage compris.
**Justification :** parfois on a juste besoin d'allumer la prise sans passer par
une plage horaire établie.

Éteindre à la main pendant une plage n'annule que celle-ci. La suivante s'exécute
normalement.
**Justification :** une action manuelle ne doit pas modifier la suite de la programmation.

L'écran se lit de haut en bas, il est structuré en zones d'information :
- un fin bandeau supérieur affiche des informations d'état, comme une jauge
  de temporisation, la connexion à la prise, l'heure, la charge de la batterie
  (icône classique)
- la zone suivante présente la prochaine action de la prise, elle devrait combiner
  les [variantes d'état du logo](https://github.com/psol/chaudavant/blob/main/assets/logo/)
  avec une courte information texte.
  C'est dans cette zone que les confirmations ou les erreurs apparaissent.
- selon l'hypothèse de travail (semainier ou programmation en cours) qui sera retenue,
  on trouve une ou deux zones, tels que décrite dans la section "Choix de la plage"
**Justification :** présenter d'un coup d'œil toute l'information utile.

L'écran montre un état, pas un menu. L'interface est un tableau de bord : toute
l'information est visible sur un seul écran et se modifie directement là où elle
s'affiche. Il n'y a ni menu, ni sous-menu, ni page « programmation » ou « réglages ».
**Justification :** il est normal d'utiliser l'écran pour valider la programmation,
on regarde sans rien toucher. Et si on constate une erreur ou un changement, on touche.
**Exception :** les modes techniques et rares, soit la mise en service de la prise et,
plus tard, la configuration WiFi.

En mode veille ou carte éteinte, l'écran eInk affiche le dernier état stable.
Les informations qui évoluent rapidement, comme l'heure actuelle, ne sont plus affichée.
**Note :** certaines informations, comme l'état de la batterie, se modifient lentement
et peuvent rester afficher en mode veille. Carte éteinte, RTC armé, il ne faut plus
les afficher.

Carte éteinte, RTC armé, le contrôleur se rallume aux plages actives pour synchroniser
son affichage avec la prise. Un léger décalage est acceptable.
**Justification :** quand la prise s'allume, on veut le voir sur le contrôleur.

Une seule liste, à un seul niveau. Pas de sous-menu, pas de « page suivante ».
La manipulation directe à l'écran (éventuellement avec molette déplace la sélection)
modifie l'état.
**Justification :** quatre ou cinq horaires tiennent sur un écran, tous visibles
d'un coup.

Trois plages horaires programmables est le minimum nécessaire. Cinq ou six plages
semble un maximum pratique.
**Justification :** l'interface doit être lisible.
**Note :** quatre plages peut-être le bon compromis.

Chaque plage est représentée par son nom, son heure de début et une barre de 24 heures.
Schéma de principe (1 caractère = 30 minutes, `#` = prise allumée) :
```
                       0           6           12          18          24
[X] Télétravail  6:30  -------------##---------------------------------
[ ] Bureau       5:00  ----------##------------------------------------
[ ] Congé        7:00  --------------####------------------------------
[ ] Extra        7:00  --------------##########------------------------
```
- La barre couvre toujours la journée entière, de 0:00 à 24:00, à la même échelle
  pour toutes les plages : on les compare d'un coup d'œil, même de loin.
- La position du segment indique le moment, sa longueur indique la durée.
- Seule l'heure de début est écrite. L'heure de fin apparaît pendant la
  modification de la plage.
- Le schéma fixe l'information à présenter, pas le graphisme : proportions,
  police, épaisseur et disposition se décident avec les prototypes.
**Justification :** elle se lit d'un coup d'œil, même de loin, et permet de distinguer
les horaires sans lire le texte. C'est du pur noir et blanc, donc idéal pour l'eInk.

## A tester et travailler

### Choix de la plage

Le choix rapide de la plage horaire est le cœur du projet. Le principe est d'avoir
des plages nommées qui seront présentées à l'écran sous forme de boutons bascules.
En appuyant sur un bouton, on active/désactive la plage.
Après une courte temporisation, le contrôleur peut mettre à jour la prise.

Hypothèse 1 :
Afficher la sélection sous forme d'un semainier (ou d'une partie de semaine).
Les _x_ prochains jours s'affichent, sur chaque ligne une série bouton permet de choisir
quelles plages horaires activer pour ce jour.

| Mercredi | **Télétravail** | Bureau     | Congé     | **Extra** |
|----------|-----------------|------------|-----------|-----------|
| Jeudi    | Télétravail     | **Bureau** | Congé     | Extra     |
| Vendredi | **Télétravail** | Bureau     | Congé     | Extra     |
| Samedi   | Télétravail     | Bureau     | **Congé** | Extra     |

Sous cette table, une dernière zone de l'écran permet de modifier la plage sélectionnée.
En cliquant, par exemple, sur "Congé," l'heure de départ et de fin de congé
s'affiche dans la dernière zone qui permet de les modifier instantanément.

Notons que la première ligne est le jour en cours et les _x_ prochains jours
s'affichent sous cette première. Il n'est pas nécessaire de présenter une semaine
entière.

Avantage : l'horaire est souvent connu quelques jours à l'avance. On peut pré-programmer
confortablement.
A valider : la lisibilité à l'écran. La facilité pour modifier la configuration
des plages.

Hypothèse 2 :
Seules les plages horaires s'affichent dans des zones délimitées à l'écran.
Dans chaque zone il est possible d'activer ou de désactiver cette plage horaire.
Il est également possible de modifier directement la définition de la plage.

| Télétravail [ ] 6:30 | Bureau [X] 5:00 |
|----------------------|-----------------|
| Congé [ ] 7:00       | Extra [ ] 7:00  |

Les heures écrites dans ces tableaux servent à la description. À l'écran, chaque plage est
représentée par sa barre de 24 heures.

Avantage : un grand espace peut-être consacré aux plages pré-programmées.
On peut présenter l'information de façon plus lisible et la manipulation est directe.
Inconvénient : il faut penser à programmer la prise tous les jours, si l'horaire change.
Et la raison d'être du produit est que l'horaire change souvent.

Une plage se répète chaque jour jusqu'à désactivation.

Hypothèse 3 :
La taille de l'écran permet de présenter la manipulation directe de l'option 2 dans
un semainier.

### Fiabilité de l'intégration contrôleur/prise

Hypothèses à confirmer par les campagnes de fiabilité :

- En cas d'écart : le contrôleur reprogramme la prise, relit, et n'alerte qu'en
  cas d'échec.
- Après une coupure de courant : la prise reste éteinte. Le contrôleur remet l'heure
  et rallume si la plage est encore en cours.

Les hypothèses sont encore à définir.

### Allumage manuel

La façon de proposer et de signaler l'allumage manuel : « 1 heure », « jusqu'à
extinction », etc.

### Tactile et eInk

La lenteur de rafraichissement de l'écran eInk va obliger à être créatif par rapport
au tactile. Je ne suis pas inquiet pour la sélection d'une plage horaire dans une liste,
on peut utiliser des boutons bascules. Mais d'autres gestes de saisie, comme déplacer
un curseur, risque d'être plus compliqué.
Je note que sur le reMarkable le confort d'écriture vient directement du suivi instantané
du crayon à l'écran. Alors que le reste de l'interface est moins réactif et parait…
lent.
Actions :
- recherche tout azimuth d'un jeu de composants adapté à l'écran eInk, soit des composants
  ESP32, soit des composants d'autres systèmes qui peuvent servir d'inspiration
- construire des prototypes d'interface et les tester, avec pas mal de variantes
- bien synchroniser la sélection au rafraichissement de l'écran
- évaluer une interface mixte, utilisant l'écran et la molette pour certaines actions

### Saisie et mot de passe

La plupart des actions, et certainement toutes les actions courantes, peuvent être
réalisées directement sur le contrôleur.
La seule contrainte risque d'être la saisie de données complexes, comme la configuration
réseau, en particulier les mots de passe (indispensable pour le WiFi). Mais aussi,
encore que de façon moins marquée, les noms des plages horaires.

Option 1 : la liste des plages est compilée avec le firmware, la configuration réseau
est passée par la console lors du lancement (le mot de passe n'est pas dans le code).
Option 2 : la liste des plages et la configuration réseau est passée par la console.
Option 3 : la configuration réseau et la liste des plages est disponible dans un fichier,
le contrôleur monte en mass storage lors d'une connexion USB et permet de faire
le réglage.
Attrayant en principe, souvent difficile à stabiliser vu la variété des éditeurs.
Option 4 : un clavier de saisie sophistiqué à l'écran.
La difficulté, en particulier pour les mots de passe, est de gérer tous les caractères
possibles.
Option 5 : le contrôleur ouvre un réseau WiFi local et passe en mode "WiFi entrant."
A l'écran il affiche un [QR code WiFi](https://github.com/zxing/zxing/wiki/Barcode-Contents#wi-fi-network-config-android-ios-11),
un QR Code avec l'URL (à voir si on peut combiner les deux) et propose un mini-serveur
web integré sur lequel effectuer la saisie.
C'est un mode mais il est justifié par le besoin de sécurité (le contrôleur est moins
sécurisé) et pour une action rare.
Les options 1 et 2 conviennett très bien pour des tests. L'option 5 semble la plus
attrayante à moyen-terme puisqu'elle permet de coller le mot de passe depuis
un gestionnaire de mot de passe.

## Prochaines étapes

Identifier les manques dans ce document pour la réalisation. Il est normal que tout
ne soit pas encore fixé à cette étape de conception, les interrogations deviennent
simplement des tâches à réaliser, telle que tester les hypothèses 1, 2 et 3
de présentation de l'information. Mais s'il manque des informations pour faire
ce découpage en tâche, cela doit être identifié.

Organiser le contenu de ce document, à la fois l'expérience retimer à généraliser
et les éléments nouveaux identifiés en :

- description des besoins
- description de la solution
- découpe en tâches de réalisation
- éventuellement skills
- éventuellement description d'agents pour un flux de travail (relecture, etc.)

Dans la mesure du possible, il faudra identifier les tâches qui peuvent s'exécuter
en parallèle. Par exemple, avec le banc de test HIL, il est possible de mettre au point
l'intégration avec la prise en même temps que l'on évalue l'utilisabilité de telle ou
telle solution.

Fin de document.