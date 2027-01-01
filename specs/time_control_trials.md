# Essais des contrôles d'heure

Comment régler une heure au doigt sur un écran eInk ? Ce fichier garde ce qu'on a essayé sur le
M5Paper v1.1 le 2026-12-29, y compris les échecs, et les sources consultées. Le besoin
est `SAI-10`, dans [ux.md](ux.md). Les hypothèses `HYP-04` à `HYP-06` sont closes, voir [retired.md](retired.md).

## Ce qu'on retient

Deux solutions fonctionnent. L'écran est maintenant dessiné autour d'un anneau, et le cadran y est le contrôle
par défaut, car il a la même logique. Curve Dial reste dans les réglages du firmware d'essai.

| | Curve Dial à effet Vernier | Cadran à trois anneaux |
|---|---|---|
| Geste | Partir de l'heure, puis tourner le doigt n'importe où | Toucher l'heure, puis choisir sur le cadran, en tapant ou en glissant |
| Vers 14:45, puis 9:15 | 4,3 s et 5,2 s | 0,1 s et 1,2 s sur un cadran déjà affiché |
| Place à l'écran | Presque rien | La moitié de l'écran, le temps du réglage |
| Prise en main | Un peu d'habitude, et un signe pour amorcer le geste | Immédiate |

### Curve Dial à effet Vernier

- On mesure l'angle entre deux morceaux successifs du trait, d'au moins 2 mm. Il n'y a pas de centre
  fixe : la main peut dériver sans fausser la valeur.
- L'effet Vernier : plus le cercle est petit et rapide, plus l'heure avance vite. À un tour par
  seconde, un tour vaut une heure. Ce gain varie comme le carré de la vitesse de rotation, entre 0,15
  et 6.
- Une vitesse fixe par tour, sans ce gain, fonctionne aussi mais elle est moins agréable.

### Cadran à trois anneaux

- **Anneaux :** 0 à 11 h au centre, 12 à 23 h au milieu, les minutes de 5 en 5 au bord. L'heure et les
  minutes choisies sont en blanc sur noir.
- **Taper :** l'heure, puis les minutes. Un appui plus court qu'un dessin doit compter aussi.
- **Glisser :** tourner sur un anneau change l'heure. Tirer droit la fige et mène aux minutes, même si
  le doigt traverse d'autres heures. Le produit n'a pas cette règle : il applique à tous les traits celle du premier, ci-dessous.
- **Ouverture :** le cadran s'ouvre quand on pose le doigt sur une heure, centré sous le doigt si le
  bord de l'écran le permet. Il se ferme après quelques secondes sans saisie, ou si l'on touche ailleurs. Le temps du
  dessin ne compte pas dans ce délai, sinon on ne peut pas lire le résultat. 2 s étaient trop courtes, 8 s trop longues. Dans le
  produit, ce délai dépend du geste.
- **Dessin :** voir [screen_design.md](screen_design.md#le-cadran-de-réglage).
- **Premier trait, depuis l'heure touchée :** il part du centre et traverse forcément des heures. La
  règle est donc différente : l'heure se choisit en ralentissant dessus. Un trait rapide vers le bord
  ne change que les minutes.
- **Ce geste ne se devine pas :** dans les 18 réglages mesurés le 2026-12-31, le mainteneur a toujours ouvert le cadran d'un appui, puis
  choisi l'heure d'un second geste. Il n'avait pas remarqué, depuis le premier essai, qu'on pouvait garder le doigt posé. Une fois qu'il
  l'a su, il l'a trouvé « pas mal ». Les deux façons restent possibles.
- **Trait très rapide :** dans ce firmware d'essai, il gardait l'heure visée, même si rien n'avait été dessiné avant le lever. Le produit ne
  garde que ce que l'utilisateur a vu (`SAI-02`).

### À régler

- L'heure bouge parfois encore après le lâcher : le dessin en cours se termine. Le produit retient alors l'heure de ce dessin (`SAI-02`).
- Tirer de l'heure vers les minutes n'est pas encore au point : le geste ne donne pas toujours ce qu'on veut. L'affichage, lui, est juste.
- Sur le cadran, on confondait 15 h et 15 min, même séparés par un blanc. Réglé le 2027-01-01 par un fond de points, voir
  [screen_design.md](screen_design.md#15-h-et-15-minutes).
- De 14 h vers 00, le trait longe l'anneau : l'essai donnait souvent 13 h.
- Le délai d'ouverture du cadran : 385 ms mesurées. Une version plus rapide a
  été essayée, sans relever la mesure.

## Tous les essais

Deux réglages à chaque fois : 14:00 vers 14:45, puis 14:45 vers 9:15. Chaque durée vient d'un seul essai
du mainteneur : seuls les grands écarts comptent.

| Contrôle | 14:45 | 9:15 | Verdict |
|---|---|---|---|
| Tourner n'importe où, un tour vaut une heure | 4,7 s | 6,1 s | Rapide et assez intuitif |
| Tourner, les heures près du départ, les minutes plus loin | 14,3 s | 23,4 s | **Écarté.** On ne sait jamais si l'on change les heures ou les minutes |
| Tourner, accélération selon le rayon du cercle | 17,6 s | 10,0 s | **Écarté.** Pas compris |
| Tourner, accélération selon la vitesse de rotation | 4,3 s | 5,2 s | **Retenu.** Le plus agréable des gestes tournants |
| Cadran fixe à trois anneaux | 0,1 s | 1,2 s | **Retenu.** Très rapide, compris tout de suite |
| Deux cadrans côte à côte, 0 à 11 h et 12 à 23 h | | | **Écarté.** Aussi rapide, mais on croit régler deux heures |
| Cadran ouvert sous le doigt, fermé au lâcher | 1,1 s | 3,4 s | Trop bref : on ne peut que glisser |
| Le même, ouvert encore 2 s après le lâcher | | | **Retenu.** On peut taper ou glisser |
| Toucher l'heure, puis la molette | 4,7 s | 10,2 s | Repli. La molette tenue dépasse l'heure voulue, sa répétition n'a pas été mise au point |

Une case vide n'a pas été mesurée.

Deux erreurs à ne pas refaire :

- **Exiger un retour au centre** entre l'heure et les minutes : l'anneau des minutes semble en panne.
- **Changer l'heure à chaque secteur traversé :** de 9 h vers 15 min, le doigt passe sur 3 h et donne
  3:15.

Le firmware [`trials/time_controls`](../trials/time_controls/) contient les contrôles retenus, le cadran
fixe et la molette. Le code des contrôles écartés n'est pas gardé.

## Nom du cadran

Nous n'avons trouvé ni nom établi ni description de cette combinaison exacte. Elle réunit trois idées
connues :

- **Le « dial time-picker »** d'Android, comparé en 2018 à des rouleaux de chiffres. En mode 24 heures, il
  a deux anneaux d'heures. Les minutes se règlent ensuite, sur un second cadran.
- **Slide-Clock :** poser le doigt sur l'heure, puis glisser vers les minutes, sans lever.
- **Les menus circulaires concentriques,** où un seul trait traverse plusieurs niveaux.

On l'appelle ici « cadran à trois anneaux ».

## Sources

Lues :

- m.c. schraefel, G. Smith et P. Baudisch, « Curve Dial: Eyes-Free Parameter Entry for GUIs », CHI 2005.
  L'idée de suivre la courbure, et l'effet Vernier. L'article ne donne pas de formule.
  [Page du projet](https://www.patrickbaudisch.com/projects/curvaturedial/index.html), avec une vidéo du geste.
- N. A. B. Skogstrøm et al., « A Comparison of two Smartphone Time-Picking Interfaces: Convention versus
  Efficiency », NordiCHI 2018, [doi:10.1145/3240167.3240233](https://doi.org/10.1145/3240167.3240233).
  Après quelques essais, le cadran est plus rapide que les rouleaux.
- A. Lundin, « Circular Scrolling Improved », 2013, licence MIT. Une implémentation en JavaScript d'un geste
  proche de Curve Dial, à essayer au trackpad :
  [démonstration](http://galundin.github.io/circular-scrolling-improved) et
  [code](https://github.com/galundin/circular-scrolling-improved). Elle mesure aussi l'angle entre deux
  morceaux du trait. On lui doit l'accélération selon la vitesse de rotation : l'idée, pas le code.
- C. Plaisant et B. Shneiderman,
  [étude de 1992](https://www.cs.umd.edu/~ben/papers/Plaisant1992Scheduling.pdf) sur la programmation
  d'appareils de la maison par écran tactile. Elle recommande de glisser des drapeaux sur une ligne de
  24 heures. Lue en partie, non essayée ici.
- M. Mittal, [Slide-Clock](https://medium.com/@muditmittal/slide-a-multi-touch-gesture-7c6686b5b170).
  Son auteur annonce 0,9 s en moyenne, sans détailler le protocole.
- K. H. Skorupska, T. Omelan et al., « A Dedicated E-Paper Design System for Mobile Phones: Limitations,
  Design Process and Implementation Insights », CHI 2026,
  [doi:10.1145/3772318.3791459](https://doi.org/10.1145/3772318.3791459). L'article présente Mudita Mindful
  Design (MMD) : [code](https://github.com/mudita/MMD) et
  [guide](https://zeroheight.com/956ff055a/p/79359a-mudita-mindful-design).
  - **Utile pour tout l'écran :** du noir et du blanc purs, des contrôles visibles plutôt que des gestes
    cachés, une mise en page stable, peu de grandes zones noires, un début et une fin bien distincts.
  - **Écarté :** leur réglage de l'heure, car il repose sur des boutons.

Connues par des citations ou des extraits seulement :

- T. Moscovich et J. F. Hughes,
  [« Navigating Documents with the Virtual Scroll Ring »](https://www.moscovich.net/papers/scrollring04.pdf),
  UIST 2004. L'autre approche du geste tournant : elle suit un centre mobile.
- F. Guimbretière et T. Winograd, « FlowMenu », UIST 2000. Un cadran à centre fixe. Écarté : la main dérive
  si l'on ne regarde pas le centre.
- J. Francone et al., [« Wavelet Menus on Handheld Devices »](http://iihm.imag.fr/publs/2010/AVI10-Francone-Bailly-Lecolinet-Nigay.pdf),
  AVI 2010. Des menus circulaires concentriques.
