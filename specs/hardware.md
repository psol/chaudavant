# Matériel

Ce que nos essais apprennent sur le matériel, en complément des fiches techniques. On ne
recopie pas une fiche technique : on y renvoie.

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

## Shelly Plug M Gen3

Aucun constat pour l'instant.

## Banc de test

Aucun constat pour l'instant.
