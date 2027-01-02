# Besoins d'utilisabilité

Ce que l'utilisateur voit et manipule. Ces besoins changent souvent, au fil des essais.

## But du projet

Les prises programmables existent déjà, mais leur UX n'est pas adaptée aux horaires
flexibles. Résoudre ce problème d'UX est tout le projet. Le besoin fonctionnel est trivial :
la prise s'allume et s'éteint à des heures choisies.

### Modèle mental de l'utilisateur

L'utilisateur a des horaires qui changent d'un jour à l'autre. La veille, il connaît une
information simple : son horaire du lendemain. Il veut la transmettre à la prise avec le moins
d'effort possible.
La tâche compte pour son confort, mais ce n'est pas sa priorité du moment.

De temps en temps, il prend le temps de définir, modifier ou renommer ses plages.

### L'écran eInk

Un écran eInk se lit comme du papier, mais il est lent et ne sait pas animer. Un contrôle conçu pour un
téléphone y fonctionne souvent mal. L'introduction de l'article
[« A Dedicated E-Paper Design System for Mobile Phones »](https://dl.acm.org/doi/10.1145/3772318.3791459)
explique très bien ce problème. L'article décrit Mudita Mindful Design (MMD), dont ces besoins s'inspirent.

## Format

Un besoin suit le format de [requirements.md](requirements.md). Une hypothèse s'écrit ainsi :

```markdown
### HYP-01 Titre court

Ce que l'on suppose.

**Essai :** ce qu'on fera essayer.

**Critère de satisfaction :** ce qui la confirme ou l'écarte.

**Comportements liés :** ce que fait le produit dans les cas limites si elle est confirmée.
```

Une hypothèse levée passe dans [retired.md](retired.md) avec sa conclusion.

## Thèmes

| Thème | Sujet |
|---|---|
| `AFF` | Affichage |
| `SAI` | Saisie |
| `REP` | Repères de conception |
| `HYP` | Hypothèses |

## Affichage

### AFF-01 Tableau de bord sans menu

L'écran montre un état, pas un menu. Toute l'information est sur un seul écran et se modifie
là où elle s'affiche.

**Justification :** on regarde l'écran pour vérifier, sans rien toucher. On ne touche que pour
corriger.

**Critère de satisfaction :** choisir une plage, la modifier et vérifier la programmation se
font sans changer d'écran, sans menu et sans page suivante.

**Vérification :** hôte, par un [parcours](testing.md#les-parcours) qui fait ces trois actions.

**Note :** les modes techniques et rares font exception, comme la mise en service. La feuille (`AFF-16`) réunit les fonctions
moins courantes. Elle s'ouvre sur l'écran, sans le remplacer.

### AFF-02 Zones de l'écran

L'écran se lit de haut en bas, par zones : le jour affiché, l'anneau entouré des plages, avec l'heure ou le
logo en son centre, puis le semainier.

**Justification :** toute l'information utile se voit d'un coup d'œil. L'horaire est parfois connu plusieurs
jours à l'avance.

**Critère de satisfaction :** sans rien toucher, l'utilisateur trouve :

1. le jour affiché (`AFF-11`) ;
2. dans l'anneau (`AFF-10`) et autour de lui, les plages choisies pour ce jour et leurs heures ;
3. dans le semainier, les plages choisies aujourd'hui et les six jours suivants. Un appui sur un jour suffit
   pour l'afficher en grand ;
4. la charge de la batterie et, contrôleur réveillé, l'heure ;
5. un problème, s'il y en a un (`AFF-04`).

**Vérification :** hôte pour la présence de chaque information, avec les
[écrans de référence](testing.md#les-écrans-de-référence). Humain, une fois, pour dire si on la trouve.

**Notes :**

- Un jour sans plage choisie, la prise ne s'allume pas.
- L'heure sert seulement à voir que le contrôleur est à peu près à l'heure. La maison a d'autres horloges.
- L'écran ne parle de la communication avec la prise que pendant un échange et juste après (`AFF-17`), ou s'il y a un problème.
- La date n'est pas affichée. On choisit un jour de la semaine, que montrent le jour affiché et le semainier.
- Le logo s'affiche normalement sans modification. Une variante, ou un autre dessin, ne le remplace que pour une
  information que le reste de l'écran ne montre pas, comme un problème (`AFF-04`).
- L'anneau et son centre montrent, ils ne se touchent pas. Une action se trouve ailleurs, sur les plages, dans une
  alerte (`AFF-14`) ou dans la feuille (`AFF-16`).
- La place de chaque zone est dans [screen_design.md](screen_design.md#les-zones).

**À faire :** ce besoin contient une solution, comme l'anneau et le semainier. À clarifier quand il sera mieux compris.

### AFF-03 Écran conforme à la prise

L'écran montre ce que fait la prise. Toute différence avec la programmation affichée est corrigée ou signalée.

**Justification :** la prise n'a pas d'écran, et c'est son comportement qui compte. L'utilisateur doit pouvoir se fier à ce qu'il
lit, même contrôleur en panne (`EXE-03`).

**Critère de satisfaction :** après chaque synchronisation (`EXE-08`), l'écran est dans un de ces cas :

1. **La prise est conforme :** l'écran montre la programmation qu'elle contient, sans rien ajouter.
2. **Le contrôleur corrige la prise :** l'écran le montre pendant l'opération (`AFF-17`). Il n'annonce une réussite qu'après
   relecture de la prise.
3. **La prise est commandée à la main :** l'écran montre la programmation. Quand l'utilisateur réveille le contrôleur, il dit aussi
   que la prise est allumée ou éteinte manuellement (`AFF-15`).
4. **La prise ne répond pas, ou diffère sans cause connue :** l'écran signale un problème (`AFF-04`).

De plus :

5. Quand la prise doit passer au jour suivant (`AFF-11`), l'écran ne montre ce jour qu'une fois la prise relue. Si l'envoi échoue,
   il garde la journée que la prise contient et signale le problème. Si cette journée est passée, il montre aujourd'hui.
6. Contrôleur éteint, la programmation contenue dans la prise reste visible à l'écran.

**Vérification :** hôte, avec la [prise simulée](testing.md#la-prise-simulée), banc pour la vraie prise.

**Note :** la prise ne contient qu'une journée (`EXE-03`). Les choix des autres jours viennent
de la mémoire du contrôleur.

### AFF-04 Visibilité d'un problème

L'écran indique un problème de communication ou d'énergie, et ce que l'utilisateur peut faire. Un problème bloquant reste
affiché jusqu'à sa résolution. Un problème non bloquant est affiché au réveil, mais l'utilisateur peut l'ignorer.

**Justification :** donne confiance. L'écran eInk garde une alerte sans consommer. Après avoir rebranché la prise ou s'en
être rapproché, l'utilisateur veut savoir tout de suite si le problème est résolu.

**Critère de satisfaction :**

1. Si la prise est inaccessible, l'écran indique depuis quand.
2. L'alerte reste visible contrôleur éteint.
3. Elle disparaît quand le problème est résolu, sans action de l'utilisateur.
4. Si le contrôleur n'a pas pu vérifier son heure depuis 24 heures, l'écran l'indique, et depuis quand.
5. Si le contrôleur ne connaît pas l'heure, l'écran l'indique tout de suite et n'affiche pas l'heure. Cela n'arrive qu'à l'installation
   ou après une batterie vide, tant qu'il n'a pas pu lire l'heure. Ce problème est bloquant : les règles du point 7 s'appliquent. Une
   heure lue une fois, même il y a longtemps, suit le point 4 : elle est signalée, et on travaille avec elle.
6. Contrôleur réveillé, l'utilisateur peut relancer la communication. L'écran montre que l'essai est en cours,
   puis son résultat.
7. Prise inaccessible, le message ne peut pas être fermé. On ne peut ni choisir ni régler une plage, ni annuler, ni rétablir, ni
   allumer ou éteindre la prise. Les actions qui peuvent résoudre le problème restent accessibles : relancer la communication, et
   remplacer la prise par une autre (`SRV-02`). Un choix fait juste avant est gardé, et envoyé quand la prise répond.
8. Heure non vérifiée, l'utilisateur peut ignorer le message et programmer la prise. Au réveil suivant par
   l'utilisateur, l'écran propose de nouveau de réessayer.
9. Si la batterie du contrôleur est faible (`NRJ-02`), l'écran l'indique et demande de la recharger. L'utilisateur peut
   ignorer le message et programmer la prise. Le message revient à chaque réveil par l'utilisateur.
10. En veille, la batterie faible reste affichée, même si la prise est inaccessible en même temps.
11. Si la prise répond, mais que son état est inexpliqué (`EXE-06`), l'écran dit qu'elle ne suit pas la programmation et propose de
    réessayer. L'utilisateur peut ignorer le message et programmer la prise. Le message revient à chaque réveil par
    l'utilisateur, et reste affiché en veille.
12. Si les réglages enregistrés sont illisibles, l'écran dit qu'ils sont perdus. Ce problème est bloquant, et dure jusqu'à ce qu'une prise
    soit remise en service (`SRV-01`). D'ici là, rien n'est envoyé à la prise, qui garde ses tâches.
13. Au réveil par l'utilisateur, tout problème passe avant une prise commandée à la main : son message s'affiche, et
    l'écran ne propose pas de lui-même de l'éteindre ou de la rallumer (`AFF-15`).

**Vérification :** hôte pour l'état affiché et la [lisibilité mesurée](testing.md#la-lisibilité-mesurée). Humain, une fois,
pour la compréhension des messages.

**Notes :**

- **Bloquant :** rien ne peut être programmé. Il y a quatre cas : l'heure est inconnue, les réglages sont perdus, aucune prise
  n'est mise en service, ou la prise est inaccessible. Sans l'heure, on ne sait pas quel jour est demain. Les actions qui peuvent résoudre le problème
  restent accessibles, comme réessayer ou mettre en service une autre prise. En cas de doute sur l'utilité d'une action pour
  débloquer, il vaut mieux la rendre accessible.
- **Réglages perdus :** le contrôleur montre de nouveau les plages d'exemple (`PLG-07`). Envoyées aussitôt, elles allumeraient la prise à une heure que
  l'utilisateur n'a pas choisie. Il ressaisit d'abord ses plages, puis remet la prise en service.
- **Non bloquant :** l'heure n'est pas vérifiée, la batterie est faible, ou l'état de la prise est inexpliqué. On peut encore programmer la prise, et cela reste la
  priorité.
- La batterie faible n'a pas de bouton : la seule réponse est de brancher le contrôleur.
- Elle mérite le chat « Problème » : si l'utilisateur ne réagit pas, le contrôleur s'arrête et la prise n'est plus
  programmée.
- Une prise allumée ou éteinte à la main est une information, pas un problème, voir `AFF-15`.
- Le contrôleur réessaie aussi seul. Il n'y a donc pas de commande pour retrouver un message ignoré avant le réveil
  suivant.
- Le délai de 24 heures évite une alerte à chaque courte panne du réseau.
- Le logo change et un texte dit la cause. Une icône seule est souvent mal comprise, voir la
  [thèse sur les thermostats](https://carleton.scholaris.ca/server/api/core/bitstreams/d53e6b05-1153-4ec0-bd6a-5ecdecdb31f3/content),
  p. 48.

### AFF-05 Écran verrouillé

En veille profonde ou contrôleur éteint, l'écran garde le dernier état stable. Il masque ce qui deviendrait faux et ce
qui invite à toucher.

**Justification :** une information périmée fait perdre confiance dans tout l'écran. Un bouton visible qui ne réagit pas
fait croire à une panne.

**Critère de satisfaction :**

1. En veille profonde, l'heure actuelle n'est plus affichée.
2. Contrôleur éteint, la charge de la batterie n'est plus affichée non plus. L'alerte de batterie faible reste (`AFF-04`).
3. En veille profonde, aucun bouton ni autre appel à l'action n'est affiché.
4. Prise inaccessible ou heure inconnue, l'écran n'appelle qu'aux actions permises par `AFF-04`.
5. Les signes d'état restent, comme ceux d'une plage choisie et du jour affiché.

**Vérification :** hôte, avec les [écrans de référence](testing.md#les-écrans-de-référence).

**Note :** le souligné de points sous une heure qui se règle est un exemple d'appel à l'action. Le trait d'une plage choisie est un
exemple de signe d'état.

### AFF-14 Alerte réservée à ce qui compte

L'écran affiche une alerte pour un effet immédiat sur la prise, ou pour un problème. Un changement ordinaire n'en affiche pas.

**Justification :** une alerte qui confirme chaque réglage répète ce que l'écran montre déjà, et l'essai la trouve très énervante.
Rare, elle attire l'attention quand il le faut.

**Critère de satisfaction :**

1. Un changement qui n'allume ni n'éteint la prise tout de suite n'affiche pas d'alerte, même s'il déplace l'autre heure de la
   plage (`SAI-07`).
2. Un changement qui allume ou éteint la prise tout de suite affiche une alerte, avec la possibilité de l'annuler (`SAI-11`).
3. Un problème bloquant s'affiche sans attendre un geste de l'utilisateur. Il reste affiché contrôleur en veille ou éteint
   (`AFF-04`).
4. Contrôleur réveillé, l'alerte d'un problème non bloquant s'affiche après un geste de l'utilisateur : une action, ou le réveil.
5. Une alerte n'interrompt jamais une saisie.
6. Ignorer une alerte ne demande pas de bouton : on touche ailleurs, et ce toucher garde son effet normal. Seul un problème
   bloquant ne peut pas être ignoré.
7. L'utilisateur remarque l'alerte sans qu'on la lui signale.

**Vérification :** hôte pour les points 1 à 6, humain, une fois, pour le dernier.

**Note :** le dessin est dans [screen_design.md](screen_design.md#le-bandeau-de-message).

### AFF-09 Plages dans l'ordre du temps

Partout où elles s'affichent, les plages sont classées dans l'ordre du temps.

**Justification :** l'ordre contribue à la lisibilité. Quand les noms suivent la journée, on voit quelle
plage vient avant l'autre sans lire les heures.

**Critère de satisfaction :**

1. Une plage qui commence plus tôt est toujours placée avant : Tigre 8:00–9:00, Glacier 9:00–10:00,
   Objectif 10:00–15:00, puis Long 12:00–14:00.
2. L'ordre ne dépend ni du nom, ni du choix de la plage. La date de création ne compte que pour deux plages aux mêmes
   heures.

**Vérification :** hôte.

**Note :** l'ordre de deux plages qui commencent à la même heure, et le moment où une plage réglée change
de place, sont dans [screen_design.md](screen_design.md#les-plages-autour-de-lanneau).

### AFF-10 Anneau de 12 heures

Les plages du jour affiché sont dessinées ensemble sur un cercle de 12 heures. La position donne le
moment, la longueur donne la durée. Le matin est d'un côté du trait, l'après-midi de l'autre.

**Justification :** on voit d'un coup d'œil le rapport entre les plages et leur durée. Le tour du cercle est
plus long qu'une barre, donc des plages courtes et proches restent lisibles.

**Critère de satisfaction :**

1. À bout de bras, sans lire les textes, l'utilisateur dit combien de plages sont choisies et si c'est le
   matin ou l'après-midi.
2. Deux plages de 45 minutes, séparées de 45 minutes, se distinguent.
3. Pour une plage seule, une heure occupe la même surface le matin et l'après-midi, à 5 % près.
4. Une plage qui passe midi se lit comme une seule plage.

**Vérification :** hôte pour les points 2 à 4, [mesurés sur l'image](testing.md#la-lisibilité-mesurée). Humain, une fois,
pour le premier.

**Note :** les règles de dessin sont dans [screen_design.md](screen_design.md#lanneau).

**À faire :** ce besoin contient une solution, l'anneau. À clarifier quand il sera mieux compris.

### AFF-11 Jour affiché

L'écran montre aujourd'hui jusqu'à la fin de la programmation du jour, puis demain. Il change au premier réveil du contrôleur qui suit
cette fin, que ce soit un réveil périodique ou par l'utilisateur, sans réveil ajouté pour cela.

**Justification :** le matin, on lit : savoir que la prise est allumée pour encore 15 minutes est utile. On
ne programme demain qu'une fois la programmation du jour exécutée. Le moment exact n'est pas critique : se réveiller plus souvent pour
le tenir viderait la batterie pour rien.

**Critère de satisfaction :**

1. Si la dernière plage active d'aujourd'hui finit à 7:45, l'écran montre aujourd'hui jusqu'à 7:45 au moins, et demain à 8:20
   au plus tard. Ces 35 minutes comprennent l'attente du réveil périodique (`EXE-04`), 30 minutes au plus, et une marge de 5 minutes pour
   la dérive de l'horloge et quelques essais de connexion.
2. Si aucun réveil ne tombe entre cette fin et minuit, le jour change au premier réveil après minuit, avec le même délai. Aucun réveil
   n'est avancé à minuit. Si l'écran est déverrouillé, il change dès minuit.
3. Si aujourd'hui n'a pas de plage active, l'écran montre demain, même si demain n'en a pas non plus. Il ne
   cherche pas plus loin.
4. L'utilisateur peut afficher un autre jour. Ce jour reste affiché jusqu'au verrouillage, puis l'écran revient au jour prévu ci-dessus.
   À minuit, il garde sa date : demain devient aujourd'hui.
5. Modifier une plage choisit aussi le jour affiché : il ne change plus de lui-même avant le verrouillage, sauf à minuit.
6. La prise reçoit la programmation du jour suivant quand l'écran y passe, selon les points 1 à 3. Afficher soi-même un autre jour
   n'envoie rien.
7. Sans utilisation, le changement de jour n'augmente pas le nombre de réveils d'une journée de plus d'un.

**Vérification :** hôte pour le jour affiché, le moment de l'envoi et le nombre de réveils, avec la
[prise simulée](testing.md#la-prise-simulée). Banc pour la vraie prise.

**Notes :**

- Si la prise est inaccessible, le délai du point 1 ne s'applique pas : l'écran signale le problème (`AFF-03`, `AFF-04`).
- L'envoi peut attendre après minuit sans couper deux plages qui se touchent à minuit (`PLG-03`), voir
  [design.md](design.md#envoi-du-lendemain-dès-le-soir).

### AFF-17 Échange avec la prise visible

Contrôleur réveillé par l'utilisateur, l'écran montre chaque échange avec la prise : qu'il est en cours, puis que la prise a confirmé ou
qu'il y a un problème.

**Justification :** l'échange prend plusieurs secondes, et son résultat peut changer l'écran. Sans explication, une feuille qui s'ouvre 15
secondes après le réveil ressemble à une panne. L'utilisateur peut travailler sans attendre, mais il sait que l'écran n'est pas encore
vérifié. Il sait aussi que la prise est branchée et répond, sans attendre le lendemain.

**Critère de satisfaction :**

1. Pendant tout échange, l'écran indique que la synchronisation est en cours. C'est le même texte pour une lecture au réveil, un envoi,
   une commande manuelle ou « Réessayer ».
2. Pendant ce temps, l'utilisateur peut choisir et régler ses plages, sauf si la prise était déjà inaccessible (`AFF-04`).
3. Ensuite, l'écran confirme, ou affiche un problème (`AFF-04`). La confirmation n'apparaît qu'après relecture de la prise (`AFF-03`). Elle
   dit que la programmation est enregistrée, que la prise est allumée ou éteinte, ou seulement qu'elle répond s'il n'y avait rien à y
   changer.
4. Avant l'échange, pendant la temporisation (`SAI-03`), l'écran indique que la programmation est modifiée. Si le changement concerne un
   jour que la prise ne contient pas encore (`EXE-03`), il n'indique rien.
5. La confirmation disparaît seule.
6. Si le contrôleur s'est réveillé seul, l'écran ne montre que les corrections, jamais une simple lecture. Une correction interrompue par
   une panne reste ainsi visible. Ensuite, il revient directement à l'écran verrouillé (`AFF-05`), sans confirmation.

**Vérification :** hôte pour l'état affiché et la [lisibilité mesurée](testing.md#la-lisibilité-mesurée). Humain, une fois,
pour la compréhension.

**Notes :**

- Cette confirmation n'est pas une alerte (`AFF-14`), car elle n'annonce rien d'inattendu. Son dessin est dans
  [screen_design.md](screen_design.md#le-centre-de-lanneau).
- Pendant le réglage d'une heure, le cadran cache ce texte.

### AFF-15 Prise commandée à la main

Si un geste a mis la prise dans un état contraire à la programmation, l'écran le dit au réveil et propose de l'éteindre ou de la
rallumer. C'est une information, et l'écran ne la présente pas comme un problème.

**Justification :** un chauffage allumé à la main s'oublie. L'écran évite d'aller jusqu'à la prise. Mais le geste était
volontaire, et souvent de la même personne.

**Critère de satisfaction :**

1. Prise allumée à la main alors qu'aucune plage n'est en cours : l'écran propose de l'éteindre.
2. Prise éteinte à la main pendant une plage : l'écran propose de la rallumer.
3. C'est la même chose si le geste vient du bouton de la prise ou du contrôleur (`EXE-05`). Le texte ne les distingue pas.
4. Si le geste a mis la prise dans l'état prévu par la programmation, l'écran ne dit rien de particulier.
5. La comparaison se fait avec le moment présent, même si l'écran montre un autre jour.
6. Au réveil par l'utilisateur, l'écran le propose de lui-même dès que la prise a répondu, même si l'utilisateur a déjà commencé à
   modifier une plage. Ce qu'il a réglé est gardé. Une fois la proposition fermée, elle ne revient pas seule avant
   le réveil suivant. S'il y a un problème, il passe d'abord (`AFF-04`) : la proposition ne s'affiche pas seule, même une fois le
   message ignoré.
7. Le texte et l'action proposée changent seuls quand l'état n'est plus contraire à la programmation.
8. En veille profonde, l'écran n'en dit rien.
9. La programmation ne change pas, et le prochain allumage prévu s'exécute normalement (`EXE-05`).
10. Quand l'utilisateur éteint ou rallume la prise, l'écran indique que l'action est en cours, puis confirme le nouvel
    état.

**Vérification :** hôte pour l'état affiché, avec la [prise simulée](testing.md#la-prise-simulée). Banc pour la vraie prise.

**Notes :**

- Un état contraire à la programmation qui ne vient ni du bouton ni du contrôleur est un problème (`AFF-04`). La prise
  [donne l'origine](hardware.md#origine-du-dernier-ordre) de son dernier changement.
- La proposition s'affiche dans la feuille (`AFF-16`), qui cache les plages : pour en choisir une, il faut d'abord la fermer.
  Accepté, car ce sera rare.

### AFF-16 Fonctions moins courantes à portée

Ce qui ne sert pas tous les jours reste à portée, sans charger l'écran de tous les jours : annuler, rétablir, allumer ou éteindre la
prise, verrouiller l'écran et, après la v1, la saisie depuis un navigateur.

**Justification :** ces fonctions ont besoin de place. Voir les plages et les autres jours en même temps montre ce qu'on annule, même
sur plusieurs jours.

**Critère de satisfaction :**

1. L'écran de tous les jours ne montre pas ces fonctions.
2. Un seul geste les affiche, et un seul geste les referme.
3. Pendant qu'elles sont affichées, le jour affiché, l'ensemble de ses plages et les autres jours de la semaine restent visibles.
4. Les afficher ou les refermer ne change ni les plages, ni les choix, ni la prise.
5. On peut les afficher aussi quand la prise est inaccessible (`AFF-04`).
6. Le geste qui réveille le contrôleur ne les affiche pas en plus. Seule exception : l'écran propose de lui-même d'éteindre ou de
   rallumer une prise commandée à la main (`AFF-15`).

**Vérification :** hôte pour l'effet des gestes et la [lisibilité mesurée](testing.md#la-lisibilité-mesurée). Humain, une
fois, pour la compréhension.

**Note :** la solution retenue est une feuille ouverte à la molette, voir [screen_design.md](screen_design.md#la-feuille).

## Saisie

### SAI-01 Choix en un geste

Activer ou désactiver une plage pour le jour affiché se fait en un seul geste.

**Justification :** le choix rapide est le cœur du projet.

**Critère de satisfaction :** contrôleur réveillé, un appui sur l'écran suffit.

**Vérification :** hôte, par un [parcours](testing.md#les-parcours) : un seul appui, sur chaque plage.

**Note :** pour un autre jour, il faut d'abord l'afficher, donc un appui de plus. C'est le cas de demain quand
il reste une plage ce soir (`AFF-11`). Accepté, car ce sera rare.

### SAI-02 Geste prévisible

Au moment où l'utilisateur relâche, la valeur retenue est celle qu'il voit. Rien ne change
ensuite.

**Justification :** l'écran eInk est plus lent que la saisie. Pendant un geste répétitif, comme
une molette tenue ou un glissé, le système peut avoir lu des mouvements qui ne sont pas encore
affichés. L'utilisateur relâche sur 10:00 et obtient 11:00.

**Critère de satisfaction :**

1. Après un geste répétitif, la valeur retenue est la dernière affichée. Si un dessin est en
   cours au relâchement, c'est la valeur de ce dessin.
2. Un appui simple, au doigt ou à la molette, a un seul effet, visible à l'écran.
3. Des appuis simples successifs sont tous pris en compte, même pendant que l'écran se
   redessine. Seule exception : annuler et rétablir, où un appui ne vaut que pour l'action affichée (`SAI-04`, `SAI-12`).

**Vérification :** hôte pour la logique, avec un écran simulé plus lent que les gestes. Humain, une fois, pour le ressenti.

**Note :** la vitesse de l'écran est une contrainte du matériel, pas un critère.

### SAI-03 Pas de demande de confirmation

Un choix s'applique sans demande de confirmation, tout de suite ou après une courte temporisation.

**Justification :** confirmer chaque action est une friction. La temporisation laisse le temps
de corriger avant l'envoi à la prise.

**Critère de satisfaction :**

1. Aucune action courante ne demande de valider ou d'enregistrer.
2. Plusieurs changements pendant la temporisation ne donnent qu'un envoi à la prise.

**Vérification :** hôte.

### SAI-04 Annulation

L'utilisateur peut annuler ses dernières actions.

**Justification :** remplace la demande de confirmation : on corrige après coup, au lieu de valider à
chaque fois.

**Critère de satisfaction :**

1. Après une annulation, les plages, les choix et la programmation de la prise sont identiques à ce
   qu'ils étaient avant l'action.
2. Plusieurs actions s'annulent l'une après l'autre, en commençant par la dernière.
3. L'écran nomme l'action, et le jour si elle ne porte que sur un jour : « Jeudi : Tigre retiré ».
4. Après l'appui, l'écran affiche le jour concerné. Pour une heure, qui change tous les jours, il garde le jour affiché si la
   plage y est choisie. Sinon, il passe à un jour où elle l'est.
5. La veille profonde et le passage à minuit effacent tout ce qu'on pouvait annuler ou rétablir. Sans eux, changer ce que montre
   l'écran ne l'efface pas.
6. Quand il n'y a rien à annuler ou à rétablir, l'écran le montre, et l'appui n'a pas d'effet.
7. Chaque appui n'agit que sur l'action que l'écran nomme à ce moment-là. Un appui fait avant que l'écran nomme
   la suivante est ignoré. Si l'écran se redessine pour autre chose, aucun appui n'est perdu.
8. Les 20 dernières actions peuvent s'annuler.

**Vérification :** hôte, avec la [prise simulée](testing.md#la-prise-simulée), banc pour la vraie prise.

**Notes :**

- Les critères 3 à 7 sont les mêmes dans `SAI-12`.
- À minuit, les jours changent de place : « Demain » devient « Aujourd'hui ».
- L'effacement en veille profonde est le plus simple. À revoir si l'usage montre qu'il gêne.

### SAI-05 Pas de mode

Un même geste au même endroit a toujours le même effet.

**Justification :** un mode oblige à se demander où l'on est avant d'agir.

**Critère de satisfaction :**

1. Aucune action courante ne demande d'entrer dans un mode ni d'en sortir.
2. Un geste qui ferme un contrôle ouvert, comme le cadran, peut toucher une autre partie de l'écran sans autre effet que de
   fermer ce contrôle.

**Vérification :** hôte, en essayant chaque geste [dans chaque état](testing.md#les-états-et-les-événements).

**Note :** les modes techniques (`AFF-01`) et le verrouillage (`SAI-06`) font exception.

### SAI-06 Verrouillage

La saisie se verrouille à la demande, et automatiquement après quelques minutes sans action.

**Justification :** éviter une fausse manipulation en posant le contrôleur.

**Critère de satisfaction :**

1. Une fois la saisie verrouillée, toucher l'écran ne change ni les plages, ni les choix, ni la programmation de la prise. Cela
   vaut aussi quand le contrôleur se rallume seul, par exemple pour le journal.
2. Seule la molette déverrouille la saisie. Toucher l'écran ne réveille pas le contrôleur.

**Vérification :** hôte pour l'effet des gestes, sur toute la surface de l'écran. Humain, une fois, pour le toucher et la
molette quand le contrôleur est en veille profonde ou éteint : le banc n'a pas de doigt.

### SAI-07 Début et fin liés

Régler une heure de la plage ne provoque jamais d'erreur. Si une règle n'est plus respectée, l'écran
déplace les heures pour qu'elle le soit. L'autre heure bouge d'abord, et la plage garde sa durée.

**Justification :** l'intention est claire, par exemple commencer plus tard. Un refus obligerait à
régler les deux heures dans le bon ordre.

**Critère de satisfaction :** avec une plage de 8:00 à 9:00 :

1. un début réglé à 15:00 donne 15:00–16:00 ;
2. une fin réglée à 6:00 donne 5:00–6:00 ;
3. un début réglé à 8:30 donne 8:30–9:00 : la règle est respectée, l'autre heure ne bouge pas ;
4. un début réglé à 8:50 donne 8:50–9:50 : il resterait moins de 15 minutes (`SAI-08`) ;
5. un début réglé à 23:30 donne 23:30–24:00, et une fin réglée à 0:30 donne 0:00–0:30 : la plage est
   raccourcie à la limite de la journée (`PLG-01`) ;
6. un début réglé à 23:50 donne 23:45–24:00 : l'heure réglée recule elle-même, faute de place ;
7. une fin réglée à 0:00 donne 8:00–24:00 : pour une fin, minuit est la fin de la journée ;
8. pendant un même réglage, passer par 15:00 puis revenir à 8:30 donne 8:30–9:00 : l'autre heure reprend sa
   place.

**Vérification :** hôte.

### SAI-08 Durée minimale d'une plage

Une plage dure au moins 15 minutes.

**Justification :** plus courte, elle devient illisible à l'écran.

**Critère de satisfaction :** fin ≥ début + 15 minutes, pour toute plage enregistrée ou affichée.

**Vérification :** hôte.

**Note :** pendant le réglage, ce n'est pas une erreur à signaler, voir `SAI-07`.

### SAI-09 Aujourd'hui modifiable

Les plages d'aujourd'hui se choisissent et se règlent comme celles des jours suivants.

**Justification :** l'écran est un tableau de bord que l'on modifie sur place. S'il montre aujourd'hui sans
réagir au toucher, il semble en panne.

**Critère de satisfaction :** les gestes qui choisissent une plage ou règlent une heure ont le même effet,
qu'aujourd'hui ou un autre jour soit affiché.

**Vérification :** hôte, en rejouant les mêmes [parcours](testing.md#les-parcours) avec aujourd'hui, puis un autre jour.

**Note :** l'effet immédiat sur la prise est décrit dans `SAI-11`. La prise peut déjà contenir la
programmation du lendemain, voir l'algorithme de
[design.md](design.md#envoi-du-lendemain-dès-le-soir).

### SAI-10 Réglage d'une heure au doigt

Une heure se règle au doigt, là où elle s'affiche.

**Justification :** l'heure se corrige là où on la lit. Les boutons + et − sont jugés peu conviviaux, et la molette
est lente pour les grands écarts.

**Critère de satisfaction :**

1. Régler 14:00 sur 14:45, puis sur 9:15, réussit sans correction.
2. Chacun de ces réglages peut se faire sans lever le doigt.

**Vérification :** hôte, en rejouant des [tracés du doigt enregistrés](testing.md#les-parcours) sur le M5Paper. Humain, une
fois, pour le ressenti.

**Note :** le contrôle retenu est le [cadran](screen_design.md#le-cadran-de-réglage). Les autres essais sont dans
[time_control_trials.md](time_control_trials.md).

### SAI-11 Effet immédiat sur la prise

Un changement s'applique aussi à l'heure actuelle. S'il change ce que la prise doit faire maintenant, elle s'allume ou
s'éteint, et l'écran l'annonce.

**Justification :** l'écran et la prise disent toujours la même chose. Repousser le changement au lendemain donnerait deux
horaires à la même plage. L'annonce évite la surprise, surtout quand on règle la plage depuis un autre jour.

**Critère de satisfaction :** il est 13:00, et la plage est active aujourd'hui, sauf mention contraire.

1. De 11:00–12:00 à 11:00–14:00, la prise s'allume. De 10:00–15:00 à 14:00–15:00, elle s'éteint, puis se rallume à 14:00.
2. Activer pour aujourd'hui une plage de 12:00 à 14:00 allume la prise. Désactiver une plage de 10:00 à 16:00 l'éteint.
3. L'effet est le même quel que soit le jour affiché. Si la plage est inactive aujourd'hui, changer ses heures n'a pas
   d'effet immédiat.
4. Si l'état prévu à 13:00 ne change pas, la prise n'est ni allumée ni éteinte. C'est le cas quand une autre plage active
   couvre 13:00, ou quand 10:00–15:00 devient 10:00–16:00. C'est vrai aussi si le bouton de la prise a été utilisé.
5. L'écran annonce l'allumage ou l'extinction dès le changement, et permet de l'annuler. Il le confirme après relecture de
   la prise (`AFF-17`).
6. Une annulation suit la même règle : elle rallume ou éteint la prise si l'état prévu change.
7. L'état prévu est celui de l'heure où la prise reçoit le changement, pas celle du geste. Si la prise était inaccessible,
   c'est l'heure où elle répond de nouveau.

**Vérification :** hôte pour l'état prévu et l'annonce, avec la [prise simulée](testing.md#la-prise-simulée). Banc pour la
vraie prise.

**Notes :**

- Si on prolonge une plage juste avant sa fin, la prise peut s'éteindre à l'ancienne heure, puis se rallumer quelques secondes
  après. C'est accepté.
- Si un geste a déjà mis la prise dans l'état demandé (`AFF-15`), il n'y a rien à annoncer.

### SAI-12 Rétablir une action annulée

L'utilisateur peut rétablir ce qu'il vient d'annuler (`SAI-04`). Avant chaque appui, l'écran dit quelle action sera annulée ou
rétablie.

**Justification :** on annule parfois une fois de trop. Les actions peuvent porter sur plusieurs jours : sans le dire, on ne
saurait pas ce qui va changer.

**Critère de satisfaction :**

1. Annuler puis rétablir redonne exactement les mêmes plages, choix et programmation.
2. Plusieurs annulations se rétablissent l'une après l'autre, en commençant par la dernière.
3. L'écran nomme l'action, et le jour si elle ne porte que sur un jour : « Jeudi : Tigre retiré ».
4. Après l'appui, l'écran affiche le jour concerné. Pour une heure, qui change tous les jours, il garde le jour affiché si la
   plage y est choisie. Sinon, il passe à un jour où elle l'est.
5. La veille profonde et le passage à minuit effacent tout ce qu'on pouvait annuler ou rétablir. Sans eux, changer ce que montre
   l'écran ne l'efface pas.
6. Quand il n'y a rien à annuler ou à rétablir, l'écran le montre, et l'appui n'a pas d'effet.
7. Chaque appui n'agit que sur l'action que l'écran nomme à ce moment-là. Un appui fait avant que l'écran nomme
   la suivante est ignoré. Si l'écran se redessine pour autre chose, aucun appui n'est perdu.
8. Un nouveau changement efface ce qu'on pouvait rétablir.

**Vérification :** hôte, avec la [prise simulée](testing.md#la-prise-simulée), banc pour la vraie prise.

**Notes :**

- Les critères 3 à 7 sont les mêmes dans `SAI-04`.
- Allumer ou éteindre la prise à la main (`EXE-05`) ne s'annule pas ici : le bouton contraire suffit.

## Repères de conception

Un repère guide la préparation des écrans. Il suit le format d'un besoin, mais on peut s'en
écarter avec une bonne raison.

### REP-01 Nombre de plages

Viser quatre plages visibles en même temps.

**Justification :** il faut assez de choix pour des horaires variables, sans perdre la
lisibilité.

**Critère de satisfaction :** trois plages restent acceptables si la présentation est très
bonne. Deux, c'est le minimum (`PLG-07`). Cinq, c'est le maximum : au-delà, l'écran est trop chargé.

**Vérification :** aucune, c'est une indication pour concevoir. L'essai de 3 à 6 plages sur le M5Paper donne le
maximum.

### REP-02 Un seul langage visuel

Les textes, les traits, les anneaux et les autres symboles graphiques suivent une charte cohérente dans tout l'écran.

**Justification :** un signe appris une fois sert sur tout l'écran.

**Critère de satisfaction :** un nouvel écran ou contrôle n'ajoute un signe que si aucun signe existant ne
convient.

**Vérification :** aucune, c'est une indication pour concevoir. Un nouveau signe se voit quand on relit les
[écrans de référence](testing.md#les-écrans-de-référence).

**Note :** la charte est dans [screen_design.md](screen_design.md#les-signes).

## Hypothèses

### HYP-08 Rallumer à la molette

Rallumer le contrôleur à la molette ne gêne pas, car on ne le règle normalement qu'une fois par
jour, et moins encore avec le semainier.

**Essai :** une semaine d'usage réel, avec 2 minutes avant la veille profonde.

**Critère de satisfaction :** l'utilisateur n'est pas gêné par l'appui, et l'autonomie de
`NRJ-01` est tenue.

**Comportements liés :** les durées avant la veille profonde et avant l'extinction.
