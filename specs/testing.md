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
- Chaque besoin dont la vérification est « hôte » a au moins un test.
- Un firmware temporaire, écrit pour valider un point technique ou fonctionnel, n'a pas
  besoin de cette couverture.

## Compromis acceptés

### Bluetooth essayé d'abord sur le Metro

Il n'y a qu'un M5Paper. Les échanges Bluetooth avec la prise s'essaient donc d'abord sur le
Metro, pendant que le M5Paper sert aux essais d'utilisabilité.

- **Pourquoi c'est valable :** la prise se pilote par des messages JSON-RPC, d'après
  [la documentation de Shelly](https://www.shelly.com/blogs/documentation/kbsa-communicating-with-shelly-devices-via-bluetoo).
  Le même code peut tourner sur les deux cartes : l'exemple `blecent` d'ESP-IDF prend en
  charge l'ESP32 et l'ESP32-S3.
- **Condition :** le code d'essai se limite au Bluetooth 4.2. Le Metro (ESP32-S3) gère aussi
  le Bluetooth 5, mais pas le M5Paper (ESP32).
- **À vérifier ensuite sur le M5Paper :** la reconnexion après la veille profonde,
  la consommation, la mémoire disponible et la portée.
- **Écarté pour l'instant :** un deuxième M5Paper, à cause du coût et du délai. À revoir si
  ces vérifications ou le banc bloquent les essais d'utilisabilité.

## Moyens disponibles

- Un thermomètre permet de surveiller l'échauffement de la prise, pour les essais où il
  compte. L'alimentation RS-15-5 du banc est une charge très faible : la mesure n'a
  d'intérêt qu'avec une vraie charge, comme un chauffage.
