# Vocabulaire

Un mot a un seul sens dans tous les documents. La colonne « Dans le code » donne le nom
anglais à utiliser.

## Termes généraux

| Terme | Dans le code | Sens |
|---|---|---|
| Composant | component | Unité logique du logiciel, au sens d'ESP-IDF : un dossier sous `components/`. Jamais du matériel. |
| Élément matériel | hardware part | Tout ce qui est physique : carte, prise, alimentation, capteur, puce, diode, résistance. On préfère le nom exact quand il existe. |
| Carte | board | Un circuit prêt à l'emploi, comme le M5Paper ou le Metro. |
| Firmware principal | | Le logiciel du contrôleur, celui du produit. |
| Firmware temporaire | | Un logiciel écrit pour valider un point technique ou fonctionnel. |
| Hôte | host | L'ordinateur qui exécute les tests sans matériel : session cloud ou GitHub. |

## Matériel

| Terme | Dans le code | Sens |
|---|---|---|
| Contrôleur | controller | Le M5Paper, avec lequel l'utilisateur programme la prise. |
| Prise | plug | La Shelly Plug M Gen3, qui allume et éteint l'appareil. |
| Appareil | appliance | Ce qui est branché sur la prise : chauffage, éclairage, machine. |
| Metro | metro | L'Adafruit Metro ESP32-S3, qui pilote le banc. |
| Banc | bench | Le montage qui teste le contrôleur et la prise sans intervention humaine. |

## Mot à éviter

« Module » : il désigne aussi bien du logiciel que du matériel, par exemple une puce ESP32
montée avec son antenne.

## Termes du produit

À compléter avec les besoins.
