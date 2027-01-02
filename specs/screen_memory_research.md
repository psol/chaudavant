# Réduire la mémoire prise par l'image de l'écran

**Résultats de recherche du 2 janvier 2027.** Ce fichier garde les pistes étudiées, leurs essais sur un PC et les sources, pour ne pas refaire la
recherche. Il n'est pas tenu à jour : la solution est dans [design.md](design.md#les-deux-images-de-lécran), et les mesures sur le M5Paper dans
[hardware.md](hardware.md#bluetooth-wifi-et-écran-ensemble--juste-assez-de-mémoire-interne).

## La question

Le contrôleur garde deux images de 63 Ko : la page qu'il dessine, et la copie de ce que montre l'écran, pour ne redessiner que les changements. Comment
en libérer la mémoire interne, qui manque au Bluetooth et au WiFi, sans rendre le code difficile à maintenir ? Aller plus vite n'était pas le but.

La copie était déjà en mémoire externe. Il fallait donc se passer de la page en mémoire interne. Une empreinte par carreau ou une zone par changement
d'état ne remplacent que la copie : elles n'aident qu'avec un dessin par bandes.

## Trois mémoires, trois vitesses

Une image passe de la mémoire de l'ESP32 à celle du contrôleur d'écran. Sur le M5Paper, la PSRAM et le contrôleur d'écran sont tous les deux reliés en
SPI, pas en I2C.

| | Liaison | Débit maximal | Une image complète, 63 Ko |
|---|---|---|---|
| Mémoire interne | Directe | Très rapide | Négligeable |
| Mémoire externe (PSRAM) | SPI à 4 fils, 40 MHz | 20 Mo/s en théorie, environ la moitié en pratique | Environ 6 ms si on la lit dans l'ordre, estimé d'après le forum esp32.com |
| Contrôleur d'écran | SPI à 1 fil, 40 MHz | 5 Mo/s | 53 ms, [mesuré](hardware.md#vitesse-de-lécran). Chaque pixel y prend 4 bits au lieu d'un : 253 Ko |

- **La mémoire externe se lit comme la mémoire interne,** mais le processeur en charge 32 octets à la fois dans son cache. Dans l'ordre, ils servent
  pour 256 pixels. En colonnes, presque chaque pixel oblige à en recharger 32.
- **Le contrôleur d'écran ne lit pas la mémoire externe :** elle n'est reliée qu'à l'ESP32, qui doit lire puis envoyer chaque octet.

## Les pistes comparées

Les tailles de B, C et D sont calculées pour des bandes de 64 lignes. Leurs durées viennent d'un PC : seuls les rapports comptent, et l'ESP32 peut en
donner d'autres.

| Piste | Mémoire interne | Temps | Maintenance |
|---|---|---|---|
| **A. Les deux images en mémoire externe, envoi par bandes.** Retenue | 0 Ko | Mesuré sur la carte, pas plus lent qu'avant | Le dessin, le cadran et la boucle ne changent pas. Dépend de la mémoire externe |
| **B. Dessin par bandes, une empreinte par carreau.** Le repli | 6 Ko | Dessin environ 1,2 fois plus long | La découpe reste dans `paint`, mais l'envoi, la boucle et le cadran changent |
| **C. Dessin par bandes, ancienne et nouvelle vue** | 9 Ko | Dessin 2 à 3 fois plus long | Comparaison exacte, mais il faut garder l'ancienne vue et l'ancien cadran |
| **D. Une zone d'écran par changement d'état** | 4 Ko | Le moins de dessin, mais 2 à 3 fois plus de surface à redessiner | Une liste à tenir à la main, où un oubli ne se voit pas |

### A. Lire la mémoire externe dans l'ordre

La lenteur vient de l'ordre de lecture, pas de la mémoire externe elle-même. L'envoi lit la page en colonnes, et presque chaque pixel oblige à recharger
32 octets dans le cache du processeur. Un modèle de ce cache, avec le vrai `paper_screen.c`, donne pour tout l'écran :

| Lectures de la mémoire externe | En une fois | Par bandes |
|---|---|---|
| ESP32 du M5Paper (cache de 32 Ko, 2 voies) | 420 996 | 2 040 |
| ESP32-S3 du Metro (cache de 32 Ko, 8 voies) | 2 880 | 2 040 |

**Le Metro ne peut donc pas servir à cet essai.** Il a aussi 8 Mo de mémoire externe, mais son cache masque le problème : une mauvaise solution y
paraîtrait bonne.

**La conversion compte autant que l'ordre de lecture.** Le contrôleur d'écran attend 4 bits par pixel, et la page n'en a qu'un. Avec les bandes seules,
l'envoi était un peu plus lent qu'avant, 248 ms au lieu de 224 pour tout l'écran. Convertir huit pixels à la fois, au lieu d'appeler une fonction par
pixel, l'a ramené à 97 ms. Garder la page en 4 bits aurait évité cette conversion, mais avec quatre fois plus à dessiner et à comparer.

### B. Une empreinte par carreau

L'écran se dessine en plusieurs passages, un par bande. Chaque carreau de 32 × 32 pixels donne une empreinte CRC32, et seuls les carreaux changés partent
à l'écran, qui garde l'image complète dans sa propre mémoire. C'est la piste à reprendre pour une carte sans mémoire externe.

- **Résultat :** sur 1752 images rejouées, les zones sont exactement celles de la comparaison actuelle.
- **Empreintes identiques par hasard :** environ 1 fois sur 4 milliards par carreau changé. Il resterait faux jusqu'au redessin suivant.
- **Règle à respecter :** n'enregistrer les empreintes qu'après un envoi réussi, et les oublier après une panne de l'écran.
- **Point faible :** le cadran. Un pas ne change que quelques cases, mais il faut aussi redessiner l'écran du jour dessous, soit environ la moitié
  de la scène.

### D. Une zone par changement d'état

La transition [ne connaît pas l'écran](development.md#logique-et-état). L'essai plaçait donc les zones côté écran, en comparant les champs de la vue.

- **Liste complète :** aucun pixel oublié, mais des zones trop larges. Elles couvrent 38 % de l'écran au lieu de 21 % pour un changement de l'écran du
  jour, et 47 % au lieu de 17 % pour le cadran.
- **Un seul champ oublié, exprès :** 4 images fausses sur 1752, sans aucune alerte.
- **Un usage possible :** accélérer B, avec un test qui compare les zones annoncées aux vrais changements.

## Pistes écartées sans essai

| Piste | Raison |
|---|---|
| Relire l'image dans le contrôleur d'écran, au lieu de garder la copie | Possible, mais ne remplace que la copie, déjà en mémoire externe |
| Faire tourner l'image par le contrôleur d'écran | Même gain que A, avec un réglage jamais essayé ici |
| Compresser l'image | La taille dépend du contenu : il faut prévoir le pire cas, et dessiner dedans est compliqué |
| Mettre la page dans la mémoire réservée au code | Accès par 32 bits seulement. Un autre projet l'a trouvée plus lente que la mémoire externe ([micro-flac, PR 66](https://github.com/esphome-libs/micro-flac/pull/66)) |
| Adopter LVGL, Slint ou u8g2 | Leur principe, dessiner par morceaux, est repris dans B. Il faudrait réécrire l'écran |

Une autre, tout redessiner sans comparer, a été essayée : [l'écran clignote](hardware.md#suivi-du-doigt-et-traces).

## Comment c'était évalué

- **Sur le PC :** la vraie boucle principale a rejoué les parcours des tests, cadran compris, soit 1752 images. Chaque piste a été comparée, image par
  image, à la méthode d'alors. Aucune image fausse pour A, B, C, ni pour D avec sa liste complète. Ce code jetable n'est pas dans le dépôt.
- **Sur le M5Paper :** seulement A.

## Sources

Aucun projet identique au nôtre n'a été trouvé. Reddit n'a pas pu être consulté.

Lues, parfois en partie :

- [OpenDMR, PR 349](https://github.com/va3bpf/OpenDMR/pull/349) : une empreinte par carreau de 32 × 8, sans image complète. Son contrôle n'a trouvé
  aucune mise à jour oubliée.
- [ESPHome, PR 22206](https://github.com/esphome/esphome/pull/22206) : une lenteur semblable, réglée en tournant l'image par carrés de 32 × 32 en
  mémoire externe.
- [ESPHome, PR 19241](https://github.com/esphome/esphome/pull/19241) : le même contrôleur d'écran, sans image dans l'ESP32.
- [lite, `rencache.c`](https://github.com/rxi/lite/blob/master/src/rencache.c) : des empreintes des ordres de dessin, pas des pixels.
- [u8g2](https://github.com/olikraus/u8g2), [LVGL](https://github.com/lvgl/lvgl) et [GxEPD2](https://github.com/ZinggJM/GxEPD2) : le dessin par morceaux.
- [M5GFX, pilote de l'IT8951](https://github.com/m5stack/M5GFX/blob/master/src/lgfx/v1/panel/Panel_IT8951.inl) : relecture et rotation de l'image.
- [Rendering Elimination](https://arxiv.org/pdf/1807.09449), HPCA 2019 : conçu pour des puces graphiques, et utile seulement à B. Une empreinte
  CRC32 par carreau leur suffit, sans aucune erreur dans leurs essais. Ils la calculent sur les données à dessiner, avant le dessin, ce qui suppose
  de savoir quels éléments touchent chaque carreau : trop complexe ici.
- [Fiche de l'IT8951](https://www.waveshare.com/w/upload/1/18/IT8951_D_V0.2.4.3_20170728.pdf) : 4 ou 8 Mo de mémoire propre, rotation et relecture.
- [Modes de dessin, E Ink](https://www.waveshare.com/w/upload/c/c4/E-paper-mode-declaration.pdf) : ce que fait chaque mode, et ses traces.

Connues par des extraits de recherche seulement :

- [PSRAM read-only performance](https://www.esp32.com/viewtopic.php?t=16131) et [PS Ram Speed](https://www.esp32.com/viewtopic.php?t=13356) : sur ESP32,
  environ 21 à 26 Mo/s en lecture continue à 80 MHz, et près de la moitié à 40 MHz.
- [PSRAM-less framebuffer strategy](https://esp32.com/viewtopic.php?t=41554) : de petits tampons internes de quelques lignes, l'idée de B.
- [The Cache Performance and Optimization of Blocked Algorithms](https://dl.acm.org/doi/pdf/10.1145/106973.106981) : travailler par blocs pour rester
  dans le cache, le principe de A.
- [Cache-Oblivious Algorithms](https://dl.acm.org/doi/10.1145/2071379.2071383) : transposer une matrice sans relire sans cesse la mémoire.
- [Accumulative Display Updating for Intermittent Systems](https://dl.acm.org/doi/fullHtml/10.1145/3358190) : un petit écran eInk et 8 Ko de mémoire,
  mais avec deux images complètes.
- [A compressed frame buffer](https://dl.acm.org/doi/abs/10.5555/1015090.1015309) : image compressée pour réduire la consommation, pas la mémoire au pire.
- [Transaction Elimination, Arm](https://arm.com/technologies/graphics-technologies/transaction-elimination) : une empreinte par carreau de 16 × 16 dans
  les puces graphiques.
- [Brevet Intel US 7986844](https://uspto.report/patent/grant/7986844) : des empreintes à la place d'une image de référence. Statut juridique non vérifié.
- [Ghostscript](https://ghostscript.readthedocs.io/en/latest/Language.html) : une page rejouée bande par bande.
