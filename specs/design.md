# Conception

La solution du moment. Elle évolue avec le produit. Les règles stables sont dans
[development.md](development.md).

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
| Veille profonde | Après quelques minutes sans action : 2 minutes pour commencer | Molette, et toucher si l'essai le confirme |
| Carte éteinte | Après une durée de veille profonde à fixer par les essais | Molette, ou horloge RTC |

Normalement, l'utilisateur ne règle le contrôleur qu'une fois par jour, donc il ne le rallume
qu'une fois par jour. L'écran eInk reste affiché dans les trois cas.

L'extinction sert aussi de verrouillage (`SAI-06`) : carte éteinte, le toucher est sans effet.

L'horloge RTC rallume aussi la carte pour le journal, la vérification de la prise, l'envoi de
la programmation et la mise à jour de l'écran. La carte s'éteint alors dès la tâche finie.

**À améliorer :** il faut appuyer 2 secondes sur la molette pour rallumer la carte
([constat](hardware.md#appui-long-pour-allumer-la-carte)). L'appui sera peut-être plus court si
le firmware prend le relais de l'alimentation (broche G2) dès son démarrage.

**Écarté :** la veille profonde permanente, trop coûteuse. M5Stack annonce 10 µA carte éteinte.
[Un essai publié](https://post.smzdm.com/p/agg0wv0d/) annonce 84 heures d'autonomie en veille
profonde, avec un réveil toutes les 10 minutes. Titre lu dans un résultat de recherche, essai
non refait.

### Une seule journée dans la prise

La prise reçoit la programmation d'une journée, qu'elle répète (`EXE-03`). Elle accepte
20 tâches programmées, donc 10 intervalles d'allumage par jour
([documentation](https://shelly-api-docs.shelly.cloud/gen2/ComponentsAndServices/Schedule)).

**Écarté :** programmer deux ou trois jours d'avance. Si le contrôleur tombe en panne, on ne
sait plus quel jour la prise exécute.

### Envoi du lendemain dès le soir

Le contrôleur envoie la journée du lendemain dès la fin de la dernière plage du jour. Si
l'envoi échoue, l'utilisateur a des chances de le voir avant de se coucher.

**Conséquence :** si une plage finit à 24:00 et qu'une autre commence à 0:00 le lendemain,
l'envoi se fait avant minuit et supprime l'extinction de 24:00 (`PLG-03`).

**Écarté :** l'envoi à minuit. Un échec ne se verrait que le matin, une fois la pièce froide.

### Heure fournie par un serveur de temps

Le contrôleur se connecte au WiFi pour lire l'heure sur un serveur NTP, puis règle la prise.
Le réseau et son mot de passe se saisissent par la console USB.

### Gestes répétitifs filtrés par la file

Une molette tenue ou un glissé produit des actions bien plus vite que l'écran ne se redessine.
La file ne garde qu'une répétition en attente et ne la livre qu'une fois le dessin précédent
terminé et resté lisible un instant. Elle l'abandonne si l'utilisateur relâche. L'état ne
dépasse donc pas ce qui est affiché (`SAI-02`). Les appuis distincts, eux, sont tous gardés.

Ce filtre a fait ses preuves dans [retimer](https://github.com/psol/retimer), avec un délai de
200 ms après la fin du dessin.

### Bluetooth entre le contrôleur et la prise

Le contrôleur pilote la prise en Bluetooth Low Energy (BLE), par les messages
JSON-RPC de Shelly. Ce choix répond à `SEC-01`. Il reste à confirmer par un essai.

**Risque :** une prise qui n'a jamais rejoint un réseau ferme son Bluetooth 15 minutes après son
démarrage ([documentation](https://shelly-api-docs.shelly.cloud/gen2/ComponentsAndServices/Sys)).
L'appairage, apparu avec le firmware 2.0.0 de la prise, l'évite peut-être. À l'inverse, rejoindre
un réseau peut aussi désactiver le BLE : à vérifier pour `SRV-03`.

**Écarté :** piloter la prise en WiFi, par le réseau local ou par son point d'accès. Il serait
actif en permanence : le premier expose une prise rarement mise à jour, le second porte jusque
chez les voisins. Un WiFi activé quelques minutes, pour une mise à jour, reste permis.

### Rafraîchissement de l'écran

- **Partiel** pendant la navigation : rapide, sans clignotement.
- **Complet** quand un choix est appliqué : plus lent, il clignote, mais efface les traces.
- **Complet au moins une fois par 24 heures**, comme le conseille le fabricant pour la longévité
  de l'écran.

### Saisie du réseau et des noms

En v1, le réseau WiFi se saisit par la console USB et les noms des plages sont fixes. Après la
v1, le contrôleur ouvrira un réseau WiFi et affichera un QR code vers une page de saisie. On
pourra y coller un mot de passe depuis un gestionnaire.

**Autres pistes,** si la page de saisie déçoit :

- Un fichier modifié par USB, le contrôleur se présentant comme un disque. Attrayant, mais
  souvent difficile à rendre fiable avec tous les éditeurs.
- Un clavier à l'écran. La difficulté est de couvrir tous les caractères d'un mot de passe.

### Conservation de l'état

Carte éteinte, la mémoire de l'ESP32 est perdue, y compris sa mémoire RTC. Les plages et les
choix sont donc enregistrés en flash à chaque changement, pas seulement avant l'extinction : la
batterie peut se vider sans prévenir (`PLG-05`).

### Contrôle de la prise (provisoire)

Ces trois comportements sont des hypothèses. La v1 les applique, et la campagne de fiabilité,
après la v1, les confirmera ou les corrigera.

- À certains réveils, le contrôleur relit l'heure et la programmation de la prise.
- En cas d'écart, il reprogramme, relit, et n'alerte qu'en cas d'échec.
- Après une coupure de courant, la prise reste éteinte. Le contrôleur remet l'heure, puis
  rallume si la plage est encore en cours.

**Risque :** un contrôleur bogué pourrait lui-même perturber la prise.
