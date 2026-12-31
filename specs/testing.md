# Tests

Ce qu'on teste, où, et les compromis acceptés. La conduite d'un essai avec le mainteneur est
décrite dans la skill `manual-test`.

## Répartition

On ne demande à un humain que ce qu'une machine ne peut pas juger.

| Lieu | Ce qu'on y vérifie | Quand |
|---|---|---|
| Hôte | Logique, écrans, comportements et durées, sans matériel | À chaque PR, par GitHub |
| Banc | Intégration du contrôleur et de la prise, durées longues, régressions sur le matériel | Selon le changement |
| Humain | Utilisabilité de ce qui vient de changer ; quelques tests de bout en bout en fin de développement | Séance guidée |

**Le but :** quand le firmware compile et que les tests sur l'hôte passent, l'interface n'a pas régressé. Les textes restent
lisibles et les mêmes gestes donnent les mêmes résultats. Il ne reste à craindre que [le matériel](#ce-que-lhôte-ne-voit-pas) et
les cas que personne n'a décrits.

**Deux questions différentes.** « Est-ce le bon écran ? » demande un humain, une fois. « Est-ce toujours le même ? » se vérifie
sur l'hôte, à chaque PR. Un besoin marqué « humain, une fois » n'est donc pas à refaire, sauf si ce qu'il décrit change.

- Un test se place le plus haut possible dans ce tableau.
- Une vérification d'intégration ne se fait à la main que si elle est unique et plus courte
  que son automatisation.
- Un test déjà prouvé ne se refait pas à la main, sauf si la session le justifie en une
  ligne et que le mainteneur accepte.
- Après un flash, le journal série montre que le firmware démarre. Personne n'a à
  le vérifier à la main.

## Règles

- Un bogue testable sur l'hôte reçoit un test, qui échoue sans la correction. Si la logique
  est mêlée au matériel, on l'en extrait d'abord.
- Avant de modifier une logique risquée, on écrit d'abord les tests qui fixent le
  comportement voulu.
- Le nom d'un test cite le besoin qu'il vérifie : `test_PLG_01_…`. Le test applique le
  critère de satisfaction du besoin.
- Si le critère est une liste, le nom cite aussi le numéro du point : `test_SAI_07_4_…`. Chaque point qu'une machine peut
  juger a un test. `check_identifiers.py` ne contrôle que le besoin : un seul test lui suffit.
- Chaque besoin dont la vérification est « hôte » a au moins un test, dans `test/host/`. En
  attendant, il figure dans `tools/not_yet_tested.txt` avec le ticket qui écrira le test. On
  retire la ligne en ajoutant le test.
- `python3 tools/check_identifiers.py` contrôle cette règle et les identifiants : doublons,
  identifiants retirés, citations dans le code.
- Un firmware temporaire, écrit pour valider un point technique ou fonctionnel, n'a pas
  besoin de cette couverture.
- Le firmware principal n'est livré qu'une fois les tests sur l'hôte passés, avec le même code.

## Tests sur l'hôte

Le firmware y tourne sans matériel : le même code, avec une horloge, un écran, un toucher et une prise simulés. C'est possible
parce que la logique et le dessin [ne dépendent pas du matériel](development.md#logique-et-état). La méthode vient de
[retimer](https://github.com/psol/retimer/blob/master/docs/DEVELOPMENT.md#1-tests-techniques), qui a 28 écrans de référence et
plus de 300 tests sur l'hôte.

Les outils sont dans `test/host/`, avec [leur mode d'emploi](../test/host/README.md). Le framework de test est
[Unity](https://github.com/ThrowTheSwitch/Unity), comme dans retimer. Un débordement de mémoire ou un calcul indéfini fait aussi
échouer le test.

**Essai :** le firmware `trials/screen_layouts`, non modifié, tourne ainsi. Un parcours de huit écrans, avec plus de deux minutes
de temps simulé, prend moins d'une seconde.

| Méthode | Question | Exemples |
|---|---|---|
| [États et événements](#les-états-et-les-événements) | Cet événement mène-t-il au bon état ? | `AFF-04`, `SAI-05` |
| [Parcours](#les-parcours) | Cette suite de gestes donne-t-elle le bon résultat ? | `AFF-01`, `SAI-10` |
| [Temps simulé](#le-temps-simulé) | Cela arrive-t-il au bon moment ? | `AFF-11`, `HOR-01` |
| [Prise simulée](#la-prise-simulée) | La prise fait-elle ce que montre l'écran ? | `EXE-05`, `SAI-11` |
| [Écrans de référence](#les-écrans-de-référence) | L'écran est-il toujours le même ? | `AFF-02`, `AFF-05` |
| [Lisibilité mesurée](#la-lisibilité-mesurée) | L'écran reste-t-il lisible avec d'autres heures et d'autres noms ? | `AFF-10`, `AFF-04` |

### Les états et les événements

- **Table complète :** chaque événement est essayé dans chaque état, y compris ceux où il ne doit rien faire. Un cas
  oublié fait échouer le test.
- **Suites au hasard :** des milliers de gestes et de pannes, tirés au hasard, puis des règles toujours vraies. Par exemple, une
  plage dure au moins 15 minutes (`SAI-08`), et la prise ne reste jamais allumée sans extinction prévue. Le tirage est affiché en
  cas d'échec, pour le rejouer.

### Les parcours

Un parcours est une suite de gestes et d'attentes, avec le résultat voulu. Il touche des points de l'écran, pas des fonctions : il
vérifie ainsi que la zone à toucher est bien là où elle est dessinée.

- **Le doigt :** des tracés enregistrés sur le M5Paper, position et heure, sont rejoués. Ils montrent si un changement du cadran
  gêne un geste qui réussissait (`SAI-10`). Le code qui interprète les gestes ne dépend déjà ni de l'écran ni de l'horloge.
- **La lenteur de l'écran :** l'écran simulé met un temps réglable à dessiner. On vérifie qu'aucun appui n'est perdu et que la
  valeur retenue est celle qu'on voit (`SAI-02`).
- **À faire :** enregistrer ces tracés. Le firmware d'essai ne note aujourd'hui que le résultat. L'outil lit déjà un fichier d'un point
  par ligne : `ms,x,y`.

### Le temps simulé

Le test fournit l'heure. Il avance de 30 jours en un instant, ou s'arrête juste avant et juste après une échéance.

- **Durées à vérifier ainsi :** temporisation, confirmation, fermeture du cadran, veille profonde, réveil périodique, passage à
  demain, heure non vérifiée, allumage manuel d'une heure, WiFi de la prise, minuit, heure d'été.
- **Rien ne change entre deux échéances.** L'état annonce la prochaine. Si l'image change avant, une échéance a été oubliée, et le
  contrôleur en veille montrerait une information fausse (`AFF-05`).
- **Énergie :** on compte les réveils, les dessins et les connexions d'une journée type. La consommation se mesure au banc. Ce compte
  signale ensuite un changement qui la ferait augmenter (`NRJ-01`).

### La prise simulée

Un modèle de la prise garde les tâches, l'heure, l'état de la sortie et l'origine du dernier ordre. Il suit les constats de
[hardware.md](hardware.md#shelly-plug-m-gen3), y compris les pannes : prise qui ne répond pas, liaison coupée entre deux commandes,
coupure de courant, bouton pressé, horloge qui dérive.

- **Le test compare la sortie de la prise à ce que montre l'écran,** pas seulement les messages envoyés.
- **Limite :** le modèle ne vaut que ce qu'on sait de la vraie prise. Les mêmes essais tournent donc aussi au banc, avec elle. Un écart
  corrige le modèle et `hardware.md`.
- **Vérification :** les essais de `trials/plug_schedule`, déjà faits sur la vraie prise, sont rejoués sur la prise simulée. Ils y
  donnent les mêmes résultats, y compris le même nombre d'échecs à l'heure d'été. Ceux de `trials/plug_revision` aussi, pour le compteur de
  modifications, les jours et les années.
- **Défauts à reproduire :** après le passage à l'heure d'été, la prise
  [manque ses tâches](hardware.md#heure-dété--plages-manquées-si-la-prise-passe-seule-le-changement). Sans heure, elle les exécute sur
  une [horloge interne fausse](hardware.md#reprise-après-une-coupure-de-courant). Elle refuse une liste de jours où une virgule suit un
  intervalle, comme `1-14,16-31`, que la documentation permet ([constat](hardware.md#jours-et-années-dune-tâche)).

### Les écrans de référence

L'écran eInk n'a ni animation ni couleur, et le même état donne toujours la même image. Le test dessine donc chaque état important,
puis compare l'image, pixel par pixel, à celle enregistrée dans le dépôt. Un seul pixel différent fait échouer le test.

- **Écrans à enregistrer :** chaque ligne des tableaux de [screen_design.md](screen_design.md) qui décrivent le centre de l'anneau, les
  problèmes et la ligne de la prise. En plus : l'écran verrouillé, déverrouillé et éteint, la feuille, le cadran, 3, 4 et 5 plages, les
  chevauchements et midi. Cela fait environ 40 images.
- **Pas une image par combinaison :** au-delà, plus personne ne les relit. Les autres cas passent par la
  [lisibilité mesurée](#la-lisibilité-mesurée).
- **Format :** une seule image PNG en noir et blanc par écran. GitHub montre alors l'ancienne et la nouvelle dans la PR.
- **Calcul des courbes :** compiler avec `-ffp-contract=off`. Sans cela, le compilateur peut arrondir autrement d'un ordinateur à
  l'autre. À l'essai, 9 pixels changeaient, sans différence visible. Avec un même réglage, deux compilateurs donnent la même
  image.

**Quand une image change,** le test écrit l'ancienne, la nouvelle et leur différence. Dans une PR, elles se téléchargent depuis la page
de l'exécution, sous le nom « differences ». L'agent cherche d'abord pourquoi :

1. **Le changement n'était pas voulu :** c'est une régression. Il corrige le code, pas l'image.
2. **Il était voulu :** la nouvelle image remplace l'ancienne dans la même PR, et l'agent montre les deux au mainteneur.
3. **L'agent hésite :** il montre les deux images et l'endroit qui diffère. Le mainteneur dit si c'est grave.

On ne remplace jamais une image seulement pour faire passer le test.

### La lisibilité mesurée

Une image de référence ne dit rien des autres heures ni des autres noms. Le test dessine donc des centaines d'écrans, sans les
enregistrer, et mesure chacun :

- **Aucun texte n'en touche un autre,** ni un trait, ni le bord de l'écran. Le test connaît la place de chaque texte au moment où il
  le dessine.
- **Les blancs, les tailles de police et les zones à toucher** respectent les mesures de [screen_design.md](screen_design.md).
- **Chaque texte tient dans sa place,** avec le nom de plage le plus long permis. Cette longueur
  [reste à fixer](screen_design.md#à-régler).
- **L'anneau** respecte les points 2 à 4 d'`AFF-10` : surfaces, blanc entre deux plages, plage de midi en une seule pièce.

**Essai :** avec 178 horaires et le dessin actuel, il reste toujours au moins 5 pixels autour des textes. Avec un nom trop
long, l'écart tombe à 1 pixel : la mesure voit bien le défaut. La surface d'une heure varie de moins de 1 % entre le matin
et l'après-midi.

**Limite :** ces mesures protègent un dessin déjà jugé lisible sur le M5Paper. Elles ne disent pas qu'un nouveau dessin l'est.

**Écarté :** relire l'écran par reconnaissance de caractères. Le test connaît déjà les textes et leur place, et la plupart suivent
une courbe.

### Ce que l'hôte ne voit pas

| Risque | Où le vérifier |
|---|---|
| Traces, contraste et vitesse du vrai écran | Humain, si le mode de dessin change |
| Précision du toucher et calibration | Humain, si le pilote du toucher change |
| Bluetooth, WiFi, horloge RTC, flash, microSD | Banc, si le composant change |
| Veille, extinction et réveil | Banc, sans la liaison USB |
| Mémoire et vitesse sur l'ESP32 | Banc, si l'interface ou un composant change |
| Comportement de la vraie prise | Banc, avec les mêmes essais que la prise simulée |

## Ce qui reste à un humain

Tout se fait une fois, pendant la mise au point, et se refait seulement si le dessin ou le geste change.

| Besoin | Question |
|---|---|
| `AFF-02` | Trouve-t-on chaque information sans aide ? |
| `AFF-04`, `AFF-17`, `AFF-16`, `SRV-04` | Comprend-on les messages ? |
| `AFF-10` | À bout de bras, voit-on combien de plages sont choisies ? |
| `AFF-14` | Remarque-t-on l'alerte ? |
| `SAI-02`, `SAI-10` | Le geste est-il agréable et prévisible ? |
| `SAI-06` | Contrôleur en veille ou éteint, le toucher est-il sans effet ? |
| `HYP-08` | Rallumer à la molette gêne-t-il, après une semaine ? |

Les essais du [dessin de l'écran](screen_design.md) et du [cadran](time_control_trials.md) ont déjà répondu en partie. On ne les
refait pas.

## Banc de test

Le banc sépare deux questions qu'un essai manuel mélange : l'interface est-elle bonne, et la
prise obéit-elle ? Il fait tourner des essais de plusieurs heures sans occuper le Mac ni le
mainteneur.

```mermaid
flowchart LR
    mac[Mac] -- USB --> metro[Metro ESP32-S3]
    metro -- USB --> paper[M5Paper]
    paper -. Bluetooth .-> plug[Prise]
    metro -. Bluetooth .-> plug
    plug --> psu[Alimentation RS-15-5]
    psu --> opto[Optocoupleur]
    opto -- GPIO --> metro
```

L'alimentation RS-15-5 abaisse la tension du secteur. Le Metro voit donc si la prise est
allumée, sans se fier à ce qu'elle annonce.

- **Un firmware d'essai par question.** L'un teste l'interface sans prise, l'autre teste la
  prise sans interface.
- **Liaison USB :** le Metro donne des instructions au M5Paper ou le flashe.
- **Montage simplifié, M5Paper seul :** un voltmètre M5Stack relié en I2C lit la sortie de
  l'alimentation.
- **Limite :** alimenté par USB, le M5Paper ne s'éteint pas. L'extinction et le réveil par
  l'horloge RTC se testent sans cette liaison.

### Banc simplifié

Le Metro simule le contrôleur et se connecte directement à la prise. Une lampe y est branchée. Ni le M5Paper, ni l'alimentation, ni
l'optocoupleur ne servent.

```mermaid
flowchart LR
    metro[Metro ESP32-S3] -. "Bluetooth 4.2 : ordres et lecture de l'état" .-> plug[Prise]
    plug --> lamp[Lampe]
```

- **Comme le contrôleur :** le Metro se limite au Bluetooth 4.2, le seul que gère le M5Paper
  ([compromis](#bluetooth-essayé-dabord-sur-le-metro)). Le M5Paper reste libre pour les essais d'utilisabilité.
- **État lu dans la prise :** le Metro demande à la prise si elle est allumée, et note la réponse avec l'état prévu et l'heure.
- **Pourquoi s'y fier :** le mainteneur a comparé la lampe à l'état annoncé, et les deux concordaient à chaque fois : ordre direct, tâche
  programmée, bouton et coupure de courant.
- **Déroulement d'un essai :** le mainteneur confirme une fois que la lampe suit la prise, puis l'essai continue sans lui.
- **Sans le Mac :** il ne sert qu'à flasher le Metro et à lancer l'essai. Un essai long tourne sur un chargeur USB, et ses relevés
  se lisent par WiFi.
- **Firmwares :** `trials/plug_ble` pour la liaison, `trials/plug_schedule` pour la programmation.
- **Limites :** le Metro ne voit pas la sortie réelle. Une panne où la prise s'annonce allumée sans l'être lui échapperait, comme une
  coupure plus courte que l'intervalle entre deux lectures. L'interface n'est pas essayée. Le banc complet n'a pas la première limite.

### Les mêmes parcours sur le M5Paper

**À valider.** Un firmware d'essai reçoit les gestes par USB et renvoie l'image qu'il a en mémoire. Le banc rejoue ainsi les
[parcours](#les-parcours) de l'hôte sur le vrai contrôleur, et compare les images. On voit alors un défaut de mémoire ou de vitesse que
l'hôte ne montre pas.

- **Limite :** les gestes ne passent pas par l'écran tactile, et l'image n'est pas celle que montre l'écran eInk.
- **À prévoir :** l'ESP32 peut arrondir les courbes autrement. Il faudra peut-être accepter quelques pixels d'écart.
- Le firmware principal ne contient pas ces commandes.

### Flasher le M5Paper depuis le Metro

Utile pour enchaîner plusieurs firmwares sans intervention. À valider : le Metro doit être hôte
USB, piloter le pont USB-série du M5Paper (CP2104 ou CH9102) et le faire passer en mode
téléchargement.

- **Piste retenue :** [ESP Serial Flasher](https://github.com/espressif/esp-serial-flasher), une
  bibliothèque C d'Espressif sous licence Apache-2.0. Ses exemples visent l'USB natif d'un
  ESP32-S3 : ils inspirent, sans convenir tels quels.
- **Autre piste :** la mise à jour par WiFi (OTA).
- **À garder en réserve :** le flashage par I2C, avec un chargeur de démarrage adapté.
  [twiboot](https://github.com/judasgutenberg/twiboot_for_arduino) en montre le principe sur
  d'autres processeurs. Il faudrait le réécrire pour l'ESP32.
- **Sans danger :** le chargeur de démarrage est gravé dans la puce, un firmware raté ne
  l'efface pas. On n'active jamais le démarrage sécurisé ni le chiffrement de la flash : c'est
  irréversible.
- **Licence :** esptool est sous GPL. On peut s'en inspirer, sans recopier son code.

### Campagne de fiabilité

Une campagne longue occupe la prise plusieurs jours, donc le produit ne peut pas servir pendant
ce temps. Elle se fait après la v1. En v1, le banc ne sert qu'à des essais courts, d'une journée
au plus. Un critère qui porte sur une durée plus longue se vérifie en la simulant ou en l'accélérant.

## Compromis acceptés

### Bluetooth essayé d'abord sur le Metro

Il n'y a qu'un M5Paper. Les échanges Bluetooth avec la prise s'essaient donc d'abord sur le
Metro, pendant que le M5Paper sert aux essais d'utilisabilité.

- **Pourquoi c'est valable :** la prise se pilote par des messages JSON-RPC
  ([constat](hardware.md#pilotage-en-bluetooth-sans-appairage)). Le même code peut tourner sur les deux cartes : l'exemple `blecent` d'ESP-IDF prend en
  charge l'ESP32 et l'ESP32-S3.
- **Condition :** le code d'essai se limite au Bluetooth 4.2. Le Metro (ESP32-S3) gère aussi
  le Bluetooth 5, mais pas le M5Paper (ESP32).
- **Vérifié ensuite sur le M5Paper :** les mêmes commandes passent, y compris après une veille profonde
  ([constat](hardware.md#pilotage-de-la-prise-en-bluetooth)).
- **Reste à vérifier sur le M5Paper :** la consommation, la portée et la mémoire disponible avec l'interface.
- **Écarté pour l'instant :** un deuxième M5Paper, à cause du coût et du délai. À revoir si
  ces vérifications ou le banc bloquent les essais d'utilisabilité.

## Moyens disponibles

- Un thermomètre permet de surveiller l'échauffement de la prise, pour les essais où il
  compte. L'alimentation RS-15-5 du banc est une charge très faible : la mesure n'a
  d'intérêt qu'avec une vraie charge, comme un chauffage.
