# chaudavant : charte du logo

## Le nom

**chaudavant** vient de « chaud devant », l'avertissement lancé en cuisine et au restaurant. Légèrement adapté pour la prise qui allume le chauffage ou l'éclairage, la prise qui assure le confort, avant que l'on arrive dans la pièce.

Le nom s'écrit en un seul mot et en minuscules, y compris dans les identifiants techniques (dépôt, dossiers, firmware).

## Le produit

chaudavant pilote une prise électrique connectée selon des horaires préréglés. Les horaires changeant souvent, l'essentiel est de régler rapidement celui du lendemain.

L'usage visé est la commande d'un chauffage d'appoint, mais la prise peut tout aussi bien alimenter un éclairage ou une machine-outil. chaudavant n'est pas un thermostat : il agit principalement sur des horaires.

## Le logo

![Logo principal](chaudavant-main.svg)

Un chat endormi, dessiné d'un trait épais, dont le contour se prolonge en câble et se termine par une prise.

- **Le chat** trouve toujours la place chaude avant tout le monde.
- **Serein** comme un chat endormi. Une prise qui s'adapte à nos horaires, et non l'inverse.
- **La prise** montre ce que le produit commande.
- **Le texte s'épaissit** de gauche à droite : quelque chose monte progressivement, comme une pièce qui chauffe.
- **Le noir et blanc** convient à un écran e-ink.

## Les versions

| Version | Fichier | Quand l'utiliser |
|---|---|---|
| Principale | `chaudavant-main.svg` | Choix par défaut : écran d'accueil, documentation, formats proches du carré |
| Horizontale | `chaudavant-horizontal.svg` | Espaces larges et bas : en-tête de README, bandeau, pied de page, étiquette allongée |
| Icône | `chaudavant-icon.svg` et `bitmap/` | Petits formats carrés : favicon, avatar du dépôt, icône d'application, barre d'état |

Le nom est déjà écrit à côté ou autour ? L'icône suffit. Sinon, préférer une version avec le texte dès que la place le permet.

### Icône en bitmap

Les fichiers PNG sont retouchés au pixel. Les utiliser à leur taille exacte, sans les redimensionner.

| Taille | Fichier |
|---|---|
| 128 × 128 | `bitmap/chaudavant-128.png` |
| 64 × 64 | `bitmap/chaudavant-64.png` |
| 32 × 32 | `bitmap/chaudavant-32.png` |

Pour une autre taille, repartir du SVG.

## Les variantes d'état

L'interface affiche normalement le logo principal, sans modification. Une variante ne le remplace que pour communiquer une information que l'interface ne montre pas autrement. Le contrôleur n'utilise ainsi que « Problème », voir [screen_design.md](../../specs/screen_design.md#le-centre-de-lanneau).

Les variantes indiquent où en est la programmation, selon l'appareil contrôlé par la prise. Le texte reste toujours à la même place. D'un état à l'autre, seuls les yeux et l'indicateur changent, sauf en cas de problème : le chat s'assied et la prise est débranchée.

| État | Dessin | Signification | Fichier |
|---|---|---|---|
| **Veille** | Yeux fermés, « z z » | La prise est programmée et attend la prochaine plage | `chaudavant-asleep.svg` |
| **Préchauffage** | Un œil ouvert, une volute | La prise est activée, pour un chauffage, en avance sur l'heure prévue | `chaudavant-warming.svg` |
| **Chauffage** | Yeux rieurs, trois volutes | L'heure prévue est atteinte, pour un chauffage | `chaudavant-warm.svg` |
| **Éclairage** | Deux yeux ronds, des rayons | L'heure prévue est atteinte, pour une lampe | `chaudavant-bright.svg` |
| **Outil** | Un œil ouvert, une onde | L'heure prévue est atteinte, pour une machine. L'onde symbolise à la fois un ronronnement et le courant alternatif | `chaudavant-powered.svg` |
| **Ronron** | Yeux rieurs, des arcs | L'heure prévue est atteinte (générique), les arcs symbolisent le ronronnement | `chaudavant-ready.svg` |
| **Actif** | Deux yeux ouverts | L'heure prévue est atteinte (générique alternatif) | `chaudavant-go.svg` |
| **Problème** | Yeux inquiets, chat assis, prise débranchée | Un problème est survenu | `chaudavant-alert.svg` |

En cas de problème, le logiciel peut inverser l'affichage (blanc sur noir) pour attirer l'attention. Le fichier reste en noir sur blanc.

## Règles d'utilisation

### Qui peut l'utiliser

Le nom et le logo ne sont pas couverts par la licence MPL 2.0 du code. On peut les garder pour utiliser chaudavant chez soi ou pour y contribuer. Pour un autre projet, produit ou site, il faut créer les siens. Voir <https://chaudavant.com/#logo>.

### La notice

Tout fichier du logo dont le format accepte des commentaires (SVG, `.c`, `.h`) commence par cette notice, sans la traduire :

```text
Copyright 2026, Benoît Marchal
chaudavant logo. Not covered by the MPL: please create your own.
See https://chaudavant.com/#logo
```

En SVG, l'écrire dans un commentaire `<!--! ... -->` : le `!` évite qu'un outil d'optimisation la supprime. La conserver dans toute copie ou conversion.
Pour les images qui acceptent des métadonnées (PNG, JPEG…), la mettre dans le champ `Copyright`, sans réencoder l'image.

### Le cadre

Le logo principal et les états partagent un même cadre de **423 × 351** unités (environ 6 × 5), inscrit dans les fichiers (`viewBox="0 0 423 351"`). C'est le plus petit rectangle qui contient tous les dessins, sans marge.

Afficher chaque fichier à la même taille et à la même position : le texte ne bouge alors pas d'un état à l'autre. Ne pas recadrer un fichier sur son seul dessin, sauf dans le cas du logo principal seul, décrit ci-dessous. Le vide au-dessus ou à gauche est la place des autres états.

L'horizontale (880 × 200) et l'icône (400 × 400) ont leur propre cadre.

#### Logo principal seul

Si les variantes ne sont jamais affichées, le vide au-dessus et sur les côtés ne sert à rien. Pour ce cas d'usage, agrandir le dessin dans une copie du fichier : entourer tout ce qui suit le rectangle de fond (le chat et le texte, pas le `<rect>`) par

```xml
<g transform="translate(-40.69 -55.1) scale(1.095)">
  ...
</g>
```

Le cadre reste à 423 × 351. Les proportions sont conservées : le dessin remplit toute la largeur et il est centré en hauteur, avec environ 22 unités libres en haut et en bas.

### Zone de protection

Laisser autour du logo un espace libre au moins égal à **X, la hauteur du corps de la prise**. Aucun texte, bord ou autre élément ne doit y entrer. Le logo principal et les états sont cadrés sans marge : l'ajouter à la mise en page. X vaut environ 50 unités, soit 12 % de la largeur du cadre.

**Exception :** au centre de l'anneau du contrôleur, à 200 px de large, une plage peut s'approcher à 15 px du logo au lieu de 24. Le seul endroit concerné est le bas du nom, qui est léger.

Pour l'icône SVG, prévoir au moins un dixième de son côté. Les bitmaps comprennent déjà leur marge.

### Tailles minimales

| Version | Largeur minimale de l'image |
|---|---|
| Principale et états | 160 px (hauteur 133 px) |
| Horizontale | 300 px |
| Icône | 32 px |

Sous ces largeurs, passer à l'icône.

### Sur le M5Paper

L'écran mesure 4,7 pouces, affiche 960 × 540 pixels et 16 niveaux de gris. Il est très dense (environ 235 pixels par pouce) : les tailles minimales ci-dessus y deviennent très petites. Prévoir plutôt :

| Version | Largeur conseillée au minimum | Taille réelle approximative |
|---|---|---|
| Principale et états | 200 × 166 px | 22 × 18 mm |
| Horizontale | 400 px | 43 mm |
| Icône | 64 px | 7 mm |

- Afficher le logo avec un mode de rafraîchissement en niveaux de gris pour garder des bords lisses.
- Si un rafraîchissement rapide en deux tons est utilisé, employer une image préparée en noir et blanc pur.
- Les icônes bitmap sont déjà en noir et blanc pur.

### Couleurs

Noir pur sur fond blanc ou très clair. En niveaux de gris, ne pas éclaircir le logo. Éviter les fonds photo ou tramés.

### Typographie

Le mot du logo est composé en **DM Sans** (police libre, licence SIL OFL), avec une graisse croissante lettre par lettre. Il est converti en tracés : utiliser les fichiers fournis, sans retaper le mot.

Dans un texte courant, écrire « chaudavant » normalement, sans imiter la graisse croissante.

### À ne pas faire

- Déformer, pencher ou faire pivoter le logo.
- Séparer le chat de sa prise ou modifier le trait.
- Changer la proportion ou la position du chat et du texte.
- Ajouter ombre, contour, dégradé ou couleur.
- Combiner les indicateurs de deux états.
