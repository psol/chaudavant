# Tests

Ce qu'on teste, où, et les compromis acceptés. La conduite d'un essai avec le mainteneur est
décrite dans la skill `manual-test`.

## Répartition

On ne demande à un humain que ce qu'une machine ne peut pas juger.

| Lieu | Ce qu'on y vérifie | Quand |
|---|---|---|
| Hôte | Logique et régressions, sans matériel (tests unitaires) | À chaque PR, par GitHub |
| Banc | Intégration du contrôleur et de la prise, durées longues, régressions sur le matériel | Selon le changement |
| Humain | Utilisabilité de ce qui vient de changer ; quelques tests de bout en bout en fin de développement | Séance guidée |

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
- Chaque besoin dont la vérification est « hôte » a au moins un test, dans `test/host/`. En
  attendant, il figure dans `tools/not_yet_tested.txt` avec le ticket qui écrira le test. On
  retire la ligne en ajoutant le test.
- `python3 tools/check_identifiers.py` contrôle cette règle et les identifiants : doublons,
  identifiants retirés, citations dans le code.
- Un firmware temporaire, écrit pour valider un point technique ou fonctionnel, n'a pas
  besoin de cette couverture.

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
- **Montage simplifié, Metro seul :** le Metro pilote lui-même la prise. Le M5Paper reste libre
  pour les essais d'utilisabilité.
- **Montage simplifié, M5Paper seul :** un voltmètre M5Stack relié en I2C lit la sortie de
  l'alimentation.
- **Limite :** alimenté par USB, le M5Paper ne s'éteint pas. L'extinction et le réveil par
  l'horloge RTC se testent sans cette liaison.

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
