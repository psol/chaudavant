# Matériel

Ce que nos essais nous apprennent sur le matériel, en complément des fiches techniques,
y comprends des recherches réalisées et guidées suites à nos essais. On ne recopie pas
une fiche technique : on y renvoie. Une recherche coûteuse à refaire y a aussi sa place,
avec la mention « aucun essai ».

## Format

```markdown
### Titre du constat

Ce qui a été observé.

**Essai :** date, matériel, firmware et conditions.
**Certitude :** mesuré, observé une fois ou supposé.
```

Un point impossible à tester de façon réaliste se note ici comme « non vérifié »,
avec sa raison.

## M5Paper v1.1

### Appui long pour allumer le contrôleur

Contrôleur éteint, il faut appuyer environ 2 secondes sur la molette. Un appui bref ne suffit pas.

**Essai :** 2026-12-28, à la main. Firmware non noté.

**Certitude :** observé une fois, conforme à la
[fiche technique](https://docs.m5stack.com/en/core/Paper_v1.1).

### Mesure de la batterie

Le M5Paper peut mesurer la tension de sa batterie, sur GPIO35, à travers un pont qui la divise par deux. Il ne sait pas si
elle est en charge, ni quel courant elle fournit. Le niveau en % se calcule donc à partir de la tension.

**Source :** [documentation de M5Stack](https://docs.m5stack.com/en/arduino/m5paper/battery) et code de
[M5EPD](https://github.com/m5stack/M5EPD/blob/main/src/M5EPD.cpp).

**Certitude :** documenté, pas encore essayé. À mesurer au banc : la tension à laquelle le contrôleur ne se réveille plus.

### Vitesse de l'écran

La durée d'un dessin dépend du mode, presque pas de la taille de la zone : un petit repère prend
presque autant de temps que tout l'écran.

| Mode, avec son numéro dans le contrôleur d'écran IT8951 | Zone de 48 × 48 | Tout l'écran |
|---|---|---|
| A2 (6) | 136 ms | 150 ms |
| DU (1) | 236 ms | 250 ms |
| DU4 (7) | 292 ms | 306 ms |
| GL16 (3) | 448 ms | 462 ms |
| GC16 (2) | 448 ms | 461 ms |

Le transfert de l'image s'ajoute : 0,5 ms pour cette petite zone et 53 ms pour tout l'écran, avec
un bus à 40 MHz comme dans M5GFX. À 10 MHz, comme dans M5EPD, il faut 1,2 ms et 209 ms.

L'effacement complet (INIT) prend environ 1,1 seconde.

**Essai :** 2026-12-29, firmware temporaire `screen_speed`, à 24 °C, alimenté en USB. Six dessins
par cas, durée mesurée de la commande à la fin annoncée par le contrôleur d'écran.

**Certitude :** mesuré. L'effet d'une autre température n'est pas vérifié.

### Noms des modes 6 et 7 inversés dans M5EPD

Le mode 6 est A2 et le mode 7 est DU4. M5EPD et M5GFX leur donnent les noms inverses. Avec ces
bibliothèques, on choisit donc le mode par son numéro.

En demandant 16 gris à chaque mode, le mode 6 n'affiche que du noir, et le mode 7 trois teintes de
gris. Le mode 6 est aussi le plus rapide. C'est ce qu'on attend de A2 et de DU4, comme dans
[un autre pilote de l'IT8951](https://unpkg.com/it8951@0.1.1/docs/enums/_it8951_.waveform.md).

**Essai :** 2026-12-29, même firmware, à l'œil pour les gris.

**Certitude :** observé une fois, cohérent avec les durées mesurées.

### Dessins simultanés

- **Zones séparées, même mode :** les dessins se chevauchent dans le temps, jusqu'à 12 à la fois
  en DU, sans atteindre de limite. M5EPD attend toujours la fin du dessin précédent : c'est un
  choix de la bibliothèque, pas une limite du matériel.
- **Zones séparées, modes différents :** un dessin en A2, lancé pendant un GC16, a attendu la
  fin du GC16.
- **Même zone :** le contrôleur d'écran accepte le second dessin sans attendre, mais l'écran se
  couvre de traces et devient illisible. Il faut attendre la fin du premier.

**Essai :** 2026-12-29, même firmware. Les traces sont vues à l'œil.

**Certitude :** mesuré en DU, observé une fois pour les modes différents et pour la même zone.

### Suivi du doigt et traces

- **Suivi :** en A2, un cadre de 160 × 160 pixels, plus large que le doigt, suit de façon
  acceptable un glissé sur la largeur de l'écran. Il décroche dans les gestes amples et rapides.
- **Traces :** le glissé laisse des traces. Redessiner en GC16 la seule zone parcourue, 300 ms
  après le lâcher, les efface sans faire clignoter le reste. En GL16, il en reste.
- **Un appui à la fois :** ne redessiner en GC16 que les zones changées ne laisse pas de trace visible, même après une dizaine
  d'appuis ou le passage de l'heure au logo. De l'appel au dernier pixel, il faut 530 à 710 ms, dont 80 à 260 de transfert.
- **Redessiner une image identique :** en GC16, tout l'écran clignote, même si aucun pixel ne change (vu le 2027-01-02). Le contrôleur d'écran ne
  garde donc pas les pixels inchangés de lui-même. Une [fiche d'E Ink](https://www.waveshare.com/w/upload/c/c4/E-paper-mode-declaration.pdf) le
  laissait espérer, avec une commande de dessin partiel.
- **Toucher :** le contrôleur tactile GT911 donne une position toutes les 21 ms environ pendant un
  glissé, bien plus vite que l'écran.
- **Calibration :** sans elle, le toucher s'écarte de quelques pixels de la croix visée, et jusqu'à
  17 pixels, soit environ 2 mm. Cet écart comprend l'imprécision du doigt.

**Essai :** 2026-12-29, même firmware, au doigt, écran en paysage, après une calibration du
toucher. Pour « un appui à la fois » : 2027-01-01, firmware `trials/day_screen`, en portrait.

**Certitude :** observé une fois pour le suivi, les traces et la calibration, mesuré pour la cadence
du toucher.

### Pilotage de la prise en Bluetooth

Ce qui marche depuis le Metro marche aussi depuis le M5Paper, avec le même code : commandes directes,
réglage de l'heure, envoi, relecture, modification et effacement des tâches. La prise exécute les tâches
reçues : elle s'allume et s'éteint à l'heure, et annonce une tâche comme [origine](#origine-du-dernier-ordre).

- **Reconnexion après la veille profonde :** 31 sur 31, chacune du premier coup, dont une après 30 minutes
  de veille (`EXE-04`).
- **Durée éveillé :** environ 2 secondes pour se reconnecter et relire l'état et l'heure, 5 secondes pour
  modifier une plage, en effacer une autre et tout relire, 17,5 secondes pour envoyer 20 tâches et les relire.
- **Mémoire libre :** au moins 194 Ko pendant l'essai, sans l'interface du produit.

**Essai :** 2026-12-30, firmware `trials/plug_paper`, alimenté en USB, prise en firmware 1.8.99 avec une
lampe, signal reçu à -63 dBm. La lampe est vue allumée une fois, puis l'essai se fie à ce que la prise annonce.

**Certitude :** mesuré. La portée, le fonctionnement sur batterie et la consommation ne sont pas essayés.

### Bluetooth, WiFi et écran ensemble : juste assez de mémoire interne

L'ESP32 a une mémoire interne rapide, mais petite. Le M5Paper y ajoute une mémoire externe de 8 Mo, la PSRAM, plus lente
(SPI, [débits comparés](screen_memory_research.md#trois-mémoires-trois-vitesses)). Le Bluetooth, le WiFi et l'écran marchent ensemble si l'on choisit
ce qui va dans chacune.

**Les données fixes n'ont droit qu'à une partie de la mémoire interne.** Le reste ne se réserve qu'une fois le firmware démarré. Une image de
l'écran (63 Ko) ne tient plus dans les données fixes, à côté du Bluetooth et du WiFi : l'édition de liens échoue.

**Une image en mémoire interne prend presque toute la marge.** Il n'y a pas la place d'une seconde : une fois la première réservée, le plus grand
bloc libre fait 47 Ko, avant même de démarrer le Bluetooth.

**La mémoire externe (SPI) est lente quand on lit une image en colonnes.** L'écran est monté en paysage : pour lui envoyer une page en portrait, le
firmware la lit ainsi. Par bandes de 32 lignes, qui tiennent dans le cache du processeur, la différence disparaît presque.

| Sur une image entière | En mémoire interne | En mémoire externe |
|---|---|---|
| La lire en colonnes, point par point | 121 ms | 985 ms |
| La même lecture, par bandes de 32 lignes | 120 ms | 125 ms |
| La dessiner | 64 ms | 80 ms |
| La comparer, ligne par ligne, à une copie en mémoire externe | 11 ms | 16 ms |

**La page peut donc aller en mémoire externe, sans ralentir l'écran.** La troisième colonne est la solution retenue. Elle lit aussi la page octet par
octet, au lieu de point par point.

| | Page en mémoire interne, envoyée en une fois | Page en mémoire externe, par bandes de 32 lignes | Bandes de 128 lignes, 8 points à la fois |
|---|---|---|---|
| Envoyer tout l'écran | 224 ms | 248 ms | 97 ms |
| Envoyer un changement de l'écran du jour | 48 ms | 65 ms | 52 ms |
| Envoyer un pas du cadran | 49 ms | 63 ms | 53 ms |
| Un pas du cadran, jusqu'à la fin du dessin | 180 ms | 179 ms | 169 ms |
| Mémoire interne libre, au pire | 33 Ko | 97 Ko | 98 Ko |

**Le WiFi ne démarre pas avec ses réglages d'origine.** Ils réservent de quoi recevoir un gros débit, alors qu'il ne sert qu'à lire l'heure. Les
réglages qui marchent sont dans `trials/plug_exchange/sdkconfig.defaults.esp32`. Ils réduisent ces réserves, et placent d'abord en mémoire externe
celles du WiFi et une partie de celles du Bluetooth.

| Mémoire interne libre | Page en mémoire interne | Page en mémoire externe |
|---|---|---|
| Écran en marche | 98 Ko | 160 Ko |
| Puis le Bluetooth | 79 Ko | 142 Ko |
| Au pire, pendant un échange avec le WiFi | 34 Ko | 98 Ko |
| Au pire, si les réserves réduites du WiFi et du Bluetooth restent en mémoire interne | 2 Ko | Non mesuré |

Le choix qui en découle est dans [la conception](design.md#les-deux-images-de-lécran). Les autres pistes étudiées et leurs sources sont dans les
[résultats de recherche du 2 janvier 2027](screen_memory_research.md).

**Essai :** 2027-01-01, `trials/plug_exchange` sur le M5Paper avec la vraie prise. 10 redémarrages sur 10 sont suivis d'une synchronisation,
en 3,3 à 3,7 secondes, et 5 lectures de l'heure sur 5 réussissent, avec un signal WiFi faible (-87 dBm).

**Essai de la page en mémoire externe :** 2027-01-02, même firmware, modifié pour comparer les deux solutions, avec un doigt simulé sur le
cadran. Les durées d'envoi sont des médianes, de 3 envois pour tout l'écran et de 23 à 27 pour le reste. Aucun plantage.

**Certitude :** mesuré en 9 minutes, puis en 4 minutes par solution. Une cinquantaine d'octets semblent perdus à chaque lecture de l'heure, ce qui reste à vérifier.

### Serveur web dans le M5Paper

Le contrôleur peut ouvrir son propre réseau WiFi et servir des pages à un téléphone pendant qu'il parle à la prise en Bluetooth, sans arrêter le
programme normal. La marge de mémoire est étroite. Un mode à part, où il redémarre sans l'écran ni la boucle principale, en libère beaucoup, mais ne
rend pas les pages plus rapides.

| | À côté du programme normal | Mode à part |
|---|---|---|
| Mémoire interne libre, au pire, avec la page en mémoire interne | 18 Ko | 113 Ko |
| Pages servies | 100 sur 100 | 98 sur 100 |
| Lire 12 Ko, puis en enregistrer 1 | 0,3 s | 0,3 s |
| Le plus long | 11 s | 11 s |
| Connexions à la prise pendant ce temps | 41 sur 41 | 18 sur 18 |

- **Une page attend parfois jusqu'à 11 secondes.** Le manque de mémoire n'est pas en cause, puisque les deux modes font de même. C'est sans doute le
  partage de l'antenne avec le Bluetooth : l'essai cherchait la prise presque sans arrêt.
- **Un téléphone quitte ce réseau de lui-même,** pour revenir à celui de la maison, car il n'y trouve pas internet.

**Essai :** 2027-01-01, `trials/plug_exchange`, commandes `web` et `web alone`, avec un téléphone et la vraie prise. HTTP sans chiffrement, 4
connexions au plus.

**Certitude :** mesuré une fois dans chaque mode. Une prise en 2.x, qui rejoindrait aussi ce réseau, n'est pas essayée.

### État enregistré en flash malgré des arrêts brusques

L'état du contrôleur, [une entrée de NVS en JSON](design.md#conservation-de-létat), se relit après un arrêt brusque juste après un changement. On
retrouve l'ancien état ou le nouveau, jamais autre chose.

- **Arrêts :** 40 sur 40 suivis d'une relecture réussie. Dans 12 cas, l'ancien nom de la plage est resté. Dans les 28 autres, c'est le nouveau.
- **État illisible :** abîmé exprès, il est refusé et noté au journal. Les plages d'exemple reviennent, et aucune prise n'est en service. Après
  un autre redémarrage, c'est toujours le cas. La prise remise en service, elle est retrouvée au démarrage suivant.
- **Durée d'un enregistrement :** de 8 à 91 ms, 21 ms en médiane au second essai.
- **Mémoire interne libre, au pire :** 32 Ko, pendant un essai avec l'écran, le Bluetooth et le WiFi.

**Essai :** 2027-01-02, `trials/plug_exchange` sur le M5Paper avec la vraie prise, commandes `trial.py state`, deux fois, et `trial.py lost`.
Chaque arrêt tombe au hasard, moins d'une demi-seconde après la saisie d'un nom.

**Certitude :** observé sur deux essais, le même jour, et une seule fois pour l'état illisible. Le processeur est arrêté par l'USB, mais la flash garde son alimentation : une batterie qui se vide n'est
pas essayée. Rien ne montre qu'un arrêt est tombé pendant l'écriture elle-même.

### Application de 1,5 Mo sur le M5Paper

Avec l'écran, le cadran, le Bluetooth et le WiFi, l'application fait 1,4 Mo. Avec un petit serveur web, elle dépasse la partition de 1500 Ko des
autres firmwares d'essai. Le firmware principal demande donc une partition plus grande : la flash du M5Paper fait 16 Mo.

**Certitude :** mesuré à la compilation, avec ESP-IDF 6.1.1.

### Dérive de l'horloge pendant la veille profonde

L'horloge interne de l'ESP32 n'est pas assez juste pour tenir l'heure pendant la veille. Après 30 minutes, elle
avance de 16 secondes, soit environ 0,9 %, et le M5Paper se réveille trop tôt d'autant. À ce rythme,
l'erreur atteindrait 4 minutes en 8 heures. Au réveil, il faut reprendre l'heure ailleurs, par exemple dans
l'horloge RTC du M5Paper, [bien plus juste](#dérive-de-lhorloge-rtc-contrôleur-éteint).

**Essai :** même essai, avec l'horloge interne par défaut (`CONFIG_RTC_CLK_SRC_INT_RC`). Écart mesuré avec
l'heure de la prise, confirmé par celle du Mac. Température non relevée.

**Certitude :** observé une fois.

### Mise à l'heure par un serveur de temps

Le M5Paper rejoint le WiFi, lit l'heure et coupe le WiFi en 1,7 à 2,8 secondes. Son heure s'écarte ensuite de moins d'une seconde de l'heure exacte.

- **Horloge RTC externe :** elle se règle et se relit. Elle garde l'heure pendant une minute de veille profonde, et le contrôleur la
  reprend au réveil. Pour le vérifier, l'essai l'a d'abord avancée de 5 minutes : au réveil, le contrôleur avait bien 5 minutes d'avance.
- **Avant son premier réglage,** elle ne donne pas d'heure utilisable, et le contrôleur le reconnaît.
- **Mauvais mot de passe :** le contrôleur annonce une connexion refusée.
- **Mémoire libre :** au moins 209 Ko pendant l'essai, sans l'interface du produit ni le Bluetooth.

**Essai :** 2026-12-31, firmware `trials/controller_clock`, alimenté en USB, heure comparée à celle du Mac, elle-même à moins de
0,1 seconde d'un serveur de temps.

**Certitude :** mesuré sur quatre lectures. Sur batterie ou réseau hors de portée : pas essayé.

### Dérive de l'horloge RTC, contrôleur éteint

L'horloge RTC externe (BM8563) retarde d'environ 3,1 secondes par jour, soit 36 millionièmes. Elle garde l'heure contrôleur éteint,
débranché, et ne la signale jamais comme douteuse.

- **Sans serveur de temps :** la prise [avance de 2,8 secondes par jour](#dérive-de-lhorloge-de-la-prise). L'écart entre les deux grandit
  donc de 6 secondes par jour environ, et atteint 60 secondes en une dizaine de jours. L'horloge RTC seule s'écarte de 60 secondes de
  l'heure exacte en 19 jours.
- **Réveil :** son minuteur rallume le contrôleur éteint. Réglé sur 30 minutes, il sonne la première fois après 28 à 29 minutes, puis
  toutes les 30 minutes, à la seconde près. Aucun des 35 réveils de l'essai ne manque.
- **Alimentation :** d'après le [schéma](https://m5stack.oss-cn-shenzhen.aliyuncs.com/resource/docs/schematic/Core/m5paper/M5_PAPER_SCH.pdf),
  elle est branchée directement sur la batterie, sans pile à elle. Batterie vide, l'heure serait donc perdue.

**Essai :** 2026-12-31 et 2027-01-01, firmware `trials/rtc_drift`, débranché pendant 17,6 heures, entre 21 et 25 °C. L'heure est réglée une fois,
puis comparée au début et à la fin à celle du Mac, elle-même à moins de 0,02 seconde d'un serveur de temps. Un premier essai
de 41 minutes donne la même dérive.

**Certitude :** mesuré sur un M5Paper, à température ambiante. La veille profonde n'est pas essayée : l'alimentation de l'horloge y est la
même, la dérive devrait l'être aussi. L'indicateur d'heure douteuse après une batterie vide n'est pas vérifié : pour couper l'horloge à coup
sûr, il faudrait ouvrir le boîtier.

## Shelly Plug M Gen3

Sauf mention contraire, essais du 2026-12-29 : une prise neuve en firmware 1.8.99-plugmg3prod0,
pilotée par le Metro limité au BLE 4.2, à quelques mètres, avec une lampe. Le firmware d'essai est
`trials/plug_ble`.

### Pilotage en Bluetooth sans appairage

La prise s'allume, s'éteint et se relit sans appairage, WiFi et point d'accès coupés. Une fois
coupé, son réseau n'apparaît plus dans la liste des WiFi (`SEC-01`). Une session complète, avec
2 secondes d'allumage, dure environ 5 secondes. La fermeture du Bluetooth 15 minutes après le
démarrage, décrite par la
[documentation](https://shelly-api-docs.shelly.cloud/gen2/ComponentsAndServices/Sys), ne s'est pas
produite.

La prise répond aussi après 3 h 14 sans connexion, et plus de 24 heures après son démarrage.

**Essai :** 14 sessions en 66 minutes, puis une session après 35 minutes de silence. Avec
`trials/plug_schedule`, une session après 3 h 14 de silence, puis des sessions pendant 24 heures, au
moins toutes les 30 minutes, sans échec de connexion. Un silence d'une nuit ou plus n'est pas essayé.

**Certitude :** mesuré.

### Tâches exécutées sans serveur de temps

Un réglage de l'heure en Bluetooth (`Sys.SetTime`) suffit pour que la prise exécute ses tâches, sans
jamais avoir rejoint un réseau (`EXE-01`). Le fuseau horaire se règle aussi en Bluetooth.

- **Capacité :** elle a accepté 20 tâches, le maximum documenté, soit 10 plages. Trois plages observées,
  toutes exécutées.
- **Changement de programmation :** après l'envoi d'une nouvelle programmation, plus courte que la
  précédente, seule la nouvelle s'exécute (`EXE-03`). Une tâche effacée ne laisse pas de trace.
- **Minuit :** avec l'envoi du lendemain avant minuit, la sortie reste allumée d'un jour à l'autre
  (`PLG-03`). Une coupure de moins de 7 secondes, entre deux relevés, aurait pu échapper à l'essai.
- **Répétition :** la même journée s'exécute trois fois avec un seul envoi, en avançant l'heure de la
  prise pour simuler les jours. À l'heure réelle, l'essai a duré 24 heures.
- **Sortie :** effacer ou envoyer des tâches ne change pas l'état de la sortie. Si on efface une
  extinction à venir, la prise reste allumée.
- **Heure avancée :** régler l'heure ne rattrape pas une tâche sautée. En passant de 10:01 à 10:30, la
  prise n'exécute pas sa tâche de 10:20.

**Avec ou sans date, au choix :**

- **Sans date,** une tâche se répète chaque jour.
- **Avec un jour et un mois,** une tâche du lendemain ne s'exécute ni le jour même, ni le surlendemain.

**Tout remplacer ou non, au choix :**

- **Tout effacer, puis renvoyer** prend environ 15 secondes pour 20 tâches, pendant lesquelles la
  programmation est incomplète.
- **Tâche par tâche,** on peut en ajouter, en modifier ou en effacer une sans toucher aux autres. Demain
  change ainsi pendant une plage d'aujourd'hui, sans effet sur elle.

**Essai :** 2026-12-29 et 2026-12-30, firmware `trials/plug_schedule`, 159 relevés à l'heure simulée et
63 à l'heure réelle, sans échec. Le Metro se connecte juste avant et juste après chaque changement prévu,
et laisse la prise seule entre-temps. Chaque changement est donc constaté à 20 secondes près, ou une
minute à l'heure réelle.

**Certitude :** mesuré. La répétition sur trois jours réels n'est pas essayée.

### Compteur de modifications de la programmation

La prise compte les changements de sa programmation. `Schedule.List` donne ce compteur (`rev`), `Sys.GetStatus` aussi
(`schedule_rev`), avec la même valeur.

- **Il augmente de 1** à chaque tâche ajoutée, modifiée, désactivée ou effacée. Une modification identique compte aussi, comme
  `Schedule.DeleteAll` sans aucune tâche.
- **Il ne change pas** quand la prise refuse un ajout, exécute une tâche, reçoit l'heure, le fuseau ou un ordre en Bluetooth, ni
  à l'appui sur le bouton.
- **Il est conservé** après un redémarrage demandé en Bluetooth et après une coupure de courant.

**Essai :** 2026-12-31, firmware `trials/plug_revision`, depuis le M5Paper.

**Certitude :** mesuré pour l'exécution des tâches, observé une à trois fois pour les autres cas.

### Jours et années d'une tâche

Une tâche peut être limitée à certains jours et à certaines années. La prise n'accepte pas toutes les écritures que permet la
[documentation](https://shelly-api-docs.shelly.cloud/gen2/ComponentsAndServices/Schedule) :

| Écriture | Réponse de la prise |
|---|---|
| Jours du mois un par un : `1,2,3` jusqu'à 30 jours | Acceptée, le jour absent est sauté |
| Un seul intervalle : `1-14` | Acceptée, seuls ces jours s'exécutent |
| Jours de la semaine un par un : `0,1,2,3,4,6` ou `SUN,MON,TUE,WED,THU,SAT` | Acceptée, le jour absent est sauté |
| Intervalle suivi d'une virgule : `1-14,16-31` ou `1-3,5` | Refusée, pour les jours du mois ou de la semaine, les heures et les mois |
| Virgule puis intervalle : `1,3-5` | Acceptée, exécution non essayée |

- **Années :** avec un septième champ `2026-2199`, une tâche s'exécute quand l'heure est connue. Elle ne s'exécute pas quand l'heure est
  inconnue, car l'[horloge interne](#reprise-après-une-coupure-de-courant) repart en 2025. Sans ce champ, la même tâche s'exécute.
- **Taille :** 20 tâches passent avec 30 jours un par un, les années et une durée. Leur relecture fait 4555 octets et prend
  2,2 secondes.

**Essai :** 2026-12-31, firmware `trials/plug_revision`, depuis le M5Paper. Plusieurs tâches prévues à la même minute, dont une sans
limite comme témoin. Les dates sont données à la prise 20 secondes avant : les 14, 15 et 16 janvier 2027, puis le 20 décembre 2025.
Le passage de minuit entre un jour sauté et un jour inclus n'est pas essayé.

**Certitude :** mesuré pour les années, observé une fois pour chaque écriture.

### Dérive de l'horloge de la prise

L'horloge avance d'environ 2,8 secondes par jour, de façon régulière. Sans remise à l'heure, la minute
permise par `EXE-02` serait atteinte en trois semaines environ. Remettre la prise à l'heure une fois par
semaine laisse une marge de 40 secondes.

**Composant :** sur les photos d'un [démontage](https://community.home-assistant.io/t/shelly-plug-m-gen3-teardown/1026231), on voit un quartz
de 40 MHz à côté du processeur, mais ni puce RTC, ni pile. Le processeur compte donc probablement le temps avec ce quartz. Cela
expliquerait sa précision, proche de celle de [l'horloge RTC du M5Paper](#dérive-de-lhorloge-rtc-contrôleur-éteint), et
[l'heure perdue](#reprise-après-une-coupure-de-courant) à chaque coupure de courant.

**Essai :** 2026-12-29 et 2026-12-30, un seul réglage de l'heure, puis une mesure toutes les 30 minutes
pendant 24 heures, par rapport à un serveur de temps. L'écart passe de -0,2 à +2,5 secondes. L'heure du
Mac confirme la valeur finale. Température non relevée.

**Certitude :** mesuré sur une prise et une journée. L'effet de la température n'est pas vérifié.

### Reprise après une coupure de courant

La prise accepte de nouveau les commandes en Bluetooth, sans geste. Son WiFi reste coupé.

- **L'heure est perdue**, même si elle avait été réglée avant la coupure.
- **Les tâches et le fuseau horaire sont conservés.** Une fois la prise remise à l'heure, les tâches
  s'exécutent à l'heure locale, sans nouvel envoi. Celles dont l'heure est passée ne sont pas rattrapées.
- **La sortie reste éteinte**, même si elle était allumée. Le réglage d'usine `initial_state` vaut
  `match_input`.
- **Des tâches s'exécutent alors que l'heure est inconnue.** La prise annonce une heure inconnue, mais une horloge interne tourne.
  Elle repart à chaque démarrage du 9 décembre 2025, 8:06:25, heure locale. C'est la date de fabrication de son firmware, lue dans `fw_id` :
  `20251209-070625`, en UTC. Une mise à jour changerait donc ce départ. Après une panne, un allumage prévu à 8:15 s'exécute 9 minutes
  après le retour du courant, quelle que soit l'heure réelle.
- **Une tâche datée** d'un autre jour ne s'exécute pas dans ce cas.

**Essai :** coupures d'une dizaine de secondes, l'une lampe éteinte avec `trials/plug_ble`, l'autre au
milieu d'une plage avec `trials/plug_schedule`. Le 2026-12-31, une troisième coupure, avec une tâche répétée chaque minute : elle
s'exécute dès la première minute. L'horloge interne est lue après un redémarrage demandé en Bluetooth (`Shelly.Reboot`), avec des
tâches de durées différentes, une par heure, jour, mois et minute possibles.

**Certitude :** observé trois fois pour l'heure et la sortie, une fois pour les tâches conservées, deux fois pour leur exécution sans
heure. Le point de départ de l'horloge interne est observé une fois. Après une vraie coupure, seule la seconde de départ est
vérifiée : elle est la même.

### Allumage avec une durée

`Switch.Set` avec `toggle_after` allume la prise, puis elle s'éteint seule à la fin de la durée. **Tout nouvel ordre annule la
durée,** quelle que soit son origine :

| Pendant la durée | Ensuite |
|---|---|
| Une plage commence | La prise reste allumée jusqu'à la fin de la plage |
| Une plage finit | La prise s'éteint et ne se rallume pas à la fin de la durée |
| Extinction par le Bluetooth ou au bouton | La prise reste éteinte à la fin de la durée |
| Allumage sans durée par le Bluetooth | La prise reste allumée sans limite |

`Switch.GetStatus` donne la durée en cours (`timer_duration`), et ne la donne plus une fois qu'elle est annulée. Il la donne aussi quand
c'est une tâche qui a allumé la prise.

**Essai :** 2026-12-31, durées de 60 à 180 secondes, firmware `trials/plug_schedule`. Une durée d'une heure n'est pas essayée.

**Certitude :** observé une fois pour chaque cas.

### Heure d'été : plages manquées si la prise passe seule le changement

Le 28 mars, l'heure annoncée par la prise passe bien de 2:00 à 3:00. Mais elle n'exécute pas les plages de 3:05, de 4:05 et de 5:05,
ni à l'heure prévue, ni une heure plus tard.

- **Remise à l'heure après le changement :** la plage de 3:05 s'exécute. `Sys.SetTime` une minute après suffit, sans renvoyer les
  tâches.
- **Plage de 14:00 à 15:00 :** elle s'exécute la veille, le jour même et le lendemain, si la prise est remise à l'heure le jour
  même (`HOR-02`).
- **Tâche prévue à 2:30,** une heure qui n'existe pas ce jour-là : elle s'exécute à 3:30.
- **Les extinctions sont manquées aussi :** une plage commencée à 1:59 et finissant à 3:05 est restée allumée jusqu'à la fin de
  l'essai, à 3:08.
- **Allumage programmé avec sa durée :** la prise s'éteint à 3:05, par sa durée et non par la tâche d'extinction. Une tâche peut
  donc porter `toggle_after`.
- **Heure d'hiver :** aucun défaut. Une plage de 3:05 s'exécute à l'heure locale, avec ou sans remise à l'heure. Rien ne
  s'exécute une heure trop tôt.

**Essai :** 2026-12-31, prise mise à l'heure 90 secondes avant le changement de 2027, puis laissée seule jusqu'à 5:08. Les plages de
l'après-midi, sans remise à l'heure, ne sont pas essayées : elles sont probablement manquées aussi.

**Certitude :** observé deux fois pour l'allumage de 3:05, une fois pour les autres cas.

### Appui sur le bouton

Un appui bref inverse l'état de la prise, sans dérégler son heure. Elle indique `button` comme
[origine](#origine-du-dernier-ordre).

- **Hors plage :** la prise s'allume et le reste.
- **Pendant une plage :** elle reste éteinte jusqu'à la plage suivante, qui s'exécute normalement.
- **Pendant un [allumage avec une durée](#allumage-avec-une-durée) :** elle s'éteint et ne se rallume pas.

**Essai :** 2026-12-29 et 2026-12-31, firmware `trials/plug_schedule`. Allumée hors plage, la prise a été observée une dizaine de
secondes.

**Certitude :** observé une fois pour chaque cas, deux fois pendant une plage.

### Origine du dernier ordre

Le champ `source` de `Switch.GetStatus` donne l'origine du dernier ordre reçu par la sortie, même s'il
n'a pas changé son état :

| Valeur | Origine |
|---|---|
| `init` | Aucun ordre depuis le démarrage de la prise |
| `GATTS` | Une commande en Bluetooth |
| `loopback` | Une tâche programmée |
| `button` | Le bouton de la prise |
| `timer` | La fin d'une [durée](#allumage-avec-une-durée) |

On distingue donc le contrôleur, le bouton et la programmation (`AFF-15`).

**Essai :** journaux de `trials/plug_ble` et de `trials/plug_schedule`.

**Certitude :** mesuré pour `GATTS` et `loopback`, observé plusieurs fois pour `init`, `button` et `timer`.

### Limites de protection réglées en usine

La configuration de la prise contient une limite de 3000 W, de 13 A et de 280 V
(`power_limit`, `current_limit`, `voltage_limit`). La reprise automatique après une surtension est
désactivée (`autorecover_voltage_errors`).

**Essai :** lecture de `Switch.GetConfig`, trois fois. Tous les essais sont faits avec une lampe : le
comportement près de ces limites et l'échauffement avec un chauffage ne sont pas essayés.

**Certitude :** mesuré pour les réglages, non vérifié pour leur effet.

### WiFi activé et coupé par le Bluetooth

Le point d'accès se rallume et se coupe par le Bluetooth, sans redémarrage. Rejoindre un réseau ne
ferme pas le Bluetooth.

La prise exécute ses tâches dans les deux cas : point d'accès actif, ou réseau rejoint (`SRV-04`).

**Essai :** réseau temporaire du Metro, sans internet, avec 5 sessions en 12 minutes. Pour les tâches, le 2026-12-31, deux plages
dans chaque cas, soit 32 relevés sans échec. Un réseau relié à internet n'est pas essayé.

**Certitude :** observé une fois pour le WiFi, mesuré pour les tâches.

### Remise à zéro de la prise

Le bouton, maintenu 10 secondes dans la minute qui suit le branchement, efface les réglages et rouvre
le point d'accès, sans mot de passe. La prise se remet en service entièrement en Bluetooth, en moins
d'une minute.

**Essai :** une remise à zéro, après que la prise a rejoint le réseau temporaire du Metro.

**Certitude :** observé une fois.

### Une demande de MTU sans réponse bloque la prise

À la connexion, la prise demande la MTU au client. S'il ne répond pas, elle refuse ensuite toute
écriture (erreur ATT 0x0E). Avec NimBLE, il faut donc garder le serveur GATT activé, même si la
carte n'est que cliente.

**Essai :** trois refus sans le serveur GATT, aucun depuis son activation.

**Certitude :** mesuré.

### Prise livrée en firmware 2.x

Une prise achetée fin décembre 2026 est arrivée en 2.1.99-plugmg3prod1. Un rachat peut donc livrer une 2.x, alors que la
première était en 1.8.99.

**Conclusion :** un contrôleur appairé la pilote, WiFi coupé en usage normal. Mais il faut l'appairer et lui faire rejoindre une fois
un réseau. Cette mise en service demande plus de code, plus d'étapes et plus de cas de panne qu'en 1.8.99.

**Essai :** 2026-12-31, prise neuve, jamais mise en réseau, avec une lampe, pilotée par le Metro. Même matériel et même firmware
d'essai, `trials/plug_ble`, pour tous les constats sur la 2.x ci-dessous.

**Certitude :** mesuré sur une seule prise. Les versions 2.2 et suivantes ne sont pas essayées.

### 2.x : une prise jamais mise en réseau se verrouille

Quinze minutes après son démarrage, une prise en 2.x qui n'a jamais rejoint de réseau ferme son pilotage en Bluetooth, **même pour
un contrôleur appairé**. La connexion s'établit et elle est chiffrée, mais la prise ne présente plus le service de pilotage. Elle
annonce son état : l'indicateur « locked » passe à 1 dans ses annonces. Une coupure de courant rouvre l'accès, pour 15 minutes.

C'est ce que décrit la [documentation](https://shelly-api-docs.shelly.cloud/gen2/ComponentsAndServices/Sys). La prise en 1.8.99,
elle, [ne se verrouille pas](#pilotage-en-bluetooth-sans-appairage).

**Essai :** trois sessions sur trois réussies avant la limite, aucune après. Deux connexions chiffrées, plus de 40 minutes après le
démarrage, ne montrent que deux services, sans rapport avec le pilotage.

**Certitude :** observé deux fois.

### 2.x : mise en service qui garde le pilotage

La prise doit obtenir une fois une adresse sur un réseau WiFi. Celui du contrôleur suffit, sans internet. Séquence essayée, sans
geste sur la prise après son branchement :

1. se connecter sans appairage, dans les 15 minutes qui suivent le démarrage de la prise ;
2. activer le pilotage (`BLE.SetConfig`), ouvrir l'appairage (`BLE.StartPairing`), puis s'appairer, sans code ;
3. faire rejoindre à la prise le réseau temporaire du contrôleur (`WiFi.SetConfig`) ;
4. attendre que `provision` passe de `confirmed` à `complete`, 5 minutes plus tard. La prise ferme alors son Bluetooth ;
5. le rouvrir par le WiFi (`BLE.SetConfig`). L'effet est immédiat, sans redémarrage, et l'appairage est conservé ;
6. couper le WiFi de la prise par le Bluetooth.

L'ensemble prend un peu plus de 6 minutes. WiFi coupé, le contrôleur appairé pilote ensuite la prise :

- plus d'une heure après son démarrage ;
- après une coupure de courant, sans refaire l'appairage ni la mise en service, encore 39 minutes après le retour du courant ;
- après une remise à zéro, qui efface les appairages, une fois toute la séquence refaite, encore 26 minutes après le démarrage.

**Client inconnu :** une prise mise en service ainsi lui refuse la lecture, l'écriture et l'appairage.

**Fiabilité :** 39 sessions chiffrées sur 39 avec la dernière version du firmware d'essai, dont 30 à la suite. Avant sa
[correction](#2x--pièges-de-lappairage-avec-nimble), une session sur quatre échouait au premier essai.

**Certitude :** observé deux fois pour la séquence, dont une en entier, après une remise à zéro. Mesuré pour le pilotage au-delà de 15 minutes,
une fois pour la coupure de courant et pour le client inconnu.

### 2.x : un appairage perdu bloque le contrôleur

La prise garde ses appairages après une coupure de courant. Si le contrôleur a perdu le sien, elle coupe sa connexion sans appairage,
même pendant les 15 minutes de mise en service. Deux remèdes ont marché :

- se connecter sous une autre adresse Bluetooth pendant ces 15 minutes, effacer l'ancien appairage (`BLE.DeletePairedDevice`), puis
  refaire l'appairage sous la première adresse ;
- remettre la prise à zéro.

**Certitude :** refus observé une fois pendant la mise en service et plusieurs fois ensuite. Chaque remède a servi une fois.

### 2.x : pièges de l'appairage avec NimBLE

- **La prise demande souvent le chiffrement la première.** `ble_gap_security_initiate` répond alors `BLE_HS_EALREADY`, ce qui n'est
  pas un échec. La fin du chiffrement peut aussi échapper au programme : il faut relire l'état de la connexion.
- **Un échec peut effacer l'appairage du contrôleur.** C'est le réglage par défaut de NimBLE. Il faut désactiver
  `CONFIG_BT_NIMBLE_SMP_REMOVE_BOND_ON_PAIR_FAIL_AS_CENTRAL`, car la prise n'accepte un nouvel appairage que sur demande.
- **Une même carte ne doit pas jouer un client inconnu** pendant un essai : elle partage ses appairages avec lui. Un appairage est
  devenu inutilisable juste après. La cause n'est pas prouvée.

**Certitude :** mesuré pour le premier point : 5 échecs au premier essai sur 22 sessions, puis aucun sur 39 après la correction.
Le deuxième vient de la lecture du code de NimBLE.

### 2.x : horloge interne

À froid, la prise en 2.1.99 fait partir son horloge interne du 24 juillet 2026, 9:12:54 UTC. C'est la date de son firmware, lue dans
`fw_id`, comme en [1.8.99](#reprise-après-une-coupure-de-courant). Écarter les tâches par leur année, à partir de 2026, ne
protégerait donc pas cette version.

**Essai :** lecture de `Sys.GetStatus` et de la date des appairages. L'exécution des tâches n'est pas essayée en 2.x.

**Certitude :** observé deux fois pour l'horloge, supposé pour les tâches.

### 2.x : écart avec la documentation

La documentation annonce qu'une prise livrée en 2.0.0 ou plus impose HTTPS (`enhanced_security`), sans pouvoir le retirer. Sur cette
prise, `enhanced_security` vaut `false`, et les commandes passent en HTTP simple. Une autre livraison peut différer.

**Certitude :** observé sur une prise.

### Mise à jour vers la 2.x : à considérer comme définitive

Nous n'avons trouvé ni la version d'usine 1.8.99 en téléchargement, ni de cas de retour en arrière pour
cette prise. Le « Shelly Firmware Archive Link Generator », cité par d'anciens articles, ne répond
plus. On ne met donc pas à jour une prise qui fonctionne.

**Essai :** aucun. Recherche du 2026-12-29, sans accès à Reddit et avec de simples extraits du forum de
Shelly.

**Certitude :** supposé.

### Imiter un bouton Shelly BLU n'évite pas l'appairage

Ces boutons diffusent de courtes annonces Bluetooth au format ouvert
[BTHome](https://bthome.io/format/), que la prise écoute sans connexion
([contenu du message](https://shelly-api-docs.shelly.cloud/docs-ble/Devices/BLU/button)). Le contrôleur
pourrait les imiter, mais cela ne convient pas :

- une annonce signale un appui, elle ne transmet pas de programmation ;
- la prise ne répond pas : on ne peut ni la relire, ni savoir si l'ordre est passé ;
- la Plug M Gen3 n'est pas dans la
  [liste des appareils](https://shelly-api-docs.shelly.cloud/gen2/DynamicComponents/BTHome/BTHomeControl)
  qui associent directement un bouton à leur sortie.

Leur comportement après une panne de courant ne dit rien non plus de celui d'un contrôleur appairé.

**Essai :** aucun. Lecture de la documentation, le 2026-12-29.

**Certitude :** supposé.

## Banc de test

### Ouvrir le port série peut redémarrer le Metro

Sur le Mac, ouvrir le port USB du Metro l'a redémarré, même avec les signaux DTR et RTS désactivés.
Un essai long doit donc garder ses relevés en flash et reprendre seul.

**Essai :** 2026-12-29, script pyserial, port refermé puis rouvert.

**Certitude :** observé deux fois.

### La liaison USB du Metro peut se bloquer

Après un redémarrage demandé au firmware, il arrive que le Metro n'envoie plus rien au Mac. La console, `esptool` et OpenOCD ne peuvent plus
le joindre, alors que le port reste visible. Le firmware, lui, tourne : la première fois, il a continué à synchroniser la prise pendant une
heure. Un silence ne prouve donc pas un plantage.

**Remède :** appuyer sur RESET. Pour flasher sans relancer l'ancien firmware, maintenir BOOT pendant cet appui, puis ajouter
`--after watchdog_reset` à la commande d'`esptool`.

**Essai :** 2027-01-01, `trials/plug_exchange`, 2 blocages sur 47 redémarrages. La date du dernier contact avec la prise, gardée en flash,
montre que le firmware tournait. Le second a eu lieu alors que le Mac ne pouvait pas se mettre en veille.

**Certitude :** observé deux fois. La cause n'est pas connue.

### Journal sur la carte microSD et en flash

| Mesure | M5Paper | Metro |
|---|---|---|
| Une ligne, sur la carte et en flash | 90 à 220 ms | 55 à 80 ms |
| La première ligne, qui démarre la carte | 340 à 450 ms | 220 à 490 ms |
| Une ligne en flash seulement, pendant un mois simulé | 171 ms en moyenne, 619 ms au plus | 109 ms en moyenne, 438 ms au plus |
| Jours gardés dans 512 Ko, à 14 Ko par jour | 28 | 28 |

- **Sur le M5Paper, la carte et l'écran partagent leur bus sans se gêner.** 16 lignes écrites pendant et entre huit dessins sont intactes
  sur la carte.
- **Sans carte,** le firmware continue normalement sur les deux.
- **Les lignes en flash** survivent à un plantage du firmware et à l'installation d'un autre, si elle n'écrase pas leur partition.
- **Relire tout le journal par la console** prend 34 s. Il faut des pauses, sinon le chien de garde signale un blocage.
- **Une carte de 64 Go** formatée en FAT32 marche.

**Essai :** 2026-12-31, `trials/journal`, ESP-IDF 6.1.1, carte formatée sur un Mac. La carte pleine est simulée : le firmware reçoit une
fausse place libre, puis efface de vrais fichiers. Le mois simulé a huit lignes longues par jour, au lieu d'une centaine de courtes.

**Certitude :** mesuré une fois sur chaque matériel, alimenté par USB. Une coupure de l'alimentation pendant une écriture n'est essayée que
dans l'émulateur.
