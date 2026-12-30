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
- **Toucher :** le contrôleur tactile GT911 donne une position toutes les 21 ms environ pendant un
  glissé, bien plus vite que l'écran.
- **Calibration :** sans elle, le toucher s'écarte de quelques pixels de la croix visée, et jusqu'à
  17 pixels, soit environ 2 mm. Cet écart comprend l'imprécision du doigt.

**Essai :** 2026-12-29, même firmware, au doigt, écran en paysage, après une calibration du
toucher.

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

### Dérive de l'horloge pendant la veille profonde

L'horloge interne de l'ESP32 n'est pas assez juste pour tenir l'heure pendant la veille. Après 30 minutes, elle
avance de 16 secondes, soit environ 0,9 %, et le M5Paper se réveille trop tôt d'autant. À ce rythme,
l'erreur atteindrait 4 minutes en 8 heures. Au réveil, il faut reprendre l'heure ailleurs, par exemple dans
l'horloge RTC du M5Paper, dont la dérive n'est pas mesurée.

**Essai :** même essai, avec l'horloge interne par défaut (`CONFIG_RTC_CLK_SRC_INT_RC`). Écart mesuré avec
l'heure de la prise, confirmé par celle du Mac. Température non relevée.

**Certitude :** observé une fois.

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

### Dérive de l'horloge de la prise

L'horloge avance d'environ 2,8 secondes par jour, de façon régulière. Sans remise à l'heure, la minute
permise par `EXE-02` serait atteinte en trois semaines environ. Remettre la prise à l'heure une fois par
semaine laisse une marge de 40 secondes.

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

**Essai :** coupures d'une dizaine de secondes, l'une lampe éteinte avec `trials/plug_ble`, l'autre au
milieu d'une plage avec `trials/plug_schedule`. Aucune tâche n'était prévue tant que l'heure était
inconnue : ce cas n'est pas essayé.

**Certitude :** observé deux fois pour l'heure et la sortie, une fois pour les tâches.

### Appui sur le bouton pendant une plage

Un appui bref éteint la prise, sans dérégler son heure. La plage suivante s'exécute normalement. La
prise indique `button` comme [origine](#origine-du-dernier-ordre) de l'extinction.

**Essai :** un appui, puis passage à la plage suivante en avançant l'heure. Le reste de la plage
interrompue n'est pas observé.

**Certitude :** observé une fois.

### Origine du dernier ordre

Le champ `source` de `Switch.GetStatus` donne l'origine du dernier ordre reçu par la sortie, même s'il
n'a pas changé son état :

| Valeur | Origine |
|---|---|
| `init` | Aucun ordre depuis le démarrage de la prise |
| `GATTS` | Une commande en Bluetooth |
| `loopback` | Une tâche programmée |
| `button` | Le bouton de la prise |

On distingue donc le contrôleur, le bouton et la programmation (`AFF-15`).

**Essai :** journaux de `trials/plug_ble` et de `trials/plug_schedule`. L'extinction par `toggle_after`
et l'allumage au bouton ne sont pas essayés.

**Certitude :** mesuré pour `GATTS` et `loopback`, observé deux fois pour `init`, une fois pour `button`.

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

**Essai :** réseau temporaire du Metro, sans internet, avec 5 sessions en 12 minutes. Un réseau relié à
internet n'est pas essayé.

**Certitude :** observé une fois.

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

### Prise en firmware 2.x : appairage obligatoire

À partir de la version 2.0.0, piloter la prise en Bluetooth demande un appairage, sauf pendant sa mise
en service. Aucun réglage documenté ne le supprime. Il se fait sans code et n'est pas exclusif : la
prise mémorise 20 appareils et accepte 4 connexions à la fois. Les appairages survivent à un
redémarrage, pas à une remise à zéro
([documentation](https://shelly-api-docs.shelly.cloud/gen2/ComponentsAndServices/BLE)).

**Hypothèse à valider :** une prise appairée reste accessible au contrôleur après une panne de courant,
WiFi coupé. La documentation est ambiguë pour une prise qui n'a jamais rejoint de réseau : une
[autre page](https://shelly-api-docs.shelly.cloud/gen2/ComponentsAndServices/Sys) dit que les commandes
Bluetooth se ferment 15 minutes après le démarrage, sans exception pour un appareil appairé.

**Essai :** aucun. Lecture de la documentation de la version 2.2.2, le 2026-12-29.

**Certitude :** supposé.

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
