# Conception

La solution du moment. Elle évolue avec le produit. Les règles stables sont dans
[development.md](development.md).

**Ce document ne définit aucun besoin.** Il décrit une solution provisoire, avec des possibilités et des essais. On l'aligne quand
un besoin est mieux compris et défini. S'il contredit [requirements.md](requirements.md) ou [ux.md](ux.md), le besoin prime.

## Format

```markdown
### Titre de la décision

Ce qui est décidé, et pourquoi.

**Écarté :** l'option, et sa raison en une ou deux phrases.
```

## Matériel

| Élément | Rôle | Documentation |
|---|---|---|
| M5Paper v1.1 | Contrôleur : écran eInk tactile, molette, horloge RTC, capteur de température, microSD, batterie | [M5Stack](https://docs.m5stack.com/en/core/Paper_v1.1) |
| Shelly Plug M Gen3 | Prise : coupe et alimente l'appareil, 13 A au plus, horloge interne | [Shelly](https://www.shelly.com/blogs/documentation/shelly-plug-m-gen3), [API](https://shelly-api-docs.shelly.cloud/gen2/) |
| Adafruit Metro ESP32-S3 | Banc de test, voir [testing.md](testing.md) | [Adafruit](https://learn.adafruit.com/adafruit-metro-esp32-s3) |

La tension du secteur n'est commandée que par un produit du commerce, testé. Aucun fil ne relie
la prise au contrôleur.

Le M5Paper n'est plus fabriqué, mais reste facile à trouver. Son écran est plus dense que celui
de son remplaçant.

## Composants

Premier découpage, à affiner pendant le développement.

```mermaid
flowchart LR
    input[Saisie : toucher, molette] --> queue[File d'actions]
    clock[Horloge et alarmes RTC] --> queue
    plug[Échanges avec la prise] --> queue
    queue --> state[État et transitions]
    state --> screen[Dessin de l'écran]
    state --> plug
    state --> power[Énergie : veille, extinction]
    state --> journal[Journal microSD]
    screen -- dessin terminé --> queue
```

- **Saisie, horloge et prise** n'envoient que des actions abstraites. L'état peut donc changer
  à cause de l'utilisateur ou de la prise, par le même chemin.
- **La file** absorbe la lenteur de l'écran. Elle ne connaît ni l'état ni l'écran, et se teste
  sur l'hôte.
- **Les transitions** sont une table : état et action donnent une condition, un effet et l'état
  suivant. Les effets sur le matériel sont rendus comme des demandes, jamais exécutés sur place.
- **L'état** garde l'instant d'une échéance, pas un compte à rebours. Ce qui s'affiche s'en
  déduit.
- **Le dessin de l'écran** suit [screen_design.md](screen_design.md).

Ce découpage reprend celui de [retimer](https://github.com/psol/retimer).

## Décisions

### État d'application unique

L'état affiché ou enregistré est réuni dans une seule structure, modifiée par des actions,
sur le principe de Redux. On peut ainsi le dessiner, le sauver avant la veille, l'annuler et
le tester d'un bloc.

**Écarté :** des états locaux et un composant qui en compose une vue. Il faudrait garantir que
toutes les lectures datent du même instant.

**Sources :** des outils d'interface embarquée séparent aussi l'état de l'affichage, comme
[TouchGFX](https://support.touchgfx.com/docs/development/ui-development/software-architecture/screen-definition-and-mvp)
et [LVGL](https://lvgl.io/docs/open/main-modules/data_binding/overview). Pages connues par des
extraits de recherche, pas encore lues en entier.

### Énergie : trois niveaux de repos

Le contrôleur descend par étapes, selon le temps écoulé depuis la dernière action.

| Niveau | Quand | Pour en sortir |
|---|---|---|
| Veille légère | Dès que le processeur n'a rien à faire, par exemple pendant que l'écran se redessine | Immédiat, invisible pour l'utilisateur |
| Veille profonde | Après quelques minutes sans action : 2 minutes pour commencer | Molette |
| Contrôleur éteint | Après une durée de veille profonde à fixer par les essais | Molette, ou horloge RTC |

Normalement, l'utilisateur ne règle le contrôleur qu'une fois par jour, donc il ne le rallume
qu'une fois par jour. L'écran eInk reste affiché dans les trois cas.

L'horloge RTC rallume aussi le contrôleur, qui s'éteint dès la tâche finie. On limite le nombre de réveils : un seul réveil,
le réveil périodique (`EXE-04`), fait tout ce qui est prévu à ce moment-là.

- **À chaque fois,** il relit la prise et tient le journal.
- **Quand le jour affiché change** (`AFF-11`), il envoie aussi la journée du lendemain, voir
  [l'algorithme à affiner](#envoi-du-lendemain-dès-le-soir). Si ce moment tombe avant le prochain réveil, on avance ce réveil au lieu
  d'en ajouter un.

**À améliorer :** il faut appuyer 2 secondes sur la molette pour rallumer le contrôleur
([constat](hardware.md#appui-long-pour-allumer-le-contrôleur)). L'appui sera peut-être plus court si
le firmware prend le relais de l'alimentation (broche G2) dès son démarrage.

**Écarté :** le réveil par le toucher. Il est possible en veille profonde, car l'écran tactile est relié à la broche
[G36](https://docs.m5stack.com/en/core/Paper_v1.1), mais pas contrôleur éteint. Un contact en posant le contrôleur le
réveillerait (`SAI-06`).

**Écarté :** la veille profonde permanente, trop coûteuse. M5Stack annonce 10 µA contrôleur éteint.
[Un essai publié](https://post.smzdm.com/p/agg0wv0d/) annonce 84 heures d'autonomie en veille
profonde, avec un réveil toutes les 10 minutes. Titre lu dans un résultat de recherche, essai
non refait.

### Verrouillage de l'écran

À la demande, un appui sur la molette met le contrôleur dans un état où le toucher est ignoré (`SAI-06`). Le même geste l'en sort.

- **Contrôleur en veille profonde ou éteint,** le toucher est sans effet.
- **Contrôleur en marche,** le firmware ignore le toucher. C'est le cas quand l'horloge RTC le rallume seul, ou quand il est branché
  en USB, car il ne s'éteint pas.

### Une seule journée dans la prise

La prise reçoit la programmation d'une journée, qu'elle répète (`EXE-03`). Elle accepte
20 tâches programmées, donc 10 intervalles d'allumage par jour
([documentation](https://shelly-api-docs.shelly.cloud/gen2/ComponentsAndServices/Schedule)).

**Écarté :** programmer deux ou trois jours d'avance. Si le contrôleur tombe en panne, on ne
sait plus quel jour la prise exécute.

### Envoi du lendemain dès le soir

Le contrôleur envoie la journée du lendemain au moment fixé par `AFF-11`, le plus souvent avant minuit. Si
l'envoi échoue, l'utilisateur a des chances de le voir avant de se coucher.

**Conséquence :** si une plage finit à 24:00 et qu'une autre commence à 0:00 le lendemain,
l'envoi se fait avant minuit et supprime l'extinction de 24:00 (`PLG-03`).

**Écarté :** l'envoi toujours à minuit. Un échec ne se verrait que le matin, une fois la pièce froide.

**À analyser :** ce principe n'est pas encore un algorithme. Cas limites déjà identifiés :

- **Exécution un jour trop tôt.** Plage de 8:00 à 9:00 aujourd'hui, de 14:00 à 15:00 demain.
  Envoyée à 9:30, la programmation du lendemain allume la prise dès aujourd'hui à 14:00. Des tâches
  [datées](hardware.md#tâches-exécutées-sans-serveur-de-temps) l'évitent, mais elles ne se répètent pas
  si le contrôleur tombe en panne (`EXE-03`).
- **Ajout pour aujourd'hui après l'envoi.** La programmation du lendemain est partie à 9:30. À
  10:00, l'utilisateur demande un allumage à 12:00 aujourd'hui. Il faut déprogrammer le
  lendemain, puis le renvoyer plus tard.
- **Dernière plage qui finit à 24:00.** Si une plage commence à 0:00, l'envoi doit se faire avant minuit, donc
  avant la fin de la plage, alors que le principe attend minuit.
- **Jour sans plage.** L'écran montre demain dès minuit. Envoyée à ce moment, la programmation du lendemain s'exécuterait
  dès aujourd'hui.
- **Changement pendant une plage en cours.** La prise doit suivre tout de suite (`SAI-11`), voir
  [ci-dessous](#changement-qui-touche-lheure-actuelle).

### Changement qui touche l'heure actuelle

Pour `SAI-11`, on ne raisonne pas plage par plage. Le contrôleur compare l'union des plages actives aujourd'hui, à l'heure
actuelle, avant et après le changement. Il ne commande la sortie que si l'état prévu diffère. Envoyer des tâches ne change
pas la sortie ([constat](hardware.md#tâches-exécutées-sans-serveur-de-temps)) : il faut donc une commande.

**Ordre d'envoi proposé,** à confirmer dans [#22](https://github.com/psol/chaudavant/issues/22) :

1. ajouter les nouvelles extinctions ;
2. effacer les anciens allumages ;
3. ajouter les nouveaux allumages ;
4. effacer les anciennes extinctions ;
5. comparer à l'heure actuelle, commander la sortie si besoin, puis relire.

Si la liaison coupe en route, il reste toujours une extinction après un allumage. Avec cinq plages au plus, l'ancienne et la
nouvelle programmation tiennent ensemble dans les 20 tâches. Dans un modèle de la prise, avec 20 000 changements coupés
après chaque commande, elle n'est jamais restée sans extinction prévue. La prise permet bien d'ajouter et d'effacer une
seule tâche ([constat](hardware.md#tâches-exécutées-sans-serveur-de-temps)).

**Écarté :** tout effacer, puis renvoyer, comme le firmware d'essai. Dans le même modèle, un quart des coupures laisse la
prise sans extinction prévue, donc peut-être allumée sans fin.

### Allumage manuel d'une heure

Pour `EXE-05`, la prise s'éteint elle-même : `Switch.Set` accepte une durée, `toggle_after`
([documentation](https://shelly-api-docs.shelly.cloud/gen2/ComponentsAndServices/Switch)). Une panne du contrôleur ne laisse donc
pas le chauffage allumé.

Tout nouvel ordre annule la durée, qu'il vienne d'une tâche, du Bluetooth ou du bouton
([constat](hardware.md#allumage-avec-une-durée)). Avec un allumage à 13:00 et une plage de 13:30 à 15:00, la prise s'éteint donc à
15:00, sans rien ajouter.

**Écarté :** allumer jusqu'à l'extinction manuelle, même plusieurs jours. Un oubli laisserait un chauffage allumé.

### Heure fournie par un serveur de temps

Le contrôleur se connecte au WiFi pour lire l'heure sur un serveur NTP, puis règle la prise.
Le réseau et son mot de passe se saisissent par la console USB.

Ce serveur ne donne pas le fuseau horaire. En v1, c'est une constante du firmware. Ensuite, il se choisit depuis le navigateur
(`HOR-03`), voir [ci-dessous](#saisie-des-textes-et-mise-en-service).

### Passage à l'heure d'été

La prise qui passe seule à l'heure d'été manque ensuite ses tâches, extinctions comprises
([constat](hardware.md#heure-dété--plages-manquées-si-la-prise-passe-seule-le-changement)). Deux mesures se complètent :

1. **Le contrôleur remet la prise à l'heure après le changement,** dès 3:00, heure d'été. Il prévoit ce réveil en plus du
   [réveil périodique](requirements.md#exe-04-réveil-périodique). Les plages du jour s'exécutent alors normalement (`HOR-02`).
2. **Chaque allumage programmé porte la durée de sa plage** (`toggle_after`). Si le contrôleur est éteint cette nuit-là, une plage
   commencée avant 2:00 s'arrête quand même. La tâche d'extinction reste : elle sert si la plage est raccourcie.

**Limite :** contrôleur éteint cette nuit-là, la prise manque des plages, probablement toutes celles de la journée.

### Gestes répétitifs filtrés par la file

Une molette tenue ou un glissé produit des actions bien plus vite que l'écran ne se redessine.
La file ne garde qu'une répétition en attente et ne la livre qu'une fois le dessin précédent
terminé et resté lisible un instant. Elle l'abandonne si l'utilisateur relâche. L'état ne
dépasse donc pas ce qui est affiché (`SAI-02`). Les appuis distincts, eux, sont tous gardés.

Ce filtre a fait ses preuves dans [retimer](https://github.com/psol/retimer), avec un délai de
200 ms après la fin du dessin.

### Bluetooth entre le contrôleur et la prise

Le contrôleur pilote la prise en Bluetooth Low Energy (BLE), par les messages JSON-RPC de Shelly.
Ce choix répond à `SEC-01`. La prise accepte ces messages sans appairage, WiFi coupé
([constat](hardware.md#pilotage-en-bluetooth-sans-appairage)).

**Condition :** en v1, la prise garde son firmware 1.8.99. La version 2.x
[impose l'appairage](hardware.md#prise-en-firmware-2x--appairage-obligatoire), et la mise à jour est
[à considérer comme définitive](hardware.md#mise-à-jour-vers-la-2x--à-considérer-comme-définitive).

**Reporté après la v1 :** la version 2.x et son appairage, voir le
[ticket #25](https://github.com/psol/chaudavant/issues/25). Il sera nécessaire si une prise de
remplacement (`SRV-02`) est livrée en 2.x. D'ici là, on se passe de l'appairage : il ajoute une étape
à la mise en service, pour un risque jugé faible, car un voisin devrait être à portée de Bluetooth.

**Écarté :** piloter la prise en WiFi, par le réseau local ou par son point d'accès. Il serait
actif en permanence : le premier expose une prise rarement mise à jour, le second porte jusque
chez les voisins. Un WiFi activé quelques minutes, pour une opération précise, reste permis.

### Étapes de la mise en service

La mise en service (`SRV-01`, `SRV-02`, `SRV-04`) suit trois étapes, annoncées à l'utilisateur :

1. Recherche de la prise en Bluetooth.
2. Mise à l'heure de la prise.
3. Coupure du WiFi de la prise, point d'accès compris (`SEC-01`).

La troisième étape est nécessaire à chaque mise en service : une prise neuve ou remise à zéro ouvre
un point d'accès sans mot de passe. Les trois étapes sont essayées
([constats](hardware.md#shelly-plug-m-gen3)).

La première connexion au réseau WiFi de la maison se règle au même endroit, voir
[ci-dessous](#saisie-des-textes-et-mise-en-service).

### Rafraîchissement de l'écran

**Solution à valider sur le M5Paper.**

- **Partiel** pendant la navigation : rapide, sans clignotement.
- **Complet** quand un choix est appliqué : plus lent, il clignote, mais efface les traces.
- **Complet au moins une fois par 24 heures**, comme le conseille le fabricant pour la longévité
  de l'écran.

**Écarté :** ne redessiner que les zones changées, en mode rapide, puis les nettoyer une fois le doigt levé, comme le firmware
d'essai `screen_layouts`. L'image précédente laisse beaucoup de traces.

### Calcul des textes en courbe

Les noms et les heures des plages [suivent l'anneau](screen_design.md#les-plages-autour-de-lanneau). Incliner un
caractère demande un calcul par pixel, et toute l'image est redessinée à chaque pas du cadran. Ce calcul doit donc être
optimisé : soit par des opérations entières, soit par un cache des textes déjà inclinés. Le même soin vaut pour les
arcs.

Le firmware d'essai utilise des opérations entières pour les textes. Sur le M5Paper, une image complète prend alors
de 110 à 175 ms. Le cache reste possible si c'est trop long : les noms changent rarement.

**Écarté :** le calcul en virgule flottante pour chaque pixel. L'ESP32 a une unité dédiée, en simple précision
seulement, mais elle reste plus lente que les entiers
([documentation](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-guides/performance/speed.html)), et une
fonction comme `atan2f` passe par une bibliothèque. À l'essai, le toucher paraissait en panne.

### Saisie des textes et mise en service

Le contrôleur n'a pas de clavier. Tout ce qui demande de la saisie ou qui sert rarement se fait donc ailleurs qu'à l'écran :

- **En v1,** par la console USB. Remplacer une prise demande donc un ordinateur.
- **Ensuite,** depuis un navigateur, sur un serveur web dans le contrôleur, voir [Après la v1](requirements.md#après-la-v1). La
  feuille montre un QR code, seulement après un appui : le contrôleur n'ouvre son réseau que pendant la saisie (`SEC-02`).
  Fermer la feuille le coupe.

| Opération | Ce qu'on saisit ou commande | Ce qu'on voit | Console, v1 | Navigateur, après la v1 |
|---|---|---|---|---|
| Relier le contrôleur au WiFi de la maison (`HOR-01`) | Nom du réseau, mot de passe | Connexion réussie ou non, heure lue. Le mot de passe n'est jamais réaffiché (`SEC-03`) | Oui | Oui |
| Choisir le fuseau horaire (`HOR-03`) | Le fuseau | L'heure locale | Non : fixé dans le firmware | Oui |
| Ajouter une plage (`PLG-06`) | Nom, début, fin | La liste des plages, ou la raison du refus | Oui | Oui |
| Renommer ou retirer une plage (`PLG-06`) | La plage, son nouveau nom | La liste des plages | Oui | Oui |
| Mettre en service ou remplacer une prise (`SRV-01`, `SRV-02`, `SRV-04`) | Lancer, choisir la prise s'il y en a plusieurs à portée | L'étape en cours, puis réussite ou échec | Oui | Oui |
| Activer ou couper le WiFi de la prise (`SRV-04`) | Activer, couper | Actif ou coupé | Oui | Oui |
| Calibrer le toucher, [#28](https://github.com/psol/chaudavant/issues/28) | Lancer. On touche ensuite les croix sur l'écran | Résultat accepté ou refusé | Non : avec le firmware d'essai, comme aujourd'hui | Oui |

**Reste à l'écran :** choisir les plages d'un jour, régler leurs heures, annuler, commander la prise. C'est l'usage quotidien, qui ne
demande ni téléphone ni ordinateur (`SRV-01`).

La console et le navigateur appellent les mêmes fonctions. Passer de l'une à l'autre ne change donc que la présentation.

Un QR code peut
[décrire un réseau WiFi](https://github.com/zxing/zxing/wiki/Barcode-Contents#wi-fi-network-config-android-ios-11),
un autre l'adresse de la page. Il reste à voir si on peut les réunir en un seul.

La calibration passe par le navigateur plutôt que par un bouton de la feuille : elle reste accessible même si le toucher est très
décalé, tant qu'on peut toucher « QR code ». Sinon, la console doit aussi pouvoir la lancer : à prévoir dans #28.

**Autres pistes,** si la page de saisie déçoit :

- Un fichier modifié par USB, le contrôleur se présentant comme un disque. Attrayant, mais
  souvent difficile à rendre fiable avec tous les éditeurs.
- Un clavier à l'écran. La difficulté est de couvrir tous les caractères d'un mot de passe.

### Conservation de l'état

Contrôleur éteint, la mémoire de l'ESP32 est perdue, y compris sa mémoire RTC. Les plages et les
choix sont donc enregistrés en flash à chaque changement, pas seulement avant l'extinction : la
batterie peut se vider sans prévenir (`PLG-05`).

**Écarté pour l'instant :** garder en veille profonde ce qu'on peut annuler ou rétablir (`SAI-04`). La mémoire vive y est perdue. Il
faudrait passer par la mémoire RTC, qui est conservée
([documentation](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/system/sleep_modes.html)).

### Contrôle de la prise

À chaque réveil périodique (`EXE-04`), le contrôleur relit l'heure et la programmation de la
prise. En cas d'écart, il affiche une erreur (`AFF-04`). Il ne corrige rien de lui-même : un
contrôleur bogué pourrait perturber la prise. La dérive normale de l'horloge (`HOR-01`),
[environ 3 secondes par jour](hardware.md#dérive-de-lhorloge-de-la-prise), se corrige à l'envoi quotidien
de la programmation.

**À analyser :** après une coupure de courant, la prise garde ses tâches, mais perd l'heure et reste
éteinte ([constat](hardware.md#reprise-après-une-coupure-de-courant)). Il reste à définir comment
l'utilisateur la remet en route une fois l'erreur affichée.

**Risque à traiter dans [#22](https://github.com/psol/chaudavant/issues/22) :** sans heure, la prise suit une horloge interne fausse,
qui repart vers 8:06. Elle peut donc allumer un chauffage au mauvais moment, jusqu'à sa remise à l'heure. Deux pistes :

- **Remettre l'heure dès que la prise répond,** sans question, ce que suppose déjà l'écran. Il reste un risque pour les plages qui
  commencent peu après 8:06, le temps du [réveil périodique](requirements.md#exe-04-réveil-périodique).
- **Dater les tâches,** jour et mois : elles ne s'exécutent pas tant que l'heure est inconnue. Mais la journée ne se répète plus si le
  contrôleur est éteint (`EXE-03`).

**Hypothèse retenue pour dessiner l'écran :** quand le contrôleur retrouve la prise, seul ou après « Réessayer », il fait
tout ce qu'il faut sans poser de question : heure, programmation et état. Il ne défait pas de lui-même un appui sur le
bouton de la prise (`AFF-15`). Cela contredit la règle ci-dessus, à revoir dans
[#22](https://github.com/psol/chaudavant/issues/22). S'il fallait poser une question, un écran serait à ajouter.

**Évolution possible,** après des tests de fiabilité de l'intégration entre le contrôleur et la
prise :

- En cas d'écart, le contrôleur reprogramme, relit, et n'alerte qu'en cas d'échec.
- Après une coupure de courant, la prise reste éteinte. Le contrôleur remet l'heure, puis
  rallume si la plage est encore en cours.
