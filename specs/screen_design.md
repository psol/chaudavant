# Dessin de l'écran

Le langage visuel du contrôleur et le comportement exact de l'affichage. Ce fichier dit comment
l'écran remplit les besoins de [ux.md](ux.md). Les mesures sont en pixels, pour le M5Paper en portrait,
540 × 960.

Le firmware temporaire [`trials/screen_layouts`](../trials/screen_layouts/) montre ce dessin. Chaque
règle vient d'un essai ou d'une discussion : on peut la changer, avec une meilleure raison.

![L'écran au repos, puis réveillé, le réglage d'une heure et le message qui le confirme](images/screen.png)

## Principes

- **Du papier et de l'encre.** On entoure, on souligne, on remplit. Ni gris, ni ombre, ni couleur, ni
  animation : l'écran eInk les rend mal, et ces signes s'en passent.
- **Un seul thème, le cercle.** L'anneau, les petits anneaux du semainier et le cadran de réglage
  suivent la même logique : le matin à l'intérieur, l'après-midi à l'extérieur. On ne l'apprend qu'une fois.
- **Le cercle montre, la liste choisit.** Toucher l'anneau n'a aucun effet.
- **La vue d'ensemble et le détail.** L'anneau montre le rapport entre les plages, la liste donne leur nom
  et leurs heures.
- **Un signe suffit.** Le nom entouré et en gras, c'était trop. Les heures d'une plage choisie restent en
  gras : c'est elles qu'on cherche.
- **En portrait seulement.** L'écran ne tourne pas. Ce sens va bien avec la forme du boîtier.
- **Beaucoup de blanc,** surtout autour du logo.

## Les signes

| Signe | Où | Sens |
|---|---|---|
| Nom entouré, d'un trait qui semble fait à la main | Liste | Plage choisie pour le jour affiché |
| Heures en gras | Liste | Les heures d'une plage choisie. Le nom, déjà entouré, reste maigre |
| Souligné de points | Liste | Une heure qui se règle au toucher |
| Souligné d'un trait | Semainier | Le jour affiché |
| Souligné d'un trait | Bandeau | Une action, comme « Annuler » |
| Forme pleine | Anneau | Plage choisie |
| Forme vide, au bord noir | Anneau | Plage non choisie |
| Case noire, chiffres blancs | Cadran, liste | La valeur en cours de réglage |
| Trait épais sur toute la largeur | Bas de l'écran | Début du bandeau de message |

## Les zones

De haut en bas (`AFF-02`) :

1. **Le jour affiché :** « Demain » ou « Jeudi », en grand, à gauche. « Aujourd'hui » s'écrit plus petit, sinon il
   frôlerait le 12 de l'anneau quand une plage passe midi. Le jour affiché au départ suit `AFF-11`.
   Une petite batterie, plus ou moins pleine, est à droite.
2. **L'anneau,** avec l'heure ou le logo au centre.
3. **La liste des plages.**
4. **Le semainier :** sept petits anneaux, d'aujourd'hui aux six jours suivants.

Un message temporaire recouvre le bas du semainier.

### En haut à droite

À côté de la batterie, il n'y a rien quand tout va bien. Seul l'inhabituel s'écrit, sur deux lignes :

| Situation | Texte | Logo |
|---|---|---|
| La prise ne répond pas (`AFF-04`) | « Prise injoignable », « depuis 20:30 » | Variante « Problème » |
| L'heure n'est pas vérifiée depuis 24 heures (`AFF-04`) | « Heure non vérifiée », « depuis hier » | Variante « Problème » |
| Le bouton de la prise contredit la programmation (`HYP-07`) | « Allumée au bouton » ou « Éteinte au bouton » | Inchangé |

- La place des textes du bouton est provisoire : le bandeau de message conviendrait peut-être mieux. À étudier
  dans [#27](https://github.com/psol/chaudavant/issues/27).
- S'il y a deux problèmes, celui de la prise passe d'abord.
- La deuxième ligne reste courte. « Depuis hier, 20:30 » toucherait le 12 quand une plage passe midi.

### Le blanc autour de l'anneau

Au moins 40 pixels, soit environ 4 mm, entre une plage et un texte voisin. C'est à peu près le double du plus grand
blanc à l'intérieur de l'anneau : il se lit ainsi comme un seul objet. C'est une règle de composition, pas une
mesure de lisibilité. Deux exceptions :

- le texte d'un problème, qui est rare et doit se remarquer ;
- les côtés : quand une plage écarte le 15 ou le 21, il ne reste que 5 pixels jusqu'au bord de l'écran.

## L'anneau

### Lire l'heure

- Un tour fait 12 heures, comme une horloge : 0 h et 12 h en haut. Un tour de 24 heures déroute.
- Un seul cercle est dessiné. De 0 à 12 h, les plages sont à l'intérieur ; de 12 à 24 h, à l'extérieur.
  8:00 et 20:00 sont donc au même angle, de part et d'autre du trait. L'essai montre qu'on ne les confond pas.
- En bas du cercle, le temps va de droite à gauche, comme sur une horloge.
- Les chiffres vont de 3 en 3, des deux côtés du trait. Un petit trait marque les autres heures.
- Quand une plage, choisie ou non, passe à moins de 25 minutes d'une heure, le chiffre s'écarte au-delà de
  l'épaisseur des plages et le petit trait disparaît. Chaque côté du trait se règle seul. Une plage qui finit à
  24:00 écarte le 12, qui est au même endroit.
- L'anneau ne marque ni l'heure actuelle, écrite au centre, ni la plage en cours.
- L'anneau ne porte pas le nom des plages. Un nom long n'y tiendrait pas, et sa place dépendrait des heures.

### Même surface dedans et dehors

Pour une plage seule, une heure occupe la même surface à l'intérieur et à l'extérieur. À épaisseur égale, une
plage de l'après-midi paraîtrait plus importante, car le tour est plus long dehors. Elle est donc plus fine.

Avec `R` le rayon du milieu du trait, `g` la distance de là aux plages, et `r` le rayon intérieur des
plages du matin, le rayon extérieur des plages de l'après-midi est :

`√((R + g)² + (R − g)² − r²)`

| Mesure | Valeur |
|---|---|
| Centre | x = 270, y = 318 |
| Rayon du trait `R` | 198 |
| Épaisseur du trait | 5 |
| Du milieu du trait à une plage `g` | 6, soit 3 à 4 de blanc visible |
| Plages du matin | du rayon 152 au rayon 192, soit 40 d'épaisseur |
| Plages de l'après-midi | du rayon 204 au rayon 235, soit 31 d'épaisseur |
| Bord d'une plage non choisie | 3, ou 2 si la plage a moins de 10 d'épaisseur |
| Chiffres | à 18 du trait, ou à 18 au-delà des plages |
| Petits traits des heures | 10 de long, 3 de large |

Une plage de 45 minutes fait ainsi environ 67 pixels de long le matin et 86 l'après-midi, contre 17 sur
une barre de 24 heures qui prend toute la largeur.

### Plages qui se chevauchent

- **Elles se partagent l'épaisseur,** avec 4 pixels de blanc entre elles. L'ensemble ne dépasse jamais
  la place d'une seule plage : ni le chat ni le bord de l'écran ne sont touchés.
- **L'ordre :** par heure de début, puis par heure de fin, donc la plus courte d'abord. Aux mêmes heures, la
  plage créée en premier passe devant. C'est aussi l'ordre de la liste.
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

Le passage a 10 minutes de large, 5 de chaque côté de midi, même si la plage finit à 12:02.

À minuit, il n'y a rien à traverser : une plage tient dans une journée (`PLG-01`).

## Le centre de l'anneau

Au repos, le centre montre normalement le [logo principal](../assets/logo/guidelines.md), sans modification :
c'est la marque du produit. Contrôleur réveillé, l'heure le remplace. Une variante ne le remplace que pour une
information que l'anneau, le semainier et la liste ne montrent pas.

| Situation, de la plus prioritaire à la moins prioritaire | Au centre |
|---|---|
| Une heure est en cours de réglage | Le nom de la plage, « commence à » ou « finit à », et l'heure en très grand |
| Problème : la prise est injoignable ou ne contient pas ce qui est attendu, ou l'heure n'est pas vérifiée (`AFF-04`) | Variante « Problème ». Le texte [en haut à droite](#en-haut-à-droite) dit la cause |
| La communication vient d'être confirmée (`AFF-12`) | La prise cochée, avec « Prise à jour » ou « La prise répond » |
| Contrôleur réveillé | L'heure |
| Contrôleur au repos, prise allumée ou non | Logo principal |

Après la v1, le préchauffage aura sa variante : la prise s'allume alors avant l'heure que montre l'anneau.

### L'heure

- Elle s'affiche quel que soit le jour affiché, et disparaît en veille profonde ou contrôleur éteint (`AFF-05`).
  Le chat endormi revient alors : il dort quand le contrôleur dort.
- Un réveil périodique ne la fait pas réapparaître : personne ne regarde, et elle serait vite fausse.
- Elle ne se touche pas.
- Elle suit le style du nom dans le logo : la police DM Sans, de plus en plus grasse d'un caractère à l'autre. On ne
  la confond donc pas avec l'heure d'un réglage, en Inter, toute en gras et précédée du nom de la plage.
- Elle a un zéro devant, comme « 07:30 », contrairement aux heures de la liste. Sans lui, il manquerait une
  étape dans la progression.
- Les traits verticaux font environ 4, 6, 7, 9 et 13 pixels. Le pas grandit vers la fin : avec 10 puis 11 pixels, les
  deux derniers chiffres paraissaient identiques. Ce sont les graisses 250, 350, 480, 600 et 1000, au corps 74.

### La confirmation

![La prise vient de recevoir une programmation, la prise répond, la prise est injoignable](images/confirmation.png)

- Une prise de courant, avec une coche dans un disque noir sur son coin. C'est le signe du
  bandeau : la prise est là et la communication passe. Elle répond au chat assis, dont la prise est débranchée.
- Le trait de la prise a l'épaisseur de celui du chat. Le dessin de référence est
  [plug-ok.svg](images/plug-ok.svg).
- « Prise à jour » s'écrit dessous si la prise a reçu une programmation, « La prise répond » si elle a seulement
  été relue. Le texte est en SemiBold 28, avec le haut des majuscules à y = 392.
- Elle reste 10 secondes, puis l'heure revient. Un nouveau choix ou le réglage d'une heure l'enlève tout de
  suite.
- On peut la manquer sans conséquence : si l'envoi échoue, un problème s'affiche et reste.

### Le logo

- Il mesure 200 × 166, et se trouve 12 pixels sous le centre. Le nom, plus léger, supporte mieux d'être près
  du bord que le chat.
- Il reste au moins 15 pixels de blanc entre le logo et une plage, quelles que soient les heures.

| Taille et place essayées | Constat |
|---|---|
| 192 de large, centré | Un peu petit |
| 232, centré | Lisible à bout de bras dans les trois états essayés, mais paraît cogner le cercle |
| 216, 12 sous le centre | Mieux placé, mais touche presque |
| 216, 24 sous le centre | Le nom touche une plage vers 7:30, vu sur un dessin |
| 200, 12 sous le centre | **Retenu** |

## La liste des plages

- Les plages sont dans l'ordre du temps (`AFF-09`), avec les mêmes égalités que dans l'anneau : la plus courte
  d'abord, puis la plus ancienne.
- Pendant un réglage, l'ordre ne change pas : la ligne ne bouge pas sous le doigt. La plage prend sa
  nouvelle place à la fin.
- Toucher le nom choisit la plage pour le jour affiché, ou l'enlève. Toucher une heure la règle,
  que la plage soit choisie ou non.
- Le début et la fin sont toujours visibles, sous la forme « 7:00 à 7:45 ».
- Les heures s'écrivent sans zéro devant : 7:00. La fin de la journée s'écrit 24:00.

## Le semainier

- Un petit anneau par jour, avec la même logique que le grand, sans chiffres. Il ne montre que les plages
  choisies, réunies si elles se chevauchent ou se suivent. Le jour s'écrit en trois lettres dessous.
- Il sert à voir qu'un jour diffère d'un autre, pas à lire une heure.
- Toucher un jour l'affiche en grand. Il est alors souligné.
- Aujourd'hui se trouve à gauche, avec les autres jours, et se modifie comme eux (`SAI-09`).

## Le bandeau de message

Il remplit `AFF-08`, sur le modèle du
[snackbar](https://zeroheight.com/956ff055a/p/238872-snackbar) de MMD.

- Il est blanc, avec un trait de 6 pixels au-dessus et 96 pixels de haut en tout. Il recouvre les noms des
  jours et coupe les petits anneaux : on voit ainsi qu'il est posé sur l'écran. Aligné sur une ligne,
  il se confondrait avec un jour.
- De gauche à droite : une icône dans un disque noir, une seule ligne de texte, une seule action.
- L'icône est une coche pour une confirmation, un point d'exclamation pour un refus.
- Après un réglage, il donne le résultat, « Tigre : 7:00 à 7:45 », et propose « Annuler ».
- Si le réglage a déplacé l'autre heure (`SAI-07`), il le dit à la place : « Fin déplacée à 16:00 » ou « Début
  déplacé à 5:00 ». Il n'y a pas la place pour les deux. L'utilisateur sait quelle plage il règle, et la liste
  montre ses deux heures.
- Si l'heure n'a pas changé, il n'y a pas de message.
- « Annuler » défait ce réglage, y compris l'heure qui a bougé avec, puis le bandeau disparaît.
- Il disparaît après 5 secondes, ou au toucher suivant. Ce toucher garde son effet normal, sauf sur le bandeau
  lui-même : il ne touche jamais le jour caché dessous.
- Choisir une plage n'affiche pas de message : l'effet se voit, et un deuxième appui l'annule.
- Il n'annonce jamais un événement du système. Un problème s'affiche en haut à droite et par le chat
  (`AFF-04`).

## Le cadran de réglage

Les gestes et la durée d'ouverture sont dans
[time_control_trials.md](time_control_trials.md#cadran-à-trois-anneaux). Son dessin reprend celui de l'anneau :

- un trait épais, avec 0 à 11 h à l'intérieur et 12 à 23 h à l'extérieur ;
- l'heure et les minutes choisies dans une case noire, de la même forme qu'une plage ;
- les minutes de 5 en 5, plus loin, séparées des heures par un blanc. Ce blanc semble aider à ne pas confondre
  15 h et 15 minutes ;
- pas de cercle extérieur ni de séparation entre les cases : l'anneau n'en a pas non plus ;
- un fond blanc qui cache ce qu'il y a dessous, presque jusqu'à la limite sensible.

| Mesure | Rayon |
|---|---|
| Cases de 0 à 11 h | 64 à 106 |
| Trait | 112 |
| Cases de 12 à 23 h | 118 à 154 |
| Minutes | 181 à 217 |
| Fond blanc | 236 |
| Limite entre le matin et l'après-midi, au toucher | 112 |
| Limite entre les heures et les minutes, au toucher | 170 |
| Limite sensible | 248. À moins de 45, le centre ne règle rien |

Son comportement :

- Il s'ouvre sous le doigt, mais reste assez bas pour laisser voir l'heure au centre de l'anneau : son centre
  va de 236 à 304 en largeur, et de 598 à 724 en hauteur.
- **Tout suit en direct :** l'anneau, l'autre heure de la plage et le semainier. Seul l'ordre de la liste attend.
- **Il se ferme** 2 secondes après le dernier toucher. Le doigt posé suspend ce délai, et chaque toucher sur le
  cadran le relance. Le délai laisse d'abord au dernier dessin le temps d'apparaître.
- **Toucher ailleurs** le ferme et garde la valeur. Si c'est une autre heure, elle s'ouvre aussitôt. Sinon, ce
  toucher ne fait rien d'autre : il ne choisit ni plage ni jour.
- **À minuit :** une fin réglée à 0:00 veut dire 24:00. Le cadran montre alors 0 h, la liste et le centre de
  l'anneau 24:00.
- **Une minute hors du pas de 5,** comme 7:03, ne change pas si l'on ne règle que l'heure. Le cadran noircit le
  multiple de 5 qui précède.

## Le toucher

- Un appui agit dès que le doigt se pose, une seule fois. Glisser n'a d'effet que sur le cadran.
- On peut toucher jusqu'à 8 pixels autour d'une zone. Si deux zones conviennent, la plus proche gagne.

| Zone | Taille |
|---|---|
| Nom d'une plage | 280 × 60 : toute la partie gauche de la ligne, blanc compris |
| Heure de début, heure de fin | 112 × 60 chacune |
| Jour de la semaine | 72 de large, de y = 822 au bas de l'écran |
| « Annuler » | Toute la hauteur du bandeau, à partir de 20 à gauche du mot |

## L'envoi à la prise

**Suggestion, non validée, à retravailler.** Le firmware d'essai simule l'envoi, sans contacter la
prise. L'analyse est prévue dans [#22](https://github.com/psol/chaudavant/issues/22), et la temporisation
(`SAI-03`) dans [#19](https://github.com/psol/chaudavant/issues/19).

- Tout nouveau choix pendant l'attente la fait repartir du début, une annulation aussi.
- Rien ne part pendant qu'un cadran est ouvert.
- Un choix qui ne change pas la journée contenue dans la prise, comme un choix pour un jour lointain, n'envoie
  rien. Le contrôleur relit quand même la prise, pour confirmer que la communication est bonne (`AFF-12`).
- Prise injoignable, le chat « Problème » s'affiche (`AFF-04`). On peut continuer à choisir. L'envoi reprend quand elle répond.

## Une plage en cours

**Suggestion, non validée, à retravailler.** L'analyse est prévue dans
[#22](https://github.com/psol/chaudavant/issues/22). Ces règles supposent que `HYP-09` est retenue.

- Une plage est en cours si elle est déjà dans la prise et choisie aujourd'hui, du début compris à la fin non
  comprise.
- On ne peut ni l'enlever aujourd'hui, ni changer ses heures, même en affichant un autre jour : elles valent
  pour tous les jours. On peut l'enlever d'un autre jour.
- Ses heures gardent leur souligné. Le refus s'explique au toucher : « Tigre est en cours jusqu'à 7:45. »

## Les textes

La police est Inter, avec des chiffres de largeur fixe, pour qu'une heure ne bouge pas quand elle change. Seule
[l'heure actuelle](#lheure) est en DM Sans. Tout est en noir et blanc purs, sans lissage.

| Texte | Graisse et taille |
|---|---|
| Texte en haut à droite, chiffres de l'anneau, jours de la semaine, « à », refus | SemiBold 22 |
| « Aujourd'hui », confirmation, « Annuler », nom au centre | SemiBold 28 |
| Liste | Medium 32 |
| Heures d'une plage choisie | Bold 32 |
| Jour affiché | Bold 40 |
| Heure au centre pendant un réglage | Bold 72 |
| Heure actuelle | DM Sans 74, du maigre au gras |

Un refus est plus petit qu'une confirmation,
car sa phrase est plus longue.

## Autres mesures

| Élément | Mesure |
|---|---|
| Marges | 24 |
| Haut des majuscules | jour 24 ; en haut à droite 24, puis 50 |
| Batterie | 30 × 16, plus 3 pour la borne, en haut à y = 24 |
| Liste | à partir de y = 580, une ligne tous les 60 |
| Nom entouré | 50 de haut, 14 de blanc de chaque côté, trait d'environ 4 |
| Souligné de points | carrés de 3 tous les 7, 9 sous les chiffres |
| Petits anneaux | centre à y = 852, le premier à x = 54, puis tous les 72 |
| Dans un petit anneau | trait au rayon 20, matin de 9 à 18, après-midi de 20 à 26 |

## Le rafraîchissement

- Un changement s'affiche en mode rapide (A2), seulement là où l'image change.
- Après 0,6 seconde sans toucher, les zones changées sont redessinées proprement (GC16). Rien n'est nettoyé tant
  que le cadran est ouvert.

## Pistes écartées

Dessinées ou essayées le 2026-12-29.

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
| Choisir en touchant l'anneau | Les noms doivent se placer autour et se gênent dès que les heures changent |
| Rayer les plages non choisies | Lisible, et bien adapté à l'eInk : le mainteneur l'aimait. Mais un jour vide montre quatre noms rayés, et une autre personne consultée préfère entourer. Reste dans les réglages du firmware d'essai |
| Entourer et mettre le nom en gras | Deux signes pour la même chose |
| La même épaisseur dedans et dehors | Une heure de l'après-midi paraît plus importante |
| Une couche de plus par chevauchement | Vers l'intérieur, elle finit sur le chat |
| À midi, deux morceaux séparés, ou reliés par un pointillé | La traversée du trait montre mieux que la plage est la même |
| Un bandeau noir | Plus net, mais MMD déconseille les grandes zones noires, et le blanc suffit |
| Un bandeau aligné sur les lignes de l'écran | Se confond avec le dernier jour |
| Un message à côté du chat | Personne ne le voit : pendant la saisie, on regarde ailleurs |
| Un chat qui dort ou qui chauffe selon l'état de la prise | L'anneau et le semainier le montrent déjà. Quand l'écran affiche un autre jour, on croit que c'est ce jour-là qui chauffe |
| Une jauge pendant la temporisation | Peu lisible. Le symbole de confirmation annonce la fin |
| Confirmer l'envoi par un V simple | Ressemble aux aiguilles d'une horloge |
| Une coche écrite sur la prise, à la plume ou au stylo | Le trait à la main marque un choix de l'utilisateur. Le disque coché confirme déjà dans le bandeau |
| Une disquette, ou une flèche vers un bac | Ressemblent à un bouton « Enregistrer » ou « Télécharger », alors qu'il n'y a rien à enregistrer (`SAI-03`) |
| Une barre d'état en haut, avec l'heure, l'état de la prise et la batterie en % | Trop serrée contre l'anneau, qui se lisait moins bien. Presque tout le temps, elle disait que tout va bien |
| La date sous le jour affiché | Elle prenait le blanc de l'anneau. Le jour de la semaine suffit |
| L'heure par un point ou une flèche sur l'anneau | Il faut réfléchir pour comprendre, alors qu'on ne les voit que quelques instants |
| L'heure par une petite aiguille sur l'anneau | Comprise tout de suite, mais elle semble couper en deux la plage où elle tombe |
| L'heure par deux aiguilles, autour du logo ou à sa place | Autour du logo, il ne reste que deux traits. À sa place, on ne distingue pas 9:45 de 21:45 |
| L'heure en Inter gras, ou précédée de « il est » | Se confond avec l'heure d'un réglage, ou ajoute un texte |
| Un nuage coché, ou des flèches en cercle | Il n'y a pas de nuage. Les flèches feraient une deuxième horloge dans l'anneau |

## À régler

- **Traces de l'image précédente.** L'écran ne redessine que ce qui change. Il faudra un dessin complet de
  temps en temps. C'est un sujet à part, pas une question de dessin.
- **La durée de la temporisation.** L'essai prend 10 secondes, sans que ce soit décidé.
- **Les messages de la prise.** Le bandeau pourrait annoncer le début d'un envoi, et dire que la prise a été allumée
  ou éteinte au bouton. À étudier dans [#27](https://github.com/psol/chaudavant/issues/27).
- **Annuler plusieurs actions** (`SAI-04`). Le bandeau n'annule que le dernier réglage d'une heure. Prévu dans
  [#19](https://github.com/psol/chaudavant/issues/19).
- **Une plage qui touche minuit et une autre qui passe midi :** le passage de midi recouvre les 5 premières
  minutes de la journée et les 5 dernières.
- **Un nom long :** au-delà d'environ 240 pixels, il touche l'heure de début.
- **Plus de quatre plages :** la place de la liste n'est pas prévue.
