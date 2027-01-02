# Dessin de l'écran

Le langage visuel du contrôleur et le comportement exact de l'affichage. Ce fichier dit comment
l'écran remplit les besoins de [ux.md](ux.md). Les mesures sont en pixels, pour le M5Paper en portrait,
540 × 960.

Le composant [`screen`](../components/screen/) le dessine, sauf les problèmes, du ticket
[#38](https://github.com/psol/chaudavant/issues/38), que montre le firmware temporaire [`trials/screen_layouts`](../trials/screen_layouts/). Chaque
règle vient d'un essai ou d'une discussion : on peut la changer, avec une meilleure raison.

![L'écran verrouillé, puis réveillé, le réglage d'une heure et l'annonce d'un effet immédiat](images/screen.png)

## Principes

- **Du papier et de l'encre.** On souligne, on remplit. Ni ombre, ni couleur, ni
  animation : l'écran eInk les rend mal, et ces signes s'en passent. Le gris ne sert qu'à un bouton sans effet.
- **Un seul thème, le cercle.** Les noms des plages suivent l'anneau. L'anneau, les petits anneaux du semainier et
  le cadran de réglage suivent la même logique : le matin à l'intérieur, l'après-midi à l'extérieur. On ne
  l'apprend qu'une fois.
- **L'anneau montre, les noms choisissent.** Toucher l'anneau n'a aucun effet. Mais un nom réagit jusqu'au bord de l'anneau : on a
  envie de toucher là où l'écran se noircit.
- **La vue d'ensemble et le détail.** L'anneau montre le rapport entre les plages, le texte autour donne
  leur nom et leurs heures.
- **Des signes légers.** Un trait a l'épaisseur de celui de l'anneau. Plus épais, il alourdit tout l'écran.
- **L'état reste, l'action disparaît.** En veille profonde, le toucher ne répond pas. Seuls les signes d'état restent
  affichés (`AFF-05`). C'est aussi vrai des plages quand la [prise est inaccessible](#un-problème-à-signaler). Au réveil, les signes d'action reviennent avec l'heure : on voit que l'écran répond.
- **Rien que l'utile.** Les heures d'une plage ne s'affichent que si elle est choisie.
- **En portrait seulement.** L'écran ne tourne pas. Ce sens va bien avec la forme du boîtier.
- **Beaucoup de blanc,** surtout autour du logo.

## Les signes

| Signe | Où | Sens | En veille |
|---|---|---|---|
| Trait fin du côté de l'anneau, nom en gras | Nom d'une plage | Plage choisie pour le jour affiché | Reste |
| Souligné de points | Heures d'une plage | Une heure qui se règle au toucher | Disparaît |
| Souligné d'un trait | Semainier | Le jour affiché | Reste |
| Mot en gras dans un cadre arrondi | Bandeau, feuille | Une action, comme « Réessayer » ou « Annuler » | Disparaît |
| Le même, grisé | Feuille | Une action sans effet pour l'instant | Disparaît |
| Forme pleine | Anneau | Plage choisie | Reste |
| Forme vide, au bord noir | Anneau | Plage non choisie | Reste |
| Case noire, chiffres blancs | Cadran | La valeur en cours de réglage | Sans objet |
| Trait épais sur toute la largeur | Bas de l'écran | Début du bandeau de message ou de la feuille | Reste pour le bandeau si la prise est inaccessible. Disparaît avec la feuille |
| Petite batterie, plus ou moins pleine | En haut à droite | La charge du contrôleur | Reste, mais disparaît contrôleur éteint (`AFF-05`) |

## Les zones

De haut en bas (`AFF-02`) :

1. **Le jour affiché :** « Aujourd'hui », « Demain » ou « Jeudi », en grand, à gauche, toujours à la même taille. Les images
   de ce fichier montrent encore « Aujourd'hui » plus petit. Le jour affiché au départ suit `AFF-11`. Une petite batterie, plus ou moins pleine, est à droite.
2. **Les premières plages,** au-dessus de l'anneau.
3. **L'anneau,** avec l'heure ou le logo au centre.
4. **Les plages suivantes,** au-dessous de l'anneau.
5. **Le semainier :** sept petits anneaux, d'aujourd'hui aux six jours suivants.

Le [bandeau de message](#le-bandeau-de-message) recouvre le bas du semainier. La [feuille](#la-feuille) prend le bas de l'écran, et
l'anneau remonte.

### Le blanc autour de l'anneau

- Il reste environ 28 pixels, soit 3 mm, entre une plage de l'après-midi et le trait d'un nom. Un texte droit en
  demanderait 40 : les courbes parallèles se séparent mieux.
- Sur les côtés, quand une plage écarte le 15 ou le 21, il ne reste que 5 pixels jusqu'au bord de l'écran.

## L'anneau

### Lire l'heure

- Un tour fait 12 heures, comme une horloge : 0 h et 12 h en haut. Un tour de 24 heures déroute.
- Un seul cercle est dessiné. De 0 à 12 h, les plages sont à l'intérieur ; de 12 à 24 h, à l'extérieur.
  8:00 et 20:00 sont donc au même angle, de part et d'autre du trait. L'essai montre qu'on ne les confond pas.
- En bas du cercle, le temps va de droite à gauche, comme sur une horloge.
- **Quatre chiffres suffisent :** 0 en haut et 6 en bas, à l'intérieur ; 15 à droite et 21 à gauche, à l'extérieur. Chacun
  rappelle, sans insister, de quel côté du trait se lit sa demi-journée. Un nouvel utilisateur en a besoin ; au
  quotidien, on le retient. En haut et en bas, l'extérieur reste libre pour les noms.
- Un petit trait marque les heures qui ne sont pas des multiples de 3. En face d'un chiffre, il n'y en a pas : « 15 »
  paraîtrait négatif.
- Quand une plage, choisie ou non, passe à moins de 25 minutes d'une heure, le chiffre s'écarte et le petit trait
  disparaît. Chaque côté du trait se règle seul.
- **Le chiffre ne s'écarte que du nécessaire :** juste au-delà des plages présentes à cette heure-là. Une plage fine
  contre le trait le déplace donc peu, même si d'autres plages prennent plus de place ailleurs. Écarter tous les
  chiffres de la même distance les laissait loin du trait, sans raison visible.
- L'anneau ne marque ni l'heure actuelle, écrite au centre, ni la plage en cours.
- L'anneau ne porte pas le nom des plages. Un nom long n'y tiendrait pas, et sa place dépendrait des heures. Les noms
  se trouvent [autour](#les-plages-autour-de-lanneau), à des places fixes.

### Même surface dedans et dehors

Pour une plage seule, une heure occupe la même surface à l'intérieur et à l'extérieur. À épaisseur égale, une
plage de l'après-midi paraîtrait plus importante, car le tour est plus long dehors. Elle est donc plus fine.

Avec `R` le rayon du milieu du trait, `g` la distance de là aux plages, et `r` le rayon intérieur des
plages du matin, le rayon extérieur des plages de l'après-midi est :

`√((R + g)² + (R − g)² − r²)`

| Mesure | Valeur |
|---|---|
| Centre | x = 270, y = 440 |
| Rayon du trait `R` | 198 |
| Épaisseur du trait | 5 |
| Du milieu du trait à une plage `g` | 6, soit 3 à 4 de blanc visible |
| Plages du matin | du rayon 152 au rayon 192, soit 40 d'épaisseur |
| Plages de l'après-midi | du rayon 204 au rayon 235, soit 31 d'épaisseur |
| Bord d'une plage non choisie | 3, ou 2 si la plage a moins de 10 d'épaisseur |
| Chiffres | à 18 du trait, ou à 18 au-delà des plages présentes à cette heure |
| Petits traits des heures | 10 de long, 3 de large |

Une plage de 45 minutes fait ainsi environ 67 pixels de long le matin et 86 l'après-midi, contre 17 sur
une barre de 24 heures qui prend toute la largeur.

### Plages qui se chevauchent

- **Elles se partagent l'épaisseur,** avec 4 pixels de blanc entre elles. L'ensemble ne dépasse jamais
  la place d'une seule plage : ni le chat ni le bord de l'écran ne sont touchés.
- **L'ordre :** par heure de début, puis par heure de fin, donc la plus courte d'abord. Aux mêmes heures, la
  plage créée en premier passe devant. C'est aussi l'ordre des noms.
- Chaque plage occupe un couloir. Dans cet ordre, elle prend le premier couloir libre en partant du trait. Les
  plages qui passent midi se placent avant toutes les autres.
- On compte les couloirs, pas les plages. Si Tigre croise Glacier et que Glacier croise Long, sans que Tigre
  croise Long, deux couloirs suffisent : Tigre et Long sont dans le même.
- Les plages liées par des chevauchements ont toutes la même épaisseur, même si la première ne touche pas la
  dernière. Une plage isolée garde l'épaisseur entière.
- Le matin et l'après-midi se calculent séparément. Une plage de 10:00 à 15:00, croisée par une autre à
  13:00, n'est amincie que l'après-midi.
- Le calcul compte toutes les plages, choisies ou non : choisir une plage ne déplace pas les autres.
- Deux plages qui se suivent, comme 9:00–10:00 et 10:00–11:00, ne se chevauchent pas. Aucun blanc ne les
  sépare : choisies toutes les deux, elles forment une seule bande noire.
- L'égalité des surfaces n'est alors plus qu'approchée, à cause du blanc entre les couloirs :

| Couloirs | Épaisseur le matin | Épaisseur l'après-midi |
|---|---|---|
| 1 | 40 | 31 |
| 2 | 18 | 13 |
| 3 | 10 | 7 |
| 4 | 7 | 4 |

### Plages qui passent midi

![De gauche à droite : une plage passe midi, une autre commence à midi, deux passent midi, trois passent midi. En haut non choisies, en bas choisies](images/noon.png)

Une plage qui passe midi doit se lire comme une seule plage. Dessinée en deux morceaux fermés, elle donne
l'impression d'un bogue : cinq formes pour quatre plages.

- **Une plage passe midi :** elle traverse le trait en haut du cercle et forme une seule pièce, au bord
  continu. Elle prend le couloir contre le trait, des deux côtés, avant toutes les autres.
- **Une autre commence ou finit à midi :** elle ne traverse pas. Son bord est fermé.
- **Deux ou trois passent midi :** la première dans l'ordre du temps traverse. Les suivantes ont deux
  morceaux, sans bord du côté de midi, pour montrer qu'elles continuent. L'essai montre que cela reste clair :
  la liaison de la première fait comprendre les autres.

Le passage a 10 minutes de large, 5 de chaque côté de midi.

À minuit, il n'y a rien à traverser : une plage tient dans une journée (`PLG-01`). Mais minuit et midi sont au même endroit, en haut du
cercle. 0:00–1:00 et 11:00–12:00 s'y toucheraient et paraîtraient n'être qu'une plage, comme 23:00–24:00 et 12:00–13:00.

- **S'il y a une plage de chaque côté,** celle de minuit laisse 10 minutes de blanc en haut du cercle. Le blanc est du côté de minuit, car
  la plage de midi peut traverser le trait.
- Une plage de minuit seule va jusqu'en haut.

## Le centre de l'anneau

Écran verrouillé, le centre montre normalement le [logo principal](../assets/logo/guidelines.md), sans modification :
c'est la marque du produit. Contrôleur réveillé, l'heure le remplace. Une variante ne le remplace que pour une
information que le reste de l'écran ne montre pas.

| Situation, de la plus prioritaire à la moins prioritaire | Au centre |
|---|---|
| Une heure est en cours de réglage | Rien : le cadran cache une moitié de l'anneau et [dit déjà tout](#le-cadran-de-réglage) |
| Un échange avec la prise est en cours (`AFF-17`). Contrôleur réveillé seul : seulement s'il corrige la prise | La prise avec deux flèches qui tournent, et « Synchronisation » |
| Heure inconnue, aucune prise mise en service ou prise inaccessible (`AFF-04`) | Le chat « Problème ». [La cause](#un-problème) est dans le bandeau. Dessous, « Batterie faible » si c'est aussi le cas |
| Un changement n'est pas encore dans la prise (`AFF-17`) | La prise avec trois points, et « Modifié » |
| La communication vient d'être confirmée (`AFF-17`) | La prise cochée, avec « Enregistré » ou « La prise répond » |
| Contrôleur réveillé, heure non vérifiée depuis 24 heures | L'heure, avec « non vérifiée » dessous |
| Contrôleur réveillé | L'heure |
| Écran verrouillé, batterie faible (`AFF-04`) | Le chat « Problème », avec la cause dessous |
| Écran verrouillé, état de la prise inexpliqué (`AFF-04`) | Le chat « Problème », avec la cause dessous |
| Écran verrouillé, heure non vérifiée depuis 24 heures | Le chat « Problème », avec la cause dessous |
| Écran verrouillé, prise allumée ou non | Logo principal |

Après la v1, le préchauffage aura sa variante : la prise s'allume alors avant l'heure que montre l'anneau.

### L'heure

- Elle s'affiche quel que soit le jour affiché, et disparaît en veille profonde ou contrôleur éteint (`AFF-05`).
  Le chat endormi revient alors : il dort quand le contrôleur dort.
- Un réveil périodique ne la fait pas réapparaître : personne ne regarde, et elle serait vite fausse.
- Elle ne se touche pas.
- Elle suit le style du nom dans le logo : la police DM Sans, de plus en plus grasse d'un caractère à l'autre. On ne
  la confond donc pas avec les heures d'une plage, en Inter, plus petites et courbes.
- Elle a un zéro devant, comme « 07:30 », contrairement aux heures des plages. Sans lui, il manquerait une
  étape dans la progression.
- Les traits verticaux font environ 4, 6, 7, 9 et 13 pixels. Le pas grandit vers la fin : avec 10 puis 11 pixels, les
  deux derniers chiffres paraissaient identiques. Ce sont les graisses 250, 350, 480, 600 et 1000, au corps 74.

### La confirmation

![Modifié, en cours d'enregistrement, enregistré, puis la prise répond](images/confirmation.png)

La même prise de courant sert avant et après. Seuls le signe sur son coin et le texte changent :

| Moment | Signe | Texte |
|---|---|---|
| Dès le changement, pendant la temporisation | Trois points | « Modifié » |
| Pendant tout échange avec la prise | Deux flèches qui tournent | « Synchronisation » |
| Après un envoi relu | Coche | « Enregistré » |
| Après une simple lecture, au réveil ou pour un jour que la prise ne contient pas encore | Coche | « La prise répond » |
| Après « Allumer 1 h », « Éteindre » ou « Rallumer » (`EXE-05`, `AFF-15`), ou un changement qui allume ou éteint la prise (`SAI-11`) | Coche | « Prise éteinte » ou « Prise allumée » |

- La coche dans un disque noir est le signe du bandeau : la prise est là et la communication passe. Elle répond au chat
  assis, dont la prise est débranchée.
- « Modifié » et « Enregistré » sont familiers : ce sont les mots du web.
- Sur l'écran eInk, il n'y a que trois dessins, sans animation ni compte à rebours.
- L'heure disparaît pendant ce temps. Ce n'est pas gênant : elle sert seulement à vérifier que le contrôleur est à l'heure.
- Le trait de la prise a l'épaisseur de celui du chat. Le dessin de référence est
  [plug-ok.svg](images/plug-ok.svg).
- Le texte est en SemiBold 28, avec le haut des majuscules à y = 492.
- L'ensemble est assez haut pour laisser au moins 24 pixels de blanc entre « La prise répond » et une plage du matin,
  même de 4:00 à 8:00. « Synchronisation » est plus long et en laisse 20. Il s'écrit sans points de suspension : avec eux, il n'en
  restait que 8, et les flèches disent déjà que l'échange continue.
- **Un signe par étape.** Les trois points disent qu'un changement attend, les flèches que la prise et le contrôleur se parlent, la
  coche que c'est fini. Avec trois points pour les deux premières, seul le texte les distinguait.
- **Essayé par le mainteneur sur le M5Paper,** avec une prise simulée : les trois signes, leurs textes, les deux annonces d'un effet
  immédiat et l'attente de 10 secondes. Tout est clair pour lui. Il connaît le produit : un nouvel utilisateur reste à essayer.
- La coche reste 10 secondes, puis l'heure revient. Un nouveau choix ou le réglage d'une heure l'enlève tout de
  suite.
- **Un seul texte pour tous les échanges.** Ce qui compte, c'est de voir que le contrôleur parle à la prise, puis qu'elle a confirmé ou non.
- L'image ci-dessus date d'avant ce texte unique : elle montre encore « Enregistrement… », et trois points pendant l'échange.
- Si le contrôleur s'est réveillé seul et corrige la prise, « Synchronisation » s'affiche pendant l'envoi. Il n'y a ensuite pas de
  coche : l'écran verrouillé revient tout de suite, pour économiser la batterie.
- On peut la manquer sans conséquence : si l'envoi échoue, un problème s'affiche et reste.

### Un problème

![Prise inaccessible, réveillé puis en veille ; heure non vérifiée, réveillé puis en veille ; batterie faible, réveillé puis en veille ; prise allumée à la main ; prise inaccessible et batterie faible](images/problem.png)

Le bandeau porte la cause et l'action. Le centre montre la gravité : le chat de la variante « Problème » remplace l'heure
quand rien ne peut être programmé, l'heure reste quand on peut continuer.

| Situation (`AFF-04`) | Au centre, réveillé | Bandeau | En veille |
|---|---|---|---|
| Heure inconnue | Le chat | « Heure inconnue », « Réessayer » | Le chat, et le bandeau sans bouton |
| Prise inaccessible | Le chat | « Prise inaccessible depuis 20:30 », « Réessayer » | Le chat, et le bandeau sans bouton |
| Heure non vérifiée depuis 24 heures | L'heure, et « non vérifiée » | « Heure non vérifiée depuis hier », « Réessayer » | Le chat, et « Heure non vérifiée », « depuis hier » dessous |
| Batterie faible | L'heure | « Batterie faible, à recharger », sans bouton | Le chat, et « Batterie faible », « à recharger » dessous |
| État inexpliqué | L'heure | « Synchronisation nécessaire », « Réessayer » | Le chat, et « Synchronisation », « nécessaire » dessous |

- S'il y a plusieurs problèmes, l'ordre est l'heure inconnue, la prise inaccessible, la batterie, l'état inexpliqué, puis l'heure. La prise inaccessible et la batterie faible
  s'affichent ensemble : l'une dans le bandeau, l'autre sous le chat. L'une peut durer et cacher l'autre jusqu'à l'arrêt du
  contrôleur.
- Quand le bandeau de la batterie est fermé, la petite batterie presque vide reste en haut à droite.
- « non vérifiée » reste sous l'heure quand le bandeau est fermé. Le doute porte sur l'heure, il s'écrit donc près d'elle.
- Ce chat est haut et étroit, contrairement au logo : on distingue les deux de loin. Il a la même échelle, et n'a jamais
  le nom « chaudavant ».
- Il est haut de 128. Seul, il commence à 65 au-dessus du centre de l'anneau. Avec la cause dessous, à 98 au-dessus, et les
  majuscules des deux lignes commencent à 52 et à 80 au-dessous.
- Il est placé un peu à droite de son milieu exact, car le chat est plus lourd que la prise débranchée.
- Pendant le réglage d'une heure, le cadran cache une moitié de l'anneau : le problème s'efface, puis revient dès que
  le cadran se ferme.

### Le logo

- Son image mesure 200 × 166. Elle réserve de la place aux autres états : le dessin, chat et nom, n'en occupe que
  183 × 134. C'est le dessin qui est au centre de l'anneau, pas l'image.
- Il reste ainsi 40 pixels entre le logo et une plage, quelles que soient les heures.

Avant ce centrage, l'image avait été placée d'après toutes ses variantes, avec les volutes de chaleur au-dessus du chat :

| Taille de l'image et place essayées | Constat |
|---|---|
| 192 de large, centrée | Un peu petite |
| 232, centrée | Lisible à bout de bras dans les trois états essayés, mais paraît cogner le cercle |
| 216, 12 sous le centre | Mieux placée, mais touche presque |
| 216, 24 sous le centre | Le nom touche une plage vers 7:30, vu sur un dessin |
| 200, 12 sous le centre | Le dessin est en réalité 28 trop bas, et le nom proche d'une plage de 4:00 à 8:00 |
| 200, dessin centré | **Retenu** |

## Les plages autour de l'anneau

Les noms suivent des cercles de même centre que l'anneau : les premières plages au-dessus, les suivantes au-dessous.
L'anneau sépare les deux rangées, donc on sait toujours à quelle plage va un trait ou une heure. Grâce à la courbe,
les textes peuvent être proches de l'anneau sans paraître le toucher.

- **L'ordre** est celui du temps (`AFF-09`), de gauche à droite, au-dessus puis au-dessous. Les égalités sont celles de
  l'anneau : la plus courte d'abord, puis la plus ancienne. Avec un nombre impair, la rangée du haut en a une de plus.
- **Chaque rangée est centrée.** Deux plages sont donc l'une au-dessus de l'anneau, l'autre au-dessous, au milieu.
- **La place d'un nom ne dit rien de son heure.** Elle ne dépend que de l'ordre. Seules les formes pleines de
  l'anneau montrent les heures.
- **Une plage non choisie** ne montre que son nom. Un jour vide reste ainsi très léger.
- **Une plage choisie** a son nom en gras, un trait de l'épaisseur de l'anneau, et ses heures, sous la forme
  « 7:00 – 7:45 ». De l'anneau vers l'extérieur, on trouve toujours le trait, le nom, puis les heures.
- **Toucher le nom** choisit la plage pour le jour affiché, ou l'enlève. **Toucher une heure** la règle. Pour régler
  une plage non choisie, il faut donc d'abord la choisir.
- Pendant un réglage, l'ordre ne change pas : la plage ne bouge pas sous le doigt. Elle prend sa nouvelle place à la
  fin, parfois de l'autre côté de l'anneau.
- Les heures s'écrivent sans zéro devant : 7:00. La fin de la journée s'écrit 24:00.

Les rayons partent du centre de l'anneau et visent le milieu du texte :

| Mesure | 2 à 4 plages | 5 plages |
|---|---|---|
| Trait, 5 d'épaisseur | 266 | 280 |
| Longueur du trait | 112 | 94 |
| Nom, au-dessus et au-dessous | 293 et 291 | 307 et 305 |
| Heures, au-dessus et au-dessous | 333 et 323 | 347 et 337 |
| Angle entre deux plages voisines | 38° | 29° |
| Taille du nom | 26 | 24 |

- À cinq plages, des rayons plus grands donnent plus de largeur à chaque nom.
- Au-dessus, les heures sont plus loin du nom : leur souligné de points se trouve entre les deux.
- **Un nom fait au plus 145 pixels de large,** en gras, à la taille de cinq plages : « Après-midi » passe, « Bibliothèque » non. Un nom
  plus long est refusé à la saisie, comme un caractère que la police n'a pas. La limite ne dépend pas du nombre de plages : en
  ajouter une ne rend jamais un nom trop long. **Écarté :** écrire les noms longs plus petit. Ils se liraient moins bien de loin.

## Le semainier

- Un petit anneau par jour, avec la même logique que le grand, sans chiffres. Il ne montre que les plages
  choisies, réunies si elles se chevauchent ou se suivent. Le jour s'écrit en trois lettres dessous.
- Il sert à voir qu'un jour diffère d'un autre, pas à lire une heure.
- Toucher un jour l'affiche en grand. Il est alors souligné.
- Aujourd'hui se trouve à gauche, avec les autres jours, et se modifie comme eux (`SAI-09`).

## Le bandeau de message

Il montre les alertes d'`AFF-14`, sur le modèle du
[snackbar](https://zeroheight.com/956ff055a/p/238872-snackbar) de MMD. MMD déconseille d'y mettre une alerte du système. On s'en
écarte : une seule place pour ces messages vaut mieux qu'un signe de plus.

- Il est blanc, avec un trait de 6 pixels au-dessus et 96 pixels de haut en tout. Il recouvre les noms des
  jours et coupe les petits anneaux : on voit ainsi qu'il est posé sur l'écran. Aligné sur une ligne,
  il se confondrait avec un jour.
- De gauche à droite : une icône si elle est utile, une seule ligne de texte, une seule action.
- L'action est un mot en gras dans un cadre arrondi, comme chez MMD. Un cadre alourdirait un nom de plage, mais ici il n'y
  en a qu'un, et on ne le voit que contrôleur réveillé.
- Il ne touche jamais le jour caché dessous.

### Un effet immédiat

- **Si un changement allume ou éteint la prise tout de suite** (`SAI-11`), le bandeau dit « La prise va s'allumer » ou « La
  prise va s'éteindre », avec un point d'exclamation dans un disque noir et « Annuler ». C'est vrai en choisissant une plage comme en
  réglant une heure, et quel que soit le jour affiché : l'anneau ne montre pas cet effet.
- Il reste jusqu'à la [confirmation](#la-confirmation), ou jusqu'au toucher suivant. Ce toucher garde son effet normal, sauf
  sur le bandeau lui-même.
- **On ne ferme que ce qui est affiché.** Un cadran ouvert cache l'annonce, et les appuis pour régler une autre heure ne l'effacent pas :
  elle s'affiche à sa fermeture.
- « Annuler » défait le dernier changement, y compris l'heure qui a bougé avec. Le bandeau disparaît, sauf si un changement plus ancien
  doit encore allumer ou éteindre la prise : un second appui l'annule à son tour.
- Feuille ouverte, il n'y a pas de bandeau : la [ligne de la prise](#la-ligne-de-la-prise) porte le même texte. « Annuler » ou
  « Rétablir », juste au-dessus, revient en arrière.

### Un problème à signaler

Cinq situations. Il n'y a pas d'icône : le texte et le bouton prennent toute la largeur. Quand l'alerte s'affiche, se ferme ou
revient est dans `AFF-04` et `AFF-14`.

| Situation (`AFF-04`) | Texte | Bouton |
|---|---|---|
| Heure inconnue | « Heure inconnue » | « Réessayer », absent en veille |
| Prise inaccessible | « Prise inaccessible depuis 20:30 » | « Réessayer », absent en veille |
| Batterie faible | « Batterie faible, à recharger » | Aucun |
| État inexpliqué | « Synchronisation nécessaire » | « Réessayer » |
| Heure non vérifiée | « Heure non vérifiée depuis hier » | « Réessayer » |

- Il n'y a pas de délai : le bandeau attend un geste, la fin du problème ou la veille.
- Toucher le bandeau à côté du bouton le ferme aussi, si le problème peut être ignoré. Les points sous les heures rappellent
  discrètement que le reste de l'écran réagit toujours.
- Pendant un échange, le bouton disparaît et le centre montre « Synchronisation ». S'il réussit, le bandeau se ferme, et la
  [confirmation](#la-confirmation) s'affiche. S'il échoue, le bouton revient.
- S'il y a plusieurs situations : l'heure inconnue, la prise inaccessible, la batterie faible, l'état inexpliqué, puis l'heure non vérifiée. « Non vérifiée »
  se lit de toute façon au centre.
- **Heure inconnue ou prise inaccessible, l'écran est bloqué,** sauf ce qui permet de se connecter à une prise (`AFF-04`) : « Réessayer », la molette
  pour ouvrir la feuille et, après la v1, « QR code » pour en mettre une autre en service. Les plages ne réagissent plus,
  et le souligné de points disparaît sous les heures : il inviterait à toucher.

## La feuille

Elle remplit `AFF-16`, sur le modèle de la [bottom sheet](https://zeroheight.com/956ff055a/p/62f39e-bottom-sheets) de MMD.

![Après un changement ; après une annulation ; prise allumée à la main ; pendant un échange](images/sheet.png)

- La molette vers le haut l'ouvre, vers le bas la ferme. Répéter le même geste ne fait rien de plus. Ouvrir la feuille ferme un
  bandeau qu'on peut ignorer.
- **Rien à l'écran n'annonce la feuille,** et elle n'a pas de bouton pour la fermer. MMD demande une sortie visible. On s'en écarte :
  le geste s'apprend une fois, comme secouer un iPhone pour annuler.
- Elle s'ouvre d'elle-même au réveil pour une prise commandée à la main (`AFF-15`), dès que la prise a répondu, et reste ouverte si cet état
  change. Un cadran ouvert se ferme, et l'heure réglée est gardée. « Synchronisation » a prévenu que l'écran pouvait encore changer.
- **L'anneau remonte,** pour deux raisons. La feuille est plus haute, donc toutes ses lignes tiennent. Et le mouvement confirme
  le geste : on pousse la molette vers le haut, et la feuille pousse le contenu de l'écran vers le haut.
- **Les noms des plages disparaissent,** pour laisser cette place. L'anneau et le jour affiché suffisent à montrer l'effet d'une
  annulation.
- **Le semainier passe en haut de la feuille.** Une feuille ordinaire l'aurait caché, alors qu'il montre les autres jours. Toucher
  un jour l'affiche, comme d'habitude.
- Dessous, chaque ligne a un texte à gauche et un bouton à droite. Les lignes ne changent jamais de place.
- **Deux tailles de boutons seulement.** « Annuler » et « Rétablir » sont plus étroits, car leurs textes peuvent être longs. Tous les autres
  ont la même largeur. Avec plus de blanc autour de « Allumer 1 h », « Réessayer » toucherait « Prise inaccessible depuis 20:30 ».
- L'anneau ne remonte pas plus haut : « Aujourd'hui » toucherait une plage qui finit à minuit.
- **En veille profonde, la feuille se ferme.** Les noms et les heures des plages reviennent, et l'écran ne dit plus rien d'une
  prise commandée à la main (`AFF-15`).

| Ligne | Texte | Bouton |
|---|---|---|
| 1 | L'action qui sera annulée | « Annuler » |
| 2 | L'action qui sera rétablie | « Rétablir » |
| 3 | [L'état de la prise](#la-ligne-de-la-prise) | « Allumer 1 h », « Éteindre », « Rallumer » ou « Réessayer » |
| 4 | « Verrouiller l'écran » | « Verrouiller » |

Après la v1, « Saisie sur téléphone » et son bouton « QR code » demandent une cinquième ligne. Sa place reste à trouver, dans
[#30](https://github.com/psol/chaudavant/issues/30).

### Annuler et rétablir

- Le texte décrit l'action telle qu'elle a été faite : « Vendredi : Objectif choisi », « Aujourd'hui : Tigre retiré » ou
  « Tigre : 6:00 à 7:45 ». Le jour s'écrit comme en haut de l'écran. Une heure ne cite pas de jour : elle change tous les jours.
- **Ce qui est affiché à côté du bouton est ce qui sera annulé ou rétabli.** Un second appui, avant que le nouveau texte soit affiché, est
  ignoré (`SAI-04`) : on ne saurait pas ce qu'il annule. Un dessin qui ne change pas ce texte ne fait perdre aucun appui.
- Après l'appui, l'écran passe au jour concerné (`SAI-12`) : on voit le résultat avant d'annuler l'action précédente.
- Sans rien à annuler ou à rétablir, le texte est vide et le bouton grisé. Prise inaccessible, le bouton est grisé aussi, mais le
  texte reste : rien n'est oublié. Le gris est un damier de pixels noirs et blancs : il
  s'affiche aussi en mode rapide.

### La ligne de la prise

| Situation, de la plus prioritaire à la moins prioritaire | Texte | Bouton |
|---|---|---|
| Un échange avec la prise est en cours (`AFF-17`) | « Synchronisation… » | Aucun |
| Heure inconnue (`AFF-04`) | « Heure inconnue » | « Réessayer » |
| Aucune prise mise en service, ou réglages perdus (`AFF-04`) | « Aucune prise en service » | Aucun |
| Prise inaccessible (`AFF-04`) | « Prise inaccessible depuis 20:30 », « Prise inaccessible depuis hier » ou « Inaccessible depuis 3 jours » | « Réessayer » |
| Un changement va agir tout de suite (`SAI-11`) | « La prise va s'allumer » ou « La prise va s'éteindre » | Aucun |
| Allumée, comme prévu | « Prise allumée » | « Éteindre » |
| Allumée, contre la programmation (`AFF-15`) | « Prise allumée manuellement » | « Éteindre » |
| Éteinte, contre la programmation (`AFF-15`) | « Prise éteinte manuellement » | « Rallumer » |
| Éteinte, comme prévu | « Prise éteinte » | « Allumer 1 h » |

- État contraire à la programmation, sans cause connue (`EXE-06`) : « Prise allumée » ou « Prise éteinte », avec le bouton habituel. Le
  problème est dit ailleurs.
- « Inaccessible depuis 3 jours » perd le mot « Prise » : avec lui, le texte toucherait le bouton.
- Un second appui sur le même bouton, avant que l'écran l'ait retiré, ne demande rien de plus.
- « Manuellement » couvre le bouton de la prise et le contrôleur. Les distinguer multiplierait les cas.
- « Rallumer » plutôt que « Rétablir » : ce mot sert déjà à l'annulation, deux lignes plus haut.

### Le QR code

Après la v1. Le QR code s'affiche dans la feuille, à la place de ses lignes, avec « Molette vers le bas pour finir ». Il ne
s'affiche pas d'emblée, voir [design.md](design.md#saisie-des-textes-et-mise-en-service).

| Mesure | Valeur |
|---|---|
| Centre de l'anneau | y = 298 |
| Trait du haut de la feuille | y = 544, 6 d'épaisseur |
| Centre des petits anneaux | y = 592 |
| Milieu de la première ligne | y = 702, puis une ligne tous les 70 |

## Le cadran de réglage

Les gestes et la durée d'ouverture sont dans
[time_control_trials.md](time_control_trials.md#cadran-à-trois-anneaux). Son dessin reprend celui de l'anneau :

- un trait épais, avec 0 à 11 h à l'intérieur et 12 à 23 h à l'extérieur ;
- l'heure et les minutes choisies dans une case noire, de la même forme qu'une plage ;
- les minutes de 5 en 5, autour, sur un fond de petits points noirs, pour ne pas confondre 15 h et 15 minutes. Un blanc ne suffit
  pas : l'essai l'a montré. Les pistes écartées sont [plus bas](#15-h-et-15-minutes) ;
- une case choisie remplit tout son cercle. Le même blanc la sépare du trait et du fond des minutes : ses deux bords suivent les leurs ;
- pas de cercle extérieur ni de séparation entre les cases : l'anneau n'en a pas non plus ;
- au centre, le nom de la plage sur la ligne du milieu : c'est là qu'il a le plus de place entre 9 h et 3 h. « Début » s'écrit au-dessus du
  nom, « Fin » au-dessous : la place du mot dit déjà laquelle des deux on règle. L'heure ne s'y répète pas : on la lit sur les cercles ;
- un fond blanc qui cache ce qu'il y a dessous, presque jusqu'à la limite sensible.

| Mesure | Rayon |
|---|---|
| Cases de 0 à 11 h | 70 à 106. Un nom de la [largeur permise](#les-plages-autour-de-lanneau) garde ainsi au moins 3 pixels de blanc |
| Trait | 112 |
| Cases de 12 à 23 h | 118 à 158 |
| Minutes, avec leur fond de points | 162 à 214 |
| Fond blanc | 236 |
| Limite entre le matin et l'après-midi, au toucher | 112 |
| Limite entre les heures et les minutes, au toucher | 160 |
| Limite sensible | 248. À moins de 45, le centre ne règle rien |

Haut des lettres, depuis le centre : 38 au-dessus pour « Début », 8 au-dessus pour le nom, 17 au-dessous pour « Fin ». Une case choisie fait 26° de large.

Les points font 2 pixels sur 2, en quinconce, un pas de 4 entre deux rangées. Leur grille est celle de la page : une case redessinée
se raccorde donc aux voisines. Les chiffres des minutes gardent un blanc d'au moins 2 pixels.

Son comportement :

- Il s'ouvre sous le doigt, du côté de la plage réglée. L'autre moitié de l'anneau reste ainsi visible. Son centre va de
  236 à 304 en largeur. En hauteur, il va de 236 à 244 pour une plage du haut, de 700 à 724 pour une plage du bas.
- **Ouvert, lui seul change.** L'anneau, l'autre heure de la plage, le semainier et l'heure attendent sa fermeture. Il cache de toute façon
  l'autre heure, et on ne regarde que lui.
- **Au doigt :** un appui choisit le chiffre touché. Un doigt qui glisse choisit une heure s'il s'y attarde : 100 ms dans un rayon de
  8 pixels. Il peut donc traverser les autres sans les choisir. Avec 20 pixels, le doigt qui repartait de 14 h vers les minutes
  choisissait 2 h en repassant le trait. Sur le cercle des minutes, la valeur le suit, jusqu'au lever.
- **Le doigt qui l'a ouvert** n'agit qu'après s'être déplacé de 30 pixels. Près du bord, il est en effet posé sur un chiffre qu'il ne vise
  pas. Les minutes ne réagissent qu'une fois qu'il est passé sur les heures.
- **Une fois sur les minutes, le doigt ne revient plus aux heures,** jusqu'au lever. S'il s'est trompé d'heure, par exemple 2 h au lieu de
  14 h, l'utilisateur lève le doigt et recommence : le cadran se ferme vite. **Écarté :** détecter un retour vers les heures. Un doigt qui
  déborde un peu changerait l'heure sans le vouloir.
- **Au lever,** il garde la case choisie dans l'image affichée, ou dans celle en train de se dessiner (`SAI-02`). Peu importe où est le
  doigt. Un trait fini avant que le cadran n'apparaisse ne change donc rien.
- **Il se ferme seul,** plus ou moins vite selon le geste :
  - **En tapant** pour ouvrir, puis pour choisir : 6 secondes après le dernier toucher. Il faut le temps de lire et de viser.
  - **Sans lever le doigt** depuis l'ouverture jusqu'au réglage : 1 seconde après le lever. Ce geste est terminé, attendre ralentirait pour
    rien. Un appui sur le cadran avant la fermeture, pour corriger, rend les 6 secondes.
- Le doigt posé suspend ce délai. Il laisse d'abord au dernier dessin le temps d'apparaître. **Écarté :** le même délai pour les deux
  gestes. À 2 et 4 secondes, il était trop court en tapant ; à 4 et 8 secondes, trop long en glissant.
- **Toucher ailleurs** le ferme et garde la valeur. Si c'est une autre heure, elle s'ouvre aussitôt. Sinon, ce
  toucher ne fait rien d'autre : il ne choisit ni plage ni jour.
- **À minuit :** une fin réglée à 0:00 veut dire 24:00. Le cadran montre alors 0 h, et la plage 24:00.

### 15 h et 15 minutes

Ces deux nombres sont côte à côte, et l'utilisateur les confondait encore malgré un blanc de 27 pixels entre les deux cercles. Le
mainteneur a comparé quatre dessins sur le M5Paper. Le fond de points l'emporte : lisible, et sans exception aux autres signes.

**Écarté :**

- **Un cercle fin entre les heures et les minutes.** Essayé. Un trait de plus, moins net que le fond.
- **Un arc entre les deux 15 seulement.** Essayé. Léger, mais c'est une exception.
- **Les minutes en blanc sur un anneau noir.** Essayé. Impossible à confondre, et moins lourd sur l'eInk que sur un écran
  d'ordinateur, mais ce serait la seule sélection marquée en blanc.
- **Écrire « :15 » pour les minutes.** Dessiné seulement. Trop subtil.
- **Écrire « 15h » pour les heures.** Dessiné seulement. Les chiffres se touchent presque.
- **Un vrai gris.** Le mode rapide de l'écran ne connaît que le noir et le blanc.

## Le toucher

- Un appui agit dès que le doigt se pose, une seule fois. Glisser n'a d'effet que sur le cadran.
- On peut toucher jusqu'à 8 pixels autour d'une zone. Si deux zones conviennent, la plus proche gagne.

| Zone | Taille |
|---|---|
| Nom d'une plage | Un secteur de toute la largeur de la place, du bord de l'anneau à mi-chemin des heures : environ 190 × 78, ou 155 × 92 à cinq plages |
| Heure de début, heure de fin | La moitié de cette largeur chacune, 48 de haut |
| Jour de la semaine | 72 de large, de y = 834 au bas de l'écran |
| Bouton du bandeau | Toute la hauteur du bandeau, du bord droit de l'écran à 8 à gauche du cadre |
| Bouton de la feuille | Toute la hauteur de la ligne, soit 70, sur la même largeur |

## Une plage en cours

Une plage en cours se choisit et se règle comme les autres. Si le changement allume ou éteint la prise tout de suite
(`SAI-11`), le [bandeau](#un-effet-immédiat) l'annonce, puis le [centre](#la-confirmation) le confirme.

**Écarté :**

- **Refuser le changement.** Une plage vaut pour tous les jours : on ne pourrait plus préparer la semaine pendant qu'elle
  est en cours.
- **L'appliquer le lendemain.** La même plage aurait deux horaires selon le jour affiché. L'heure réglée reviendrait en
  arrière sous les yeux, et on ne pourrait ni activer ni couper la plage tout de suite.

## Les textes

La police est Inter, avec des chiffres de largeur fixe, pour qu'une heure ne bouge pas quand elle change. Seule
[l'heure actuelle](#lheure) est en DM Sans. Tout est en noir et blanc purs, sans lissage.

| Texte | Graisse et taille |
|---|---|
| Cause d'un problème et « non vérifiée » au centre, chiffres de l'anneau, jours de la semaine, heures d'une plage, nom au centre du cadran | SemiBold 22 |
| « Aujourd'hui », confirmation, effet immédiat, « Début » et « Fin » au centre du cadran | SemiBold 28 |
| Bandeau d'un problème, lignes de la feuille | Medium 22 |
| Bouton du bandeau ou de la feuille | Bold 22 |
| Nom d'une plage | Medium 26, ou 24 à cinq plages |
| Nom d'une plage choisie | Bold, même taille |
| Jour affiché | Bold 40 |
| Heure actuelle | DM Sans 74, du maigre au gras |

## Autres mesures

| Élément | Mesure |
|---|---|
| Marges | 24, mais 20 dans le bandeau et la feuille : avec 24, « Prise inaccessible depuis 20:30 » finirait à 5 du bouton |
| Icône du bandeau | disque de rayon 20, à 14 du texte |
| Haut des majuscules | jour 24 |
| Cadre d'un bouton | trait de 4, coins arrondis de 10, 54 de haut. 122 de large pour « Annuler » et « Rétablir », 148 pour les autres |
| Batterie | 30 × 16, plus 3 pour la borne, en haut à y = 24 |
| Souligné de points | carrés de 3 tous les 7, à 17 du milieu de l'heure |
| Trait sous le jour affiché | 5 d'épaisseur, de la largeur du texte, 10 sous les lettres |
| Petits anneaux | centre à y = 864, le premier à x = 54, puis tous les 72 |
| Dans un petit anneau | trait au rayon 20, matin de 9 à 18, après-midi de 20 à 26 |

## Pistes écartées

Dessinées ou essayées les 2026-12-29 et 2026-12-30.

| Piste | Pourquoi |
|---|---|
| Une barre de 24 heures par plage | Bon détail : on lit bien chaque plage. Mais on compare mal les plages entre elles |
| Une seule barre de 24 heures | L'inverse : on voit bien le rapport entre les plages, mais une plage de 45 minutes devient illisible |
| La même, avec les heures centrées sous chaque plage | Très lisible avec des plages longues. Avec des plages courtes et proches, les textes se gênent |
| Une barre de 4 h à 16 h | On perd le repère de 0 et 24 h, et l'échelle change dès qu'une plage en sort |
| Une barre pliée en trois lignes de 8 heures | Presque trois fois plus grande, mais une plage qui passe 8:00 ou 16:00 est coupée |
| Aujourd'hui en petit au-dessus de demain | Très clair. Remplacé par le semainier, qui montre aussi les autres jours |
| Tout encadrer de la même façon | Demain se perd dans l'écran, et les noms se répètent à chaque ligne |
| Le temps à la verticale, comme un agenda | Convient à une journée remplie, pas à quelques plages proches |
| Un tableau de ronds, un jour par ligne | On ne voit pas où toucher |
| Le résultat en grand, les plages en boutons | On ne voit pas les heures qu'on choisit, gênant si un nom laisse un doute |
| Un anneau de 24 heures | Se confond avec une horloge de 12 heures |
| Choisir en touchant l'anneau | Chaque nom doit se placer près de sa plage, et les noms se gênent dès que les heures changent |
| Rayer les plages non choisies | Lisible, et bien adapté à l'eInk : le mainteneur l'aimait. Mais un jour vide montre quatre noms rayés, et une autre personne consultée préfère entourer |
| Une liste des plages, une ligne chacune, sous l'anneau | Prenait un tiers de l'écran pour quatre plages, sans blanc, et dans un autre style que l'anneau |
| Entourer le nom d'un trait qui semble fait à la main | Un style de plus, alors que l'anneau est géométrique. Retiré aussi du semainier |
| Des noms en pastilles | Trop lourd et serré, même en suivant les chips de MMD. Un nom souligné est nettement plus élégant |
| Des noms droits, en grille, soulignés s'ils sont choisis | Très bon dessin, resté longtemps en balance. Mais il ne suit pas la logique du cercle |
| Des noms sur des arcs, avec un trait épais | L'épaisseur du trait rend l'écran lourd |
| Tous les noms sur des arcs, au-dessous de l'anneau | Si seules les plages du bas sont choisies, leur trait semble souligner celles du dessus. Le trait sous le nom corrige ce défaut, mais serre toutes les plages d'un seul côté |
| Les heures toujours visibles | Huit heures à lire pour quatre plages, dont celles qu'on n'a pas choisies |
| Répéter l'heure réglée dans l'anneau | On la voit sans la remarquer : on regarde le cadran, qui la montre déjà |
| La même épaisseur dedans et dehors | Une heure de l'après-midi paraît plus importante |
| Une couche de plus par chevauchement | Vers l'intérieur, elle finit sur le chat |
| À midi, deux morceaux séparés, ou reliés par un pointillé | La traversée du trait montre mieux que la plage est la même |
| Un bandeau noir | Plus net, mais MMD déconseille les grandes zones noires, et le blanc suffit |
| Un bandeau aligné sur les lignes de l'écran | Se confond avec le dernier jour |
| Un message à côté du chat | Personne ne le voit : pendant la saisie, on regarde ailleurs |
| Un chat qui dort ou qui chauffe selon l'état de la prise | L'anneau et le semainier le montrent déjà. Quand l'écran affiche un autre jour, on croit que c'est ce jour-là qui chauffe |
| Le nom « chaudavant » sous le chat « Problème », et la cause en haut à droite | Le nom n'apprend rien à ce moment-là, et la cause est loin du chat qui l'annonce |
| La même action au même endroit pour tous les problèmes, dans l'anneau | Les trois situations n'ont pas la même gravité. Le centre est plein : avec une plage de 4:00 à 8:00, l'action touche le 6 |
| Un disque noir au centre quand la prise est allumée au bouton | Se voit de loin, mais lourd. Un toucher distrait sur l'heure éteindrait la prise |
| L'action au bout d'un trait qui part d'aujourd'hui, dans le semainier | Dit bien « maintenant », mais touche les heures des plages du bas. Le bandeau est dans la même zone, avec des règles déjà connues |
| Un bouton « Ignorer » à côté de l'action | On risque de toucher le mauvais. Toucher ailleurs suffit |
| Un message ignoré rangé en haut à droite, qui rouvre le bandeau | On passe du bas au haut de l'écran. Le rouvrir à chaque réveil suffit |
| Une action soulignée d'un trait dans le bandeau | Le bouton de MMD est plus soigné, et le trait marque déjà un état dans le semainier |
| Une jauge pendant la temporisation | Peu lisible, et mal placée. Les trois points sur la prise la remplacent |
| Dans le bandeau, « Enregistré dans 10 s » avec « Annuler » | Cacherait le semainier après chaque choix, alors qu'un deuxième appui annule |
| « À envoyer », « Prise à jour » | « Envoyer » n'est pas clair pour l'utilisateur |
| Confirmer l'envoi par un V simple | Ressemble aux aiguilles d'une horloge |
| Une coche écrite sur la prise, à la plume ou au stylo | Le trait à la main marque un choix de l'utilisateur. Le disque coché confirme déjà dans le bandeau |
| Une disquette, ou une flèche vers un bac | Ressemblent à un bouton « Enregistrer » ou « Télécharger », alors qu'il n'y a rien à enregistrer (`SAI-03`) |
| Une barre d'état en haut, avec l'heure, l'état de la prise et la batterie en % | Trop serrée contre l'anneau, qui se lisait moins bien. Presque tout le temps, elle disait que tout va bien |
| La date sous le jour affiché | Elle prenait le blanc de l'anneau. Le jour de la semaine suffit |
| Les chiffres de 3 en 3 des deux côtés du trait | Huit chiffres chargent l'anneau, et le 12 et le 18 prennent la place des noms |
| Les chiffres 12 et 18 à l'extérieur, 3 et 9 à l'intérieur | Le 12 et le 18 prennent la place des noms, et le 3 et le 9 s'approchent du logo |
| L'heure par un point ou une flèche sur l'anneau | Il faut réfléchir pour comprendre, alors qu'on ne les voit que quelques instants |
| L'heure par une petite aiguille sur l'anneau | Comprise tout de suite, mais elle semble couper en deux la plage où elle tombe |
| L'heure par deux aiguilles, autour du logo ou à sa place | Autour du logo, il ne reste que deux traits. À sa place, on ne distingue pas 9:45 de 21:45 |
| L'heure en Inter gras, ou précédée de « il est » | Se confond avec l'heure d'un réglage, ou ajoute un texte |
| Un nuage coché, ou des flèches en cercle | Il n'y a pas de nuage. Les flèches feraient une deuxième horloge dans l'anneau |
| Un bandeau qui confirme chaque réglage d'une heure, avec « Annuler » | Essayé sur le M5Paper, très énervant. On voit déjà l'heure changer, et la feuille permet d'annuler |
| Un bandeau pour une prise allumée ou éteinte à la main | La feuille réunit déjà tout ce qui commande la prise |
| Une feuille qui couvre le bas sans déplacer le reste | Elle cache le semainier, donc les autres jours |
| Une liste des dernières actions, où toucher celle jusqu'à laquelle revenir | Montre tout d'un coup, mais plus chargée, et ressemble à un menu |
| « Prise déréglée », pour un état inexpliqué | Le texte accuse la prise, alors que l'erreur peut venir du contrôleur |
| Un bouton « Réglages » dans la feuille | Les opérations rares demandent de la saisie : le QR code le remplace |

## À régler

- **Le début d'un envoi.** « Synchronisation » l'annonce maintenant au centre. Voir ce qu'il reste à étudier dans
  [#27](https://github.com/psol/chaudavant/issues/27).
- **« Synchronisation nécessaire ».** Ce texte n'a pas encore été essayé sur l'écran.
- **Réglages perdus.** Le texte de ce problème bloquant reste à écrire. En v1, il renvoie aussi à la console.
- **Aucune prise mise en service.** Le texte du bandeau reste à écrire. En v1, il renvoie à la console. La feuille dit « Aucune prise en service ».
- **Un essai qui échoue encore.** Le même message revient, sans rien de nouveau. Dans la feuille, « Synchronisation… » et le bouton qui
  disparaît suffisent à montrer que l'appui a compté. À vérifier aussi pour le bandeau.
- **La place des noms :** vérifier avec d'autres personnes que personne n'y cherche une heure, puisque les noms
  entourent une horloge.
