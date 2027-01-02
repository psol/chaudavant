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
    state --> view[Calcul de la vue]
    view --> screen[Dessin de l'écran]
    state --> plug
    state --> power[Énergie : veille, extinction]
    state --> journal[Journal microSD]
    screen -- dessin terminé --> queue
```

- **Saisie, horloge et prise** n'envoient que des actions abstraites. L'état peut donc changer
  à cause de l'utilisateur ou de la prise, par le même chemin.
- **La file** garde les actions pendant que la boucle calcule une image. Elle ne connaît ni l'état ni l'écran, et se teste
  sur l'hôte.
- **L'état, les transitions et la vue** sont décrits dans [state_machine.md](state_machine.md). Les effets sur le matériel sont rendus
  comme des demandes, jamais exécutés sur place.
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

### Tâches et synchronisation

**Décision :** une seule tâche, celle de la boucle principale, lit et change l'état. Les autres n'ont jamais d'adresse vers lui, ni vers ce
qu'elles s'échangent : tout se copie, avec les services de FreeRTOS. Aucune règle d'usage n'est donc à retenir pour lire une donnée.

| Échange entre tâches | Moyen |
|---|---|
| Une action d'une autre tâche vers l'état | La file d'actions. Une seule fonction prend le verrou, dépose l'action et réveille la boucle. Si la file est pleine, l'émetteur attend et recommence, sauf pour [un point du doigt](#le-cadran-un-contrôle-modal) |
| Le rapport de la prise, une demande de la console | Une boîte aux lettres : une file FreeRTOS d'une seule place (`xQueueOverwrite`). L'émetteur y copie ses données, puis dépose l'action. La boucle en tire sa propre copie, et ignore celle qui n'a pas le numéro attendu |
| La réponse à la console, le mode en cours et le programme | Deux boîtes aux lettres, lues par la tâche de la console. Le programme y est toujours plus récent que la réponse |
| La demande d'échange vers le Bluetooth | Une boîte aux lettres, lue par une seule tâche permanente. Il n'y a donc jamais deux échanges à la fois |
| L'accord pour corriger la prise, l'abandon | Une notification FreeRTOS. Elle dit lequel des deux elle porte, avec le numéro de l'échange. Un accord en retard ne sert donc pas à l'échange suivant. Un abandon libère la tâche qui attend cet accord, et remplace un accord pas encore lu |
| La console peut agir, ou pas encore | Un groupe d'événements FreeRTOS. La console demande un [mode technique](state_machine.md), puis attend que la boucle y soit et qu'aucun échange ne soit en cours |
| Un événement à noter au journal | Une file FreeRTOS. La boucle l'écrit entre deux dessins, car le journal n'accepte qu'une tâche et la carte partage le bus de l'écran |

**La boucle ne dépose rien dans la file.** Elle seule la vide : si la file était pleine, elle s'attendrait elle-même. Pour l'heure ou un
enregistrement raté, elle appelle directement la fonction de transition, une fois la précédente finie. Voir `apply()` dans
[loop.c](../components/main_loop/loop.c).

**Le même code dans tous les firmwares :** le composant `main_loop` ne connaît pas le matériel. Le firmware lui donne ses fonctions : montrer une
page, parler à la prise, enregistrer, écrire au journal, dormir. Un firmware temporaire peut ainsi simuler la prise et l'horloge.

**Du point touché à l'action :** le pilote du toucher donne le point où le doigt se pose, puis ses mouvements, qui ne servent qu'au
[cadran](#le-cadran-un-contrôle-modal). Le dessin rend, avec l'image, la liste des zones
à toucher. La boucle y cherche l'action, dans la liste de l'écran que l'utilisateur voit : celle de l'image suivante ne sert qu'une fois
le dessin terminé.

**Réveil de la boucle :** elle attend une notification, au plus jusqu'à la prochaine échéance. Aucun minuteur n'est à gérer.

**Avant la veille :** la boucle attend que le Bluetooth soit arrêté, puis regarde une dernière fois la file. S'il reste une action, elle la
traite au lieu de dormir.

**Bus I2C :** le toucher et l'horloge RTC le partagent. Selon la documentation d'ESP-IDF, le pilote protège les lectures et les écritures.

**Coût :** deux copies d'environ 300 octets à chaque échange, donc à peu près toutes les 30 minutes.

**Écarté :**

- **Donner l'adresse du rapport dans l'action,** avec une ou deux zones de mémoire. Sa sûreté dépend de règles que rien ne vérifie, donc
  faciles à casser en modifiant le code.
- **Une mémoire allouée par l'émetteur et libérée par la boucle.** Il faudrait la libérer dans tous les cas, même pour un rapport ignoré ou
  une file pleine. En C, un oubli ne se voit pas.
- **Un verrou autour d'une zone partagée.** Il faut penser à le prendre à chaque accès. La boîte aux lettres le fait elle-même.
- **Une file FreeRTOS pour les actions.** Elle conviendrait depuis que la file ne filtre plus rien. Mais la nôtre est déjà écrite, et les
  tests de l'hôte s'en servent.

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

- **À chaque fois,** il se synchronise avec la prise (`EXE-08`) et tient le journal.
- **Au premier réveil après la fin de la dernière plage** (`AFF-11`), il envoie aussi la journée du lendemain, voir
  [l'algorithme](#envoi-du-lendemain-dès-le-soir). Aucun réveil n'est ajouté pour cela.
- **À minuit,** aucun réveil n'est avancé. Si la prise contient encore la journée qui finit, le réveil périodique suivant la remplace :
  c'est l'exception d'`EXE-02`.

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

L'écran se verrouille par une ligne de la [feuille](screen_design.md#la-feuille), ou après 2 minutes sans geste (`SAI-06`). La molette le
déverrouille.

- **Contrôleur en veille profonde ou éteint,** le toucher est sans effet.
- **Contrôleur en marche,** le firmware ignore le toucher. C'est le cas quand l'horloge RTC le rallume seul, ou quand il est branché
  en USB, car il ne s'éteint pas.

**Écarté :** verrouiller en enfonçant la molette. Le contrôle n'est pas franc : on la fait tourner sans le vouloir, et inversement.

### Une seule journée dans la prise

La prise reçoit la programmation d'une journée, qu'elle répète (`EXE-03`). Elle accepte
20 tâches programmées, donc 10 intervalles d'allumage par jour
([documentation](https://shelly-api-docs.shelly.cloud/gen2/ComponentsAndServices/Schedule)).

**Écarté :** programmer deux ou trois jours d'avance. Si le contrôleur tombe en panne, on ne
sait plus quel jour la prise exécute.

### Envoi du lendemain dès le soir

Le contrôleur envoie la journée du lendemain au moment fixé par `AFF-11`, le plus souvent avant minuit. Si
l'envoi échoue, l'utilisateur a des chances de le voir avant de se coucher.

L'algorithme a deux étapes. Ce sont des fonctions pures : elles ne dépendent que des plages, de la date et de l'heure. Elles
servent aussi à comparer la prise à ce qui est attendu (`EXE-06`).

**Écarté :**

- **Un réveil avancé à minuit,** quand la prise contient encore la journée qui finit. Le cas est rare, et le réveil périodique le règle en 30
  minutes au plus.
- **L'envoi toujours à minuit.** Un échec ne se verrait que le matin, une fois la pièce froide.
- **Des tâches datées du lendemain.** Contrôleur en panne, la journée ne se répète pas (`EXE-03`).
- **Un envoi en deux fois,** le soir pour ce qui tombe avant l'heure actuelle, à minuit pour le reste. La prise contient alors un
  mélange de deux jours, que l'écran ne montre pas.

#### 1. Choisir la journée à envoyer

Avec l'union des plages actives aujourd'hui :

| Aujourd'hui | Journée à envoyer |
|---|---|
| Aucune plage active | Demain |
| La dernière plage n'est pas finie | Aujourd'hui |
| La dernière plage est finie | Demain |

Le contrôleur refait ce calcul à chaque réveil et à chaque changement de l'utilisateur. Il envoie si la journée ou ses tâches ont
changé. L'envoi part donc au premier réveil qui suit la fin de la dernière plage, avant ou après minuit. Après un
ajout pour aujourd'hui, la prise peut revenir de demain à aujourd'hui.

#### 2. En déduire les tâches

Chaque intervalle de l'union donne deux tâches, un allumage et une extinction :

- **Tous les jours du mois, sauf la veille de la journée envoyée.** La journée ne s'exécute donc pas un jour trop tôt, et elle se répète
  si le contrôleur tombe en panne.
- **L'allumage porte la durée de l'intervalle** (`toggle_after`). La prise s'éteint même si l'extinction est manquée.
- **Si la journée finit à 24:00 et que la suivante commence à 0:00,** le dernier intervalle continue jusqu'à la fin du premier du
  lendemain. Rien ne s'éteint à minuit (`PLG-03`), et l'envoi peut attendre minuit.
- **Une extinction à 24:00 ou après** tombe un autre jour. Elle exclut donc tous les jours, du jour envoyé à la veille de l'extinction :
  le jour envoyé si elle tombe le lendemain, deux jours si elle tombe à la fin du lendemain. On l'omet si la
  journée est elle-même allumée à cette heure : en se répétant, elle se couperait. La durée suffit alors.
- **Les années commencent après celle de l'horloge interne de la prise,** soit 2026 pour le firmware 1.8.99. Après une coupure de courant, la
  prise se croit en décembre 2025
  ([constat](hardware.md#reprise-après-une-coupure-de-courant)) : aucune tâche ne s'exécute avant sa remise à l'heure (`EXE-07`).
  À revoir pour une prise en 2.x, dont l'horloge interne [part de 2026](hardware.md#2x--horloge-interne).

La prise refuse « 1-12,14-31 » ([constat](hardware.md#jours-et-années-dune-tâche)). Les jours s'écrivent donc un par un :
`0 0 14 1,2,3,4,5,6,7,8,9,10,11,12,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31 * * 2026-2199`.

#### Exemples

Le mercredi est le 13, le jeudi le 14. Ces exemples servent de tests sur l'hôte.

| Cas | Mercredi | Jeudi | Moment | Journée | Tâches |
|---|---|---|---|---|---|
| Aujourd'hui | 9:00–10:00, 9:30–11:00, 18:00–19:00 | Aucune plage | 8:00 | Mercredi | 9:00 allumer 2 h, 11:00 éteindre, 18:00 allumer 1 h, 19:00 éteindre, sauf le 12 |
| Lendemain | 8:00–9:00 | 14:00–15:00 | 8:59 | Mercredi | 8:00 allumer 1 h, 9:00 éteindre, sauf le 12 |
| Lendemain | 8:00–9:00 | 14:00–15:00 | 9:00 | Jeudi | 14:00 allumer 1 h, 15:00 éteindre, sauf le 13 |
| Ajout après l'envoi | 8:00–9:00 et 12:00–13:00, ajoutée à 10:00 | 14:00–15:00 | 10:00 | Mercredi | 8:00 allumer 1 h, 9:00 éteindre, 12:00 allumer 1 h, 13:00 éteindre, sauf le 12. Jeudi repart au premier réveil après 13:00 |
| Jour sans plage | Aucune plage | 14:00–15:00 | 0:00 | Jeudi | 14:00 allumer 1 h, 15:00 éteindre, sauf le 13 |
| Deux jours sans plage | Aucune plage | Aucune plage | 0:00 | Jeudi | Aucune |
| Fin à 24:00, sans suite | 22:00–24:00 | 8:00–9:00 | 12:00 | Mercredi | 22:00 allumer 2 h, sauf le 12. 0:00 éteindre, sauf le 13 |
| Fin à 24:00, avec suite | 22:00–24:00 | 0:00–1:00 | 12:00 | Mercredi | 22:00 allumer 3 h, sauf le 12. 1:00 éteindre, sauf le 13 |
| Lendemain entier | 22:00–24:00 | 0:00–24:00, puis vendredi sans plage | 12:00 | Mercredi | 22:00 allumer 26 h, sauf le 12. 0:00 éteindre, sauf le 13 et le 14 |
| Fin à 24:00, avec suite, à minuit | 22:00–24:00 | 0:00–1:00 | Jeudi, 0:00 | Jeudi | 0:00 allumer 1 h, 1:00 éteindre, sauf le 13. La prise est déjà allumée : rien d'autre |
| Extinction omise | 0:00–1:00 et 22:00–24:00 | Aucune plage | 12:00 | Mercredi | 0:00 allumer 1 h, 1:00 éteindre, 22:00 allumer 2 h, sauf le 12 |

#### Limites acceptées

- **Un jour sauté, si la panne du contrôleur dure un mois.** La prise ne connaît que le numéro du jour. Une journée envoyée le 13
  pour le 14 se répète jusqu'au 12 du mois suivant, saute le 13, puis reprend. Contrôleur en marche, l'envoi quotidien remplace les
  tâches bien avant.
- **Une coupure de courant pendant une panne du contrôleur.** La prise reste éteinte. C'est préférable à des
  allumages à une heure fausse. Ceux-ci reviennent après 22 jours, quand son horloge interne atteint 2026.
- **Une coupure peu après minuit.** Mercredi : 0:00–0:15 et 22:00–24:00. Jeudi : 0:00–1:00. À minuit, la prise répète l'allumage de mercredi,
  qui dure 15 minutes. Elle s'éteint donc à 0:15, jusqu'à l'envoi de jeudi, au réveil suivant.
- **Un envoi après minuit.** Il a lieu si aucun réveil ne tombe entre la fin de la dernière plage et minuit. La prise suit alors la nouvelle
  journée avec 30 minutes de retard au plus, un peu plus si l'horloge dérive ou si la connexion échoue. Avec 22:00–23:45, puis
  0:00–1:00, c'est le contrôleur qui allume. Si cet envoi échoue, l'allumage de 0:00 est manqué ou, si l'ancienne journée commençait à
  0:00, elle se répète jusqu'à l'envoi suivant.

### Déroulement d'un envoi

1. Noter en flash qu'un envoi commence. Une coupure du contrôleur ou de la liaison se reconnaît ainsi.
2. Régler l'heure de la prise, selon [ces cas](#heure-fournie-par-un-serveur-de-temps).
3. Ajouter les nouvelles extinctions.
4. Effacer les anciens allumages.
5. Ajouter les nouveaux allumages.
6. Effacer les anciennes extinctions.
7. Mettre la sortie dans [l'état prévu](#état-de-la-sortie).
8. Relire l'heure, les tâches, leur compteur et la sortie. Si tout est conforme, enregistrer le compteur et noter que l'envoi est fini.
9. Redessiner l'écran (`AFF-03`).

Avant l'étape 1, l'écran indique que la synchronisation est en cours (`AFF-17`). Une tâche identique dans l'ancienne
et la nouvelle programmation reste en place. Un changement pour un jour que la prise ne contient pas ne demande que l'étape 8 (`AFF-17`).

**Si la liaison coupe,** le contrôleur se reconnecte et reprend au début, avec trois connexions au plus par échange, puis au réveil suivant.
Entre-temps, une extinction ou une durée suit toujours un allumage. Avec cinq plages au plus, l'ancienne et la nouvelle programmation tiennent
ensemble dans les 20 tâches. Sinon, d'autres tâches remplissent la prise : le contrôleur efface alors les anciennes avant d'ajouter.

**Si la prise a perdu l'heure ou son fuseau,** elle a peut-être été remise à zéro. À l'étape 2, le contrôleur règle aussi le fuseau et
coupe le WiFi de la prise (`SEC-01`).

**Si une coupure arrive entre les étapes 8 et 9,** l'écran indique encore une synchronisation en cours, jusqu'au réveil suivant.

**Écarté :** tout effacer, puis renvoyer, comme le firmware d'essai. Dans un modèle de la prise, avec 20 000 changements coupés après
chaque commande, un quart des coupures laissait la prise sans extinction prévue. Avec l'ordre ci-dessus, aucune.

### État de la sortie

Envoyer des tâches ne change pas la sortie ([constat](hardware.md#tâches-exécutées-sans-serveur-de-temps)) : il faut une commande.
L'état prévu est celui de l'union d'aujourd'hui, à l'heure où la prise reçoit l'envoi, même si elle contient déjà demain. Le premier cas
qui convient s'applique :

| Situation | Action |
|---|---|
| Le changement de l'utilisateur modifie l'état prévu (`SAI-11`) | Mettre dans le nouvel état |
| Conflit d'heure, et le serveur ne répond pas | Rien : on ne sait pas quelle horloge se trompe |
| Sortie conforme, éteinte | Rien |
| Sortie conforme, allumée | Lire la durée en cours. Si elle ne mène pas à la fin de l'intervalle, la renvoyer |
| Sortie contraire, après un geste (`AFF-15`) | Rien |
| Sortie contraire, cause connue | Mettre dans l'état prévu |
| Sortie contraire, sans cause connue (`EXE-06`) | À l'envoi de la journée suivante ou à la demande de l'utilisateur, mettre dans l'état prévu. Sinon, signaler |

Un allumage porte toujours la durée qui reste jusqu'à la fin de l'intervalle.

**Exemples,** avec une plage active aujourd'hui, à 13:00 :

| Avant | Après | Commande |
|---|---|---|
| 11:00–12:00 | 11:00–14:00 | Allumer 1 h |
| 10:00–15:00 | 14:00–15:00 | Éteindre. La tâche de 14:00 rallume |
| 12:00–14:00 | 12:00–15:00 | Allumer 2 h : la prise reste allumée, et sa durée change |
| 12:00–14:00, éteinte au bouton à 12:30 | 12:00–15:00 | Aucune |
| 12:00–14:00, éteinte par une coupure de courant à 12:30 | Inchangé | Allumer 1 h |

**La durée en cours peut être fausse sans aucun changement de plage.** Mercredi : 0:00–1:45 et 8:05–24:00. Jeudi : 0:00–24:00. À minuit, juste
avant l'envoi de jeudi, la prise répète l'allumage de mercredi à 0:00, avec 1 h 45. Le contrôleur lit cette durée et la remplace par
24 h. Sinon, la prise s'éteindrait à 1:45.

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

Il tranche aussi un conflit d'heure entre le contrôleur et la prise (`HOR-01`). L'heure du contrôleur est dite vérifiée si elle a été
lue sur ce serveur depuis moins de 24 heures, comme dans `AFF-04`. Avant de régler la prise, le contrôleur applique ces cas dans
l'ordre :

| Prise | Heure du contrôleur | Action |
|---|---|---|
| Quelle que soit son heure | Inconnue : horloge RTC arrêtée, par exemple après une batterie vide | Lire le serveur, puis appliquer les cas suivants. Sans réponse, ne rien régler |
| Heure inconnue | Vérifiée ou non | Régler la prise |
| Écart de plus de 60 secondes | Vérifiée ou non | Relire le serveur, puis corriger l'horloge qui se trompe. Sans réponse, ne rien régler |
| 60 secondes d'écart ou moins | Vérifiée | Régler la prise à l'envoi quotidien : sa [dérive](hardware.md#dérive-de-lhorloge-de-la-prise) ne s'accumule pas |
| 60 secondes d'écart ou moins, après le passage à l'heure d'été | Vérifiée ou non | Régler la prise, sinon elle [manque ses plages](#passage-à-lheure-dété) |
| 60 secondes d'écart ou moins | Non vérifiée | Ne rien régler |

**Exemple :** le contrôleur lit 9:30:00, et la prise 9:34:00. Le serveur répond 9:34:01. Le contrôleur corrige sa propre horloge, et ne
touche pas à la prise.

**Quand lire le serveur :** au premier réveil où la dernière lecture a plus de 20 heures, puis une fois par heure en cas d'échec. Il reste
ainsi quatre heures d'essais avant l'alerte des 24 heures (`AFF-04`), sans ajouter de réveil. Un conflit d'heure et « Réessayer »
déclenchent aussi une lecture. Le WiFi n'est allumé que pendant la lecture, et le contrôleur n'ouvre aucun port (`SEC-02`).

**Si la lecture échoue,** le journal note la cause : réseau pas enregistré, introuvable, connexion refusée (sans doute un mot de passe changé),
serveur muet. Pour la suite, toutes ces causes se valent : l'heure n'est pas vérifiée.

**Entre deux lectures,** l'horloge RTC du M5Paper garde l'heure, en temps universel. À chaque réveil, le contrôleur y reprend son heure, car
l'horloge de l'ESP32 [dérive trop](hardware.md#dérive-de-lhorloge-pendant-la-veille-profonde). Il refuse une heure que l'horloge RTC
signale comme douteuse, ou antérieure à 2026. Sa [dérive](hardware.md#dérive-de-lhorloge-rtc-contrôleur-éteint) laisse une dizaine de jours
sans serveur avant un conflit d'heure avec la prise.

**En flash,** il garde la date de la dernière lecture réussie et celle du dernier essai. Elles suffisent pour espacer les essais et pour dire
depuis quand l'heure n'est pas vérifiée (`AFF-04`), même après une extinction. Il n'y a pas de compteur d'essais. Si ces dates se
perdent, il lit le serveur au réveil suivant.

Ce serveur ne donne pas le fuseau horaire. En v1, c'est une constante du firmware. Ensuite, il se choisit depuis le navigateur
(`HOR-03`), voir [ci-dessous](#saisie-des-textes-et-mise-en-service).

### Passage à l'heure d'été

La prise qui passe seule à l'heure d'été manque ensuite ses tâches, extinctions comprises
([constat](hardware.md#heure-dété--plages-manquées-si-la-prise-passe-seule-le-changement)). Deux mesures se complètent :

1. **Le contrôleur remet la prise à l'heure après le changement,** dès 3:00, heure d'été. Il prévoit ce réveil en plus du
   [réveil périodique](requirements.md#exe-04-réveil-périodique). Les plages du jour s'exécutent alors normalement (`HOR-02`).
2. **Chaque allumage programmé porte la durée de sa plage** (`toggle_after`). Si le contrôleur est éteint cette nuit-là, une plage
   commencée avant 2:00 s'arrête quand même. La tâche d'extinction reste : elle sert si la plage est raccourcie.

Le contrôleur garde en flash la date du dernier réglage de la prise. Si le passage à l'heure d'été a eu lieu depuis, il règle la prise à la
prochaine synchronisation, même plusieurs jours après.

**Limite :** contrôleur éteint cette nuit-là, la prise manque des plages, probablement toutes celles de la journée.

### Le cadran, un contrôle modal

Un glissé donne un point toutes les 21 ms environ, et l'écran met 150 ms au mieux à se dessiner. Il faut donc trier ces
points, sans jamais retenir une heure que l'utilisateur n'a pas vue (`SAI-02`).

**Décision :** pendant qu'il est ouvert, le [cadran](screen_design.md#le-cadran-de-réglage) reçoit tous les points du doigt et se dessine
seul. Ce n'est pas une tâche FreeRTOS, mais quelques fonctions ([dial.h](../components/screen/include/dial.h)) que la boucle principale
appelle. Le doigt et le dessin avancent ainsi chacun à leur tour, sans verrou ni copie.

| Moment | Ce que fait la boucle |
|---|---|
| Le doigt touche une heure | L'état ouvre le cadran. La boucle dessine l'écran du jour, puis le cadran par-dessus |
| Le doigt se pose, glisse ou se lève | Le cadran note l'heure visée. Il ne dessine rien |
| L'écran est libre, et l'heure visée n'est pas celle de l'image | Elle donne cette heure à l'état, puis le cadran redessine les cases qui changent, et l'image part à l'écran |
| Le cadran se ferme | L'écran du jour se redessine en entier |

- **L'état du cadran est un paramètre,** pas une variable globale : une variable de la boucle, qu'elle passe à chaque appel. Il contient
  l'heure visée, l'heure dessinée et où en est le geste. Il disparaît avec le cadran.
- **La fonction de transition reste seule à changer l'état d'application.** Elle reçoit l'heure au moment où son dessin commence. Au lever,
  l'heure retenue est donc déjà affichée ou en train de l'être. Une heure visée, mais jamais dessinée, est oubliée. Le cadran peut ensuite se
  fermer de n'importe quelle façon : l'état a déjà la bonne heure.
- **Elle peut corriger cette heure,** par exemple 23:55 en 23:45 pour un début (`SAI-08`). Le cadran dessine l'heure corrigée.
- **Une seule page en mémoire :** le cadran se dessine dans celle de la boucle, par-dessus l'écran du jour. Seules quelques cases changent
  d'une image à l'autre.
- **Le reste de l'écran attend.** L'état continue de suivre la prise et l'horloge, mais rien ne se redessine avant la fermeture.
- **La file garde tout, dans l'ordre.** Seul un point d'un doigt déjà posé peut se perdre, si elle est pleine : le pilote n'attend pas, car
  le point suivant arrive 21 ms plus tard. Un appui et un lever attendent toujours leur place.

**Une action se copie, et reste petite :** 16 octets au plus. L'émetteur peut être une autre tâche, donc une référence vers sa variable ne
serait plus valable à la lecture. Des données plus grandes, comme les tâches lues dans la prise, passent par une
[boîte aux lettres](#tâches-et-synchronisation) : l'action dit seulement qu'elles y sont.

**Écarté :**

- **Une tâche FreeRTOS pour le cadran.** Elle partagerait l'écran et l'état avec la boucle, donc il faudrait des verrous. La boucle n'a
  rien d'autre à faire pendant un réglage.
- **Un filtre dans la file d'actions,** comme dans [retimer](https://github.com/psol/retimer) : elle ne gardait que le dernier mouvement,
  et ne le livrait qu'à la fin du dessin. Il a été écrit, puis retiré. Le cadran a besoin de tous les points, pour savoir si le doigt
  ralentit.
- **Tous les points dans la file jusqu'à la fin du dessin.** Elle se remplirait.
- **Garder l'heure de l'image précédente** si le doigt se lève pendant un dessin. L'heure retenue serait différente de celle que
  l'écran finit d'afficher.
- **Ignorer la fin du geste,** où le doigt bouge un peu en se levant. On ne saurait plus d'avance quelle heure est retenue.

#### Si un geste indirect et répété revient

Sur le cadran, le doigt désigne la valeur : attendre après un dessin ne ferait que ralentir. Une molette tenue, elle, fait défiler les
valeurs, et on ne sait quand relâcher qu'en lisant l'écran. Il faut alors laisser le temps de lire : retimer attend 200 ms après chaque
dessin. La molette ne répète rien ici : elle [ouvre et ferme la feuille](screen_design.md#la-feuille), et déverrouille l'écran.

### Bluetooth entre le contrôleur et la prise

Le contrôleur pilote la prise en Bluetooth Low Energy (BLE), par les messages JSON-RPC de Shelly.
Ce choix répond à `SEC-01`. La prise accepte ces messages sans appairage, WiFi coupé
([constat](hardware.md#pilotage-en-bluetooth-sans-appairage)).

**Condition :** en v1, la prise garde son firmware 1.8.99. La version 2.x
[impose l'appairage](hardware.md#2x--mise-en-service-qui-garde-le-pilotage), et la mise à jour est
[à considérer comme définitive](hardware.md#mise-à-jour-vers-la-2x--à-considérer-comme-définitive).

**Reporté après la v1 :** la version 2.x et son appairage, voir le
[ticket #25](https://github.com/psol/chaudavant/issues/25). Ils seront nécessaires si une prise de
remplacement (`SRV-02`) est livrée en 2.x, et [c'est déjà arrivé](hardware.md#prise-livrée-en-firmware-2x). L'essai
montre que c'est possible, WiFi coupé en usage normal, au prix d'une mise en service plus longue : appairage, réseau WiFi
temporaire du contrôleur et 5 minutes d'attente. D'ici là, on garde la 1.8.99 : sans appairage, il y a moins de code, d'étapes et de
cas de panne. Le risque est jugé faible, car un voisin devrait être à portée de Bluetooth.

**Écarté :** piloter la prise en WiFi, par le réseau local ou par son point d'accès. Il serait
actif en permanence : le premier expose une prise rarement mise à jour, le second porte jusque
chez les voisins. Un WiFi activé quelques minutes, pour une opération précise, reste permis.

**Une seule tâche** parle à la prise, pour les échanges comme pour la console : deux connexions ne se croisent jamais. Elle coupe la liaison
avant de lire le serveur de temps, car le WiFi et le Bluetooth partagent l'antenne.

### Étapes de la mise en service

La mise en service (`SRV-01`, `SRV-02`, `SRV-04`) suit trois étapes, annoncées à l'utilisateur :

1. Recherche de la prise en Bluetooth.
2. Mise à l'heure de la prise.
3. Coupure du WiFi de la prise, point d'accès compris (`SEC-01`).

La troisième étape est nécessaire à chaque mise en service : une prise neuve ou remise à zéro ouvre
un point d'accès sans mot de passe. Les trois étapes sont essayées
([constats](hardware.md#shelly-plug-m-gen3)).

- **Avant la deuxième étape,** le contrôleur lit l'heure sur le serveur s'il ne la connaît pas, et refuse une prise d'un autre modèle ou en
  firmware 2.x.
- **La prise n'est retenue qu'à la fin.** Si une étape échoue, l'ancienne prise reste en service, et on recommence tout.
- **Son adresse Bluetooth** fait partie de l'état. Chaque échange en reçoit une copie, et ne se connecte qu'à cette adresse, même si plusieurs
  prises sont à portée. Il n'y a qu'une prise à la fois : en mettre une autre en service remplace l'adresse.

La première connexion au réseau WiFi de la maison se règle au même endroit, voir
[ci-dessous](#saisie-des-textes-et-mise-en-service).

### Rafraîchissement de l'écran

**Sur l'écran du jour, seules les zones changées se redessinent,** en GC16. Ce mode efface l'image précédente. Le composant `paper`
compare la nouvelle page à celle que montre l'écran, par carreaux de 32 pixels. Les zones qui se touchent se réunissent, car deux dessins
au même endroit abîment l'image. Après un démarrage ou une panne de l'écran, le contrôleur ne sait plus ce qu'il montre : tout se
redessine.

**Validé :** choisir des plages et des jours, et verrouiller l'écran, pendant un essai d'un quart d'heure
([constat](hardware.md#suivi-du-doigt-et-traces)).

**Le cadran suit le doigt en A2,** un mode rapide qui n'efface pas l'image précédente et peut laisser des traces. À sa fermeture, tout ce
qu'il a sali se redessine en GC16.

**Validé :** le mainteneur a réglé des heures en DU puis en A2, le 2027-01-01, sans voir de différence de propreté. Une case change en
0,2 seconde en A2, et en 0,3 seconde en DU. **Écarté :** DU, plus lent sans avantage visible.

**Pas encore validé :**

- **Un dessin complet de temps en temps,** dans [#43](https://github.com/psol/chaudavant/issues/43). Il efface les traces qui s'accumulent.
  La fiche technique de l'écran du CoreInk en demande un au moins toutes les 24 heures
  ([notes de retimer](https://github.com/psol/retimer/blob/master/docs/coreink.md)). Le M5Paper a un autre écran, pour lequel M5Stack ne
  donne aucune consigne.

**Écarté pour l'écran du jour :** ne redessiner que les zones changées, en mode rapide, puis les nettoyer une fois le doigt levé, comme le firmware
d'essai `screen_layouts`. L'image précédente laisse beaucoup de traces.

### Les deux images de l'écran

Le contrôleur garde deux images de tout l'écran, de 63 Ko chacune. Les deux sont en mémoire externe : la mémoire interne est réservée à ce qui ne
peut pas s'en passer, surtout le Bluetooth et le WiFi
([mesures](hardware.md#bluetooth-wifi-et-écran-ensemble--juste-assez-de-mémoire-interne)).

| Image | À quoi elle sert |
|---|---|
| **La page** | La boucle principale y dessine, puis elle part à l'écran |
| **La copie** de ce que l'écran montre déjà | La comparer à la page, pour n'envoyer que les zones changées |

La mémoire externe est rapide si on la lit dans l'ordre, et lente sinon. Le dessin et la comparaison vont ligne par ligne. L'envoi, lui, lit la page en
colonnes, parce que l'écran est monté en paysage. Le composant `paper` s'y prend donc ainsi :

- **Il envoie chaque zone par bandes de 128 lignes.** Une bande tient dans le cache du processeur, qui ne la lit qu'une fois en mémoire externe. Le
  dessin ne commence qu'après la dernière bande : on ne les voit pas arriver.
- **Il convertit huit pixels à la fois.** La page a 1 bit par pixel, et le contrôleur d'écran en attend 4. Chaque octet de la page est lu une seule
  fois, et ses huit pixels sont écrits, tournés et convertis, dans un tampon de 4 Ko en mémoire interne. Ce tampon part à l'écran dès qu'il est
  plein. Cela compense le coût de la mémoire externe : tout l'écran part en 97 ms, au lieu de 248 ms pixel par pixel
  ([mesures](hardware.md#bluetooth-wifi-et-écran-ensemble--juste-assez-de-mémoire-interne)).

Sur une carte sans mémoire externe, les deux images vont en mémoire interne. Elles se réservent au démarrage, car elles ne tiennent pas dans les données
fixes à côté du Bluetooth et du WiFi.

**Écarté :**

- **La page en mémoire interne :** elle prenait 63 Ko au Bluetooth et au WiFi.
- **Une page en mémoire externe, envoyée en une fois :** chaque pixel relirait la mémoire externe, et tout l'écran prendrait près d'une seconde de plus.
- **Une page en 4 bits :** quatre fois plus à dessiner et à comparer, sans rien libérer de plus.
- **Une empreinte par carreau au lieu de la copie,** en dessinant par bandes dans 6 Ko de mémoire interne : exact sur 1752 images rejouées sur
  l'hôte. À reprendre pour une carte sans mémoire externe. Ici, cela complique le dessin sans libérer davantage.
- **Associer les changements d'état à des zones de l'écran :** un seul champ oublié laisse une image fausse, rarement et sans alerte.
- **Se passer de la copie :** il faudrait redessiner tout l'écran à chaque changement, et il
  [clignote alors en entier](hardware.md#suivi-du-doigt-et-traces).

### Calcul des textes en courbe

Les noms et les heures des plages [suivent l'anneau](screen_design.md#les-plages-autour-de-lanneau). Incliner un
caractère demande un calcul par pixel, et l'ouverture du cadran redessine toute l'image. Ce calcul doit donc être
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
| Renommer ou retirer une plage (`PLG-06`, `PLG-07`) | La plage, son nouveau nom | La liste des plages, ou la raison du refus | Oui | Oui |
| Mettre en service ou remplacer une prise (`SRV-01`, `SRV-02`, `SRV-04`) | Lancer, choisir la prise s'il y en a plusieurs à portée | L'étape en cours, puis réussite ou échec | Oui | Oui |
| Activer ou couper le WiFi de la prise (`SRV-04`) | Activer, couper | Actif ou coupé | Oui | Oui |
| Lire le journal gardé sans carte (`JRN-03`) | Tout, ou seulement les incidents | Les lignes gardées | Oui | Oui |
| Calibrer le toucher, [#28](https://github.com/psol/chaudavant/issues/28) | Lancer. On touche ensuite les croix sur l'écran | Résultat accepté ou refusé | Non : avec le firmware d'essai, comme aujourd'hui | Oui |

**Reste à l'écran :** choisir les plages d'un jour, régler leurs heures, annuler, commander la prise. C'est l'usage quotidien, qui ne
demande ni téléphone ni ordinateur (`SRV-01`).

La console et le navigateur appellent les mêmes fonctions. Passer de l'une à l'autre ne change donc que la présentation. Pour les plages :

- **`slot_entry`** lit les heures saisies, demande le changement, et donne la phrase à montrer. Le navigateur s'en servira aussi.
- **`slot_console`** n'est que la commande `slots`. Elle disparaîtra avec la console.
- **Un changement se demande pendant un [mode technique](state_machine.md).** La console en ouvre un par commande. Le navigateur pourra en
  garder un pour toute la saisie : la prise ne reçoit alors qu'un envoi, à la fin.
- **L'état vérifie tout,** quel que soit le chemin. La boucle lui dit seulement si le nom tient à l'écran, car c'est le dessin qui le mesure.

**Le nom d'une plage se tape à part,** comme le réseau WiFi, et non dans la commande : la ligne de commande d'ESP-IDF retire les lettres
accentuées.

Un QR code peut
[décrire un réseau WiFi](https://github.com/zxing/zxing/wiki/Barcode-Contents#wi-fi-network-config-android-ios-11),
un autre l'adresse de la page. Il reste à voir si on peut les réunir en un seul.

La calibration passe par le navigateur plutôt que par un bouton de la feuille : elle reste accessible même si le toucher est très
décalé, tant qu'on peut toucher « QR code ». Sinon, la console doit aussi pouvoir la lancer : à prévoir dans #28.

**Autres pistes,** si la page de saisie déçoit :

- Un fichier modifié par USB, le contrôleur se présentant comme un disque. Attrayant, mais
  souvent difficile à rendre fiable avec tous les éditeurs.
- Un clavier à l'écran. La difficulté est de couvrir tous les caractères d'un mot de passe.

### Journal et incidents

Le composant `journal` écrit une ligne par événement : réveil périodique, synchronisation, envoi, ordre à la prise, horloge corrigée,
prise inaccessible, redémarrage après une erreur, autre erreur. Une synchronisation note exactement ce que la comparaison a reçu, et sa
réponse. La même ligne va sur la carte et dans la mémoire du contrôleur. Une colonne « Incident » permet de filtrer.

**Sur la carte microSD** (`JRN-01`) : un dossier par année, un dossier par mois, un fichier CSV par jour, comme
`journal/2026/12/20261231.csv`. Avec 48 réveils par jour, on estime le journal à une dizaine de Mo par an : une carte de 16 Go ne se remplit
pas, sauf si elle contient autre chose.

- **Quand il reste moins de 1 Mo,** le contrôleur efface les jours les plus anciens, avant d'écrire. Il n'efface que les
  fichiers dont le nom et le dossier sont ceux d'un jour de journal.
- **Pour un tableur réglé en français :** colonnes séparées par des points-virgules, virgule décimale, texte en UTF-8.
- **Chaque ligne est écrite aussitôt,** et le fichier refermé. Une coupure ne perd que la ligne en cours.
- **La carte n'est jamais formatée.** Illisible ou absente, le contrôleur s'en passe et la cherche de nouveau une minute plus tard.
- **La carte est en FAT32.** Au-delà de 32 Go, les cartes sont souvent vendues en exFAT : il faut les formater une fois.
- **Sur le M5Paper,** la carte et l'écran partagent un bus SPI. On n'écrit donc pas au journal pendant un échange avec l'écran.
  Les autres tâches passent par la [boucle principale](#tâches-et-synchronisation).

**Dans la mémoire du contrôleur** (`JRN-03`) : les mêmes fichiers, dans une partition à part de 512 Ko, sur les 16 Mo du M5Paper. La
console USB les relit en v1, puis le navigateur.

- **Une journée normale** prend environ 20 Ko : on estime que trois semaines tiennent.
- **Avant chaque écriture,** le contrôleur mesure la place libre. Sous 32 Ko, il efface les jours les plus anciens. Une ligne fait 3 Ko au
  plus.
- **Si la journée en cours remplit tout à elle seule,** par exemple parce que le firmware redémarre sans cesse, son fichier recommence.
- **La partition est en LittleFS,** avec le composant [joltwallet/littlefs](https://components.espressif.com/components/joltwallet/littlefs).
  Ce système de fichiers est prévu pour une coupure en pleine écriture. Illisible, la partition est formatée : elle ne contient que le
  journal.

**Écarté :** une liste des derniers incidents. Il y manquerait les lignes qui précèdent, et les erreurs que le contrôleur ne voit pas.

**Écarté :** FAT en flash. Une coupure pendant une écriture peut l'abîmer. Sur la carte, on garde FAT pour la lire sur un ordinateur.

**Écarté :** [idfxx_persistent_log](https://components.espressif.com/components/cleishm/idfxx_persistent_log), d'après sa documentation, sans
essai. C'est une première version, en C++, avec son propre format : il faudrait deux écritures différentes du même journal.

**Écarté :** [log_router](https://components.espressif.com/components/espressif/log_router), d'Espressif, pour la carte. Il copie les messages
d'ESP-IDF, pas des colonnes pour un tableur, et sa documentation ne prévoit pas d'effacer les anciens. Aucun composant trouvé ne fait un journal
tournant sur carte. On écrit donc soi-même les fichiers, avec FAT sur la carte et LittleFS en flash.

**Écarté :** lire l'exFAT. ESP-IDF contient ce code, mais désactivé et
[sans réglage pour l'activer](https://docs.espressif.com/projects/esp-idf/en/release-v6.1/esp32/api-reference/storage/fatfs.html). Il
faudrait garder une copie modifiée de son composant FAT, pour éviter un formatage par carte.

### Conservation de l'état

Contrôleur éteint, la mémoire de l'ESP32 est perdue, y compris sa mémoire RTC. Les plages et les
choix sont donc enregistrés en flash à chaque changement, pas seulement avant l'extinction : la
batterie peut se vider sans prévenir (`PLG-05`).

**Décision :** tout l'état conservé tient dans une seule entrée de NVS, le rangement de réglages d'ESP-IDF, écrite en JSON.

- **Une seule entrée,** parce qu'une coupure pendant une écriture ne fait perdre que l'entrée en cours d'écriture, d'après la
  [documentation](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/storage/nvs_flash.html). On retrouve donc l'ancien
  état ou le nouveau, jamais un mélange. L'adresse de la prise en fait partie : à part, une coupure pendant un remplacement laisserait la
  nouvelle adresse avec l'historique de l'ancienne prise.
- **En JSON,** parce qu'une mise à jour du firmware ajoute ou retire des champs. Un champ inconnu est ignoré, un champ absent vaut zéro. Un
  nom déjà utilisé ne change jamais de sens.
- **Illisible, rien n'en est repris.** Le contrôleur le note au journal, montre les plages d'exemple, et aucune prise n'est en service : il
  n'envoie donc rien. La prise continue avec ses tâches. C'est le signe d'un problème sérieux, à montrer plutôt qu'à cacher : l'écran se
  bloque et le dit (`AFF-04`).
- **NVS n'est jamais effacée.** Elle contient aussi le réseau WiFi et la calibration du toucher.
- **Le réseau WiFi reste à part,** son nom et son mot de passe. L'état est recopié entre les tâches et réécrit à chaque changement : le mot de
  passe circulerait partout, et pourrait finir dans un journal (`SEC-03`). Seul le composant `network` le lit, au moment de se connecter.
  L'état n'en a pas besoin pour décider, et le réseau survit à un état illisible.

**Écarté :** enregistrer la structure du programme telle quelle, octet par octet. Le moindre changement de cette structure la rendrait
illisible.

**Écarté :** une seconde entrée de secours. Elle cacherait le problème sérieux qui a abîmé la première.

**Écarté pour l'instant :** garder en veille profonde ce qu'on peut annuler ou rétablir (`SAI-04`). La mémoire vive y est perdue. Il
faudrait passer par la mémoire RTC, qui est conservée
([documentation](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/system/sleep_modes.html)).

### Contrôle de la prise

À chaque synchronisation (`EXE-08`), quel que soit le réveil, le contrôleur relit l'heure, les tâches, la sortie et l'origine du
dernier ordre. Il relit aussi le
[compteur](hardware.md#compteur-de-modifications-de-la-programmation) `rev` de la prise, qui augmente à chaque ajout, modification ou
effacement d'une tâche.

En cas d'écart (`EXE-06`), il cherche une cause, dans cet ordre. Plusieurs lignes peuvent s'appliquer, par exemple une coupure de
courant pendant que le contrôleur était déchargé :

| Ce qu'il lit | Cause | Ce qu'il fait |
|---|---|---|
| Il a noté un envoi commencé et pas fini | Envoi interrompu | Il recommence l'envoi |
| Les tâches du dernier envoi confirmé, alors que la journée a changé | Envoi en retard : contrôleur déchargé, ou prise hors de portée | Il envoie la bonne journée, puis règle la sortie |
| Heure inconnue | Coupure de courant : l'heure est perdue, les tâches sont conservées | Il règle l'heure, puis la sortie (`EXE-07`) |
| Heure à plus de 60 secondes de la sienne | Conflit d'heure | Il interroge le [serveur de temps](#heure-fournie-par-un-serveur-de-temps) (`HOR-01`) |
| Heure juste, sortie contraire, le jour du passage à l'heure d'été | Plages manquées | Il règle l'heure, puis la sortie |
| Sortie contraire, origine `button` ou commande manuelle | Geste de l'utilisateur | Il le propose à l'écran (`AFF-15`) |
| Tâches inconnues, compteur changé | Prise modifiée ou remise à zéro par quelqu'un d'autre | Il signale un problème |
| Tâches inconnues, compteur inchangé | Erreur du contrôleur sur ce qu'il attend | Il signale un problème |
| Autre sortie contraire | Inconnue | Il signale un problème |

- **Le dernier envoi confirmé.** Le contrôleur en garde les tâches et le compteur en flash. Il reconnaît ainsi une programmation en
  retard, même après des semaines d'arrêt.
- **Un geste avant une coupure de courant.** Le redémarrage remplace l'[origine](hardware.md#origine-du-dernier-ordre) `button` par
  `init`. Le contrôleur garde donc en mémoire l'extinction manuelle qu'il a vue, jusqu'au prochain allumage prévu.
- **Le journal** (`JRN-01`) note toutes ces valeurs et la ligne du tableau qui s'applique. Le compteur dit de quel côté chercher.
- **Si la relecture d'un envoi complet n'est pas conforme,** il recommence une fois, aussitôt. Au second échec, il signale un problème.
- **À l'envoi suivant,** les tâches sont remplacées de toute façon. Un écart qui ne se reproduit pas dure donc un jour au plus.

**Écarté :** corriger seul tous les écarts. Une erreur dans la logique du contrôleur resterait cachée.

**Écarté :** éteindre d'office une prise allumée sans raison connue. On a peut-être besoin du chauffage. L'écran le signale, et
l'utilisateur décide.

**Écarté :** garder aussi les programmations des deux dernières semaines. Une prise ne revient à une programmation plus ancienne que dans
des cas très rares, et « Réessayer » suffit alors.
