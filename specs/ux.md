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

**Vérification :** humain.

**Note :** les modes techniques et rares font exception, comme la mise en service.
Une piste d'interaction, la molette pourrait servir à basculer entre les écrans (`HYP-13`).

### AFF-02 Zones de l'écran

L'écran se lit de haut en bas, par zones. Il montre un jour en grand, demain au départ, et résume les
autres jours de la semaine.

**Justification :** toute l'information utile se voit d'un coup d'œil. Demain est ce qu'on vient régler,
mais l'horaire est parfois connu plusieurs jours à l'avance.

**Critère de satisfaction :**

1. Une barre d'état donne l'heure, l'état de la connexion à la prise, la charge de la batterie et,
   pendant une temporisation, le temps restant sous forme de jauge.
2. En dessous, une variante du [logo](../assets/logo/) annonce la prochaine action de la prise.
3. Le reste de l'écran sert au choix et à la modification des plages. Sans rien toucher, l'utilisateur dit
   lesquelles sont choisies pour demain.
4. Aujourd'hui et les six jours suivants sont visibles. Un appui suffit pour en afficher un en grand.

**Vérification :** humain.

**Notes :**

- Un jour sans plage choisie, la prise ne s'allume pas.
- Les confirmations et les refus ont leur propre place, voir `AFF-08`.
- La place de chaque zone est dans [screen_design.md](screen_design.md#les-zones).

### AFF-03 État lu sur la prise

L'écran montre la programmation lue sur la prise, pas celle que le contrôleur croit avoir
envoyée.

**Justification :** la prise n'a pas d'écran, et c'est son comportement qui compte.

**Critère de satisfaction :**

1. Un envoi n'est affiché comme réussi qu'après relecture de la prise.
2. Si la programmation de la prise a changé pendant que le contrôleur était éteint, l'écran
   montre la nouvelle programmation ou l'écart au rallumage.
3. Contrôleur éteint, la programmation contenue dans la prise reste visible à l'écran.

**Vérification :** banc.

**Note :** la prise ne contient qu'une journée (`EXE-03`). Les choix des autres jours viennent
de la mémoire du contrôleur.

### AFF-04 Problème toujours visible

Un problème reste affiché jusqu'à sa résolution, avec l'heure à laquelle il a commencé.

**Justification :** donne confiance. L'écran eInk garde une alerte sans consommer.

**Critère de satisfaction :**

1. Si la prise est injoignable, l'écran indique depuis quand.
2. L'alerte reste visible contrôleur éteint.
3. Elle disparaît quand le problème est résolu, sans action de l'utilisateur.

**Vérification :** hôte pour l'état affiché, humain pour la lisibilité.

### AFF-05 Écran au repos

En veille profonde ou contrôleur éteint, l'écran garde le dernier état stable et masque ce
qui deviendrait faux.

**Justification :** une information périmée fait perdre confiance dans tout l'écran.

**Critère de satisfaction :**

1. En veille profonde, l'heure actuelle n'est plus affichée.
2. Contrôleur éteint, la charge de la batterie n'est plus affichée non plus.

**Vérification :** hôte.

### AFF-06 Écran à jour pendant une plage

L'écran suit les allumages et les extinctions de la prise, même si personne n'utilise le
contrôleur.

**Justification :** quand la prise s'allume, on veut le voir sur le contrôleur.

**Critère de satisfaction :** pour un allumage ou une extinction programmés, l'écran change au plus
tard 2 minutes après la prise.

**Vérification :** banc.

**Note :** un appui sur le bouton de la prise n'est vu qu'au réveil périodique suivant (`EXE-04`).

### AFF-08 Message temporaire en bas de l'écran

Un message temporaire, comme une confirmation ou un refus, s'affiche dans un bandeau en bas de
l'écran.

**Justification :** à côté du logo, il passe inaperçu : pendant la saisie, on regarde ailleurs. C'est ce
qu'un essai sur le M5Paper a montré.

**Critère de satisfaction :**

1. L'utilisateur remarque le message sans qu'on le lui signale.
2. Le message disparaît seul. L'utilisateur n'a rien à fermer.
3. Si le message suit une action annulable (`SAI-04`), le bandeau permet de l'annuler.
4. Il répond toujours à une action de l'utilisateur, jamais à un événement du système.

**Vérification :** humain.

**Note :** le modèle est le [snackbar](https://zeroheight.com/956ff055a/p/238872-snackbar) de MMD : toute
la largeur, une seule ligne de texte, une seule action. Son dessin est dans
[screen_design.md](screen_design.md#le-bandeau-de-message). Un problème qui dure n'est pas un message
temporaire, voir `AFF-04`.

### AFF-09 Plages dans l'ordre du temps

Partout où elles s'affichent, les plages sont classées dans l'ordre du temps.

**Justification :** l'ordre contribue à la lisibilité. Quand la liste suit la journée, on voit quelle
plage vient avant l'autre sans lire les heures.

**Critère de satisfaction :**

1. Une plage qui commence plus tôt est toujours placée avant : Tigre 8:00–9:00, Glacier 9:00–10:00,
   Objectif 10:00–15:00, puis Long 12:00–14:00.
2. L'ordre ne dépend ni du nom, ni de la date de création, ni du choix de la plage.

**Vérification :** hôte.

**Note :** l'ordre de deux plages qui commencent à la même heure, et le moment où une plage réglée change
de place, sont dans [screen_design.md](screen_design.md#la-liste-des-plages).

### AFF-10 Anneau de 12 heures

Les plages du jour affiché sont dessinées ensemble sur un cercle de 12 heures. La position donne le
moment, la longueur donne la durée. Le matin est d'un côté du trait, l'après-midi de l'autre.

**Justification :** on voit d'un coup d'œil le rapport entre les plages et leur durée. Le tour du cercle est
plus long qu'une barre, donc des plages courtes et proches restent lisibles.

**Critère de satisfaction :**

1. À bout de bras, sans lire la liste, l'utilisateur dit combien de plages sont choisies et si c'est le
   matin ou l'après-midi.
2. Deux plages de 45 minutes, séparées de 45 minutes, se distinguent.
3. Pour une plage seule, une heure occupe la même surface le matin et l'après-midi, à 5 % près.
4. Une plage qui passe midi se lit comme une seule plage.

**Vérification :** humain.

**Note :** les règles de dessin sont dans [screen_design.md](screen_design.md#lanneau).

## Saisie

### SAI-01 Choix en un geste

Activer ou désactiver une plage pour le lendemain se fait en un seul geste.

**Justification :** le choix rapide est le cœur du projet.

**Critère de satisfaction :** contrôleur réveillé, un appui sur l'écran suffit.

**Vérification :** humain.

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
   redessine.

**Vérification :** hôte pour la logique, humain pour le ressenti.

**Note :** la vitesse de l'écran est une contrainte du matériel, pas un critère.

**À revoir :** sur le M5Paper, l'heure bouge encore de quelques minutes après le lâcher, alors que
l'utilisateur croyait avoir fini. La cause probable est le dessin en cours au relâchement, que le
critère 1 accepte. Une piste est de garder la valeur du dessin précédent.

### SAI-03 Pas de confirmation

Un choix s'applique sans confirmation, tout de suite ou après une courte temporisation.

**Justification :** confirmer chaque action est une friction. La temporisation laisse le temps
de corriger avant l'envoi à la prise.

**Critère de satisfaction :**

1. Aucune action courante ne demande de valider ou d'enregistrer.
2. Plusieurs changements pendant la temporisation ne donnent qu'un envoi à la prise.

**Vérification :** hôte.

### SAI-04 Annulation

L'utilisateur peut annuler ses dernières actions.

**Justification :** remplace la confirmation : on corrige après coup, au lieu de valider à
chaque fois.

**Critère de satisfaction :**

1. Après une annulation, les plages, les choix et la programmation de la prise sont identiques à ce
   qu'ils étaient avant l'action.
2. Plusieurs actions s'annulent l'une après l'autre, en commençant par la dernière.

**Vérification :** hôte pour l'état, banc pour la prise.

**Note :** l'historique peut se perdre à l'extinction. Le nombre d'actions annulables se règle
avec les essais.

### SAI-05 Pas de mode

Un même geste au même endroit a toujours le même effet.

**Justification :** un mode oblige à se demander où l'on est avant d'agir.

**Critère de satisfaction :** aucune action courante ne demande d'entrer dans un mode ni d'en
sortir.

**Vérification :** humain.

**Note :** les modes techniques (`AFF-01`) et le verrouillage (`SAI-06`) font exception.

### SAI-06 Verrouillage

La saisie se verrouille à la demande, et automatiquement après quelques minutes sans action.

**Justification :** éviter une fausse manipulation en posant le contrôleur.

**Critère de satisfaction :** une fois la saisie verrouillée, toucher l'écran ne change ni les
plages, ni les choix, ni la programmation de la prise. Cela vaut aussi quand le contrôleur se
rallume seul, par exemple pour le journal.

**Vérification :** banc.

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

## Repères de conception

Un repère guide la préparation des écrans. Il suit le format d'un besoin, mais on peut s'en
écarter avec une bonne raison.

### REP-01 Nombre de plages

Viser quatre plages visibles en même temps.

**Justification :** il faut assez de choix pour des horaires variables, sans perdre la
lisibilité.

**Critère de satisfaction :** trois plages restent acceptables si la présentation est très
bonne. Deux, c'est trop peu. Au-delà de cinq ou six, l'écran devient sans doute difficile à lire.

**Vérification :** aucune, le nombre exact est fixé avec la présentation retenue.

### REP-02 Un seul langage visuel

Suivre les signes et les principes de [screen_design.md](screen_design.md) : on entoure ce qui est choisi,
on souligne une heure réglable, une action ou le jour affiché, et le cercle sert partout où l'on montre des
heures.

**Justification :** un signe appris une fois sert sur tout l'écran.

**Critère de satisfaction :** un nouvel écran ou contrôle n'ajoute un signe que si aucun signe existant ne
convient.

**Vérification :** aucune, c'est une indication pour concevoir.

## Hypothèses

`HYP-04`, `HYP-05` et `HYP-06` portent sur le réglage d'une heure. Pour choisir une plage, le
toucher est idéal. Pour régler une heure, tout dépend de l'accord entre le toucher et la
réactivité de l'écran eInk. Plusieurs solutions peuvent se révéler bonnes.

### HYP-04 Contrôles existants

Il existe des contrôles tactiles, sur ESP32 ou sur d'autres systèmes à écran eInk, qui
conviennent au réglage d'une heure.

**Essai :** rechercher ces contrôles, puis essayer les meilleurs sur le M5Paper en réglant
14:00 sur 14:45, puis sur 9:15.

**Critère de satisfaction :** le réglage réussit sans correction, `SAI-02` est respecté et
l'utilisateur le trouve agréable.

**Comportements liés :** le moyen de modifier une heure et le pas du réglage.

**Résultat :** Curve Dial convient, dans sa version à effet Vernier. Détails dans
[time_control_trials.md](time_control_trials.md).

### HYP-05 Contrôles conçus pour l'eInk

Un contrôle dessiné pour un écran lent convient mieux que les contrôles existants.

**Essai :** le même que `HYP-04`, avec plusieurs variantes.

**Critère de satisfaction :** le même que `HYP-04`, et l'utilisateur le préfère au meilleur
contrôle existant.

**Comportements liés :** comme `HYP-04`.

**Résultat :** le cadran à trois anneaux convient. C'est le plus rapide, mais il couvre la moitié de
l'écran le temps du réglage. Il va avec l'anneau (`AFF-10`), dont il partage la logique. Détails dans
[time_control_trials.md](time_control_trials.md).

### HYP-06 Toucher et molette combinés

On touche l'heure à modifier, puis on la règle à la molette. La molette peut aussi déplacer la
sélection.

**Essai :** le même que `HYP-04`.

**Critère de satisfaction :** le même que `HYP-04`, et l'utilisateur le préfère au meilleur
contrôle tactile.

**Comportements liés :** comme `HYP-04`.

**Résultat :** solution de repli, plus lente pour les grands écarts. Détails dans
[time_control_trials.md](time_control_trials.md).

### HYP-07 Bouton de la prise

L'utilisateur se sert rarement du bouton de la prise. Il suffit de montrer l'état réel, sans
modifier la programmation.

**Essai :** appuyer sur le bouton pendant une plage, puis regarder le contrôleur après le réveil
périodique suivant (`EXE-04`).

**Critère de satisfaction :** l'utilisateur comprend l'état de la prise sans explication.

**Comportements liés :** la suite de la programmation s'exécute normalement.

### HYP-08 Rallumer à la molette

Rallumer le contrôleur à la molette ne gêne pas, car on ne le règle normalement qu'une fois par
jour, et moins encore avec un semainier.

**Essai :** une semaine d'usage réel, avec 2 minutes avant la veille profonde.

**Critère de satisfaction :** l'utilisateur n'est pas gêné par l'appui, et l'autonomie de
`NRJ-01` est tenue.

**Comportements liés :** les durées avant la veille profonde et avant l'extinction.

`HYP-09` et `HYP-10` sont deux réponses concurrentes à la même question : peut-on modifier une
plage pendant que la prise l'exécute ? Une seule sera retenue.

### HYP-09 Plage en cours protégée

Interdire la modification d'une plage en cours est simple et ne gêne pas l'utilisateur.

**Essai :** pendant une plage, tenter de changer son heure de fin, puis de la désactiver.

**Critère de satisfaction :** l'utilisateur comprend le refus sans explication, et n'en est pas
gêné.

**Comportements liés :** la plage en cours va jusqu'à sa fin. Le refus est visible à l'écran.

### HYP-10 Plage en cours modifiable

Une bonne coordination avec la prise permet de modifier une plage en cours.

**Essai :** le même que `HYP-09`, avec la prise.

**Critère de satisfaction :** la prise suit chaque changement sans allumage ni extinction imprévus,
et l'utilisateur préfère cette solution à `HYP-09`.

**Comportements liés :** l'effet immédiat sur la prise, par exemple si la nouvelle fin est déjà
passée.

`HYP-11` et `HYP-12` sont aussi concurrentes : la présentation permet-elle d'agir sur aujourd'hui ?

### HYP-11 Aujourd'hui modifiable

La présentation permet de changer les plages d'aujourd'hui, comme celles des jours suivants.

**Essai :** avec l'anneau (`AFF-10`), ajouter à 10:00 une plage pour
aujourd'hui à 12:00, puis choisir celle du lendemain.

**Critère de satisfaction :** les deux tâches réussissent sans confondre les deux jours.

**Comportements liés :** la prise peut déjà contenir la programmation du lendemain, voir les cas
limites de [design.md](design.md#envoi-du-lendemain-dès-le-soir).

### HYP-12 À partir de demain seulement

La présentation ne permet d'agir qu'à partir du lendemain. C'est plus simple, et cela suffit à
l'usage principal.

**Essai :** choisir la plage du lendemain, puis chercher à changer celle d'aujourd'hui.

**Critère de satisfaction :** l'utilisateur comprend qu'aujourd'hui n'est pas modifiable, et
préfère cette solution à `HYP-11`.

**Comportements liés :** une plage modifiée ne change qu'à partir du lendemain, même si elle est
active aujourd'hui.

### HYP-13 Pile d'écrans

La molette permet de passer d'un écran à l'autre, par exemple entre l'écran de programmation
et l'écran de réglage : molette bas passe sur l'écran "précédent," jusqu'à revenir
à l'écran de programmation. Molette haut fait la même chose mais en parcourant les écrans
en sens inverse.
On peut étendre le principe à une programmation multi-prises.
Une limite est de présenter clairement à l'utilisateur l'effet de son geste. Sur un écran
classique, on animerait le passage d'un écran à l'autre avec un défilement horizontal.
L'animation n'est pas une option sur un écran eInk.

**Essai :** humain

**Critère de satisfaction :** l'affichage en "fiches" séparées que l'on parcourt à la molette
est compatible avec le modèle mental de l'utilisateur. La manipulation spatiale est compréhensible
sans animation.

**Incompatible :** HYP-06