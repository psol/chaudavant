# Machine à états

Tout ce que le contrôleur retient, et ce qui le change. Les besoins sont dans [requirements.md](requirements.md) et
[ux.md](ux.md), le dessin dans [screen_design.md](screen_design.md), les règles de code dans
[development.md](development.md#logique-et-état).

## Principe

C'est celui de Redux : **état + action = nouvel état**.

```mermaid
flowchart LR
    outside[Toucher, molette, heure, prise] -- action --> queue[File d'actions]
    queue --> transition[Fonction de transition]
    transition --> state[État]
    state --> view[Calcul de la vue]
    view -- vue --> screen[Dessin]
    transition -- effets --> loop[Boucle principale]
    loop --> outside
```

| Terme | Dans Redux | Sens |
|---|---|---|
| État | state | Une seule structure, découpée en domaines. Ce sont des données : elle ne fait rien d'elle-même |
| Domaine | slice | Une partie de l'état, comme la prise ou le programme |
| Action | action | Ce qui vient d'arriver : un toucher, l'heure, la réponse de la prise |
| Fonction de transition | reducer | L'unique fonction qui calcule le nouvel état. Contrairement à Redux, elle n'est pas pure : elle modifie l'état sur place, pour ne pas le copier à chaque action. Elle ne lit que ses paramètres, et n'a pas d'autre effet de bord |
| Vue | selector | Ce que l'écran doit montrer, calculé d'après l'état |
| Effet | effect | Ce que la boucle principale doit exécuter ensuite : lancer un échange, enregistrer en flash, endormir le contrôleur |

**La fonction de transition ne place jamais d'action dans la file.** Seul l'extérieur le fait. Une suite passe donc par un effet : elle
rend « lancer l'échange », la boucle le lance, et la tâche Bluetooth dépose plus tard l'action « échange fini ».

**Une action est traitée jusqu'au bout avant la suivante.** L'écran se dessine ensuite : personne ne voit un état à moitié changé.

**Aucune mémoire partagée.** Une seule tâche lit et change l'état. Le toucher, le Bluetooth et le WiFi tournent dans d'autres tâches. Les
moyens sont dans [design.md](design.md#tâches-et-synchronisation) :

- vers l'état, elles déposent une action dans la file, protégée par un verrou. Une donnée trop grande, comme le rapport de la prise, se copie
  dans une boîte aux lettres ;
- depuis l'état, la boucle leur donne une copie de ce qu'il faut, par exemple la programmation à envoyer.

Cette copie peut vieillir : l'utilisateur change une plage pendant l'envoi. Chaque échange porte donc un numéro, et l'état retient ce
qui a été envoyé.

## Enregistré ou calculé

On enregistre seulement ce qu'on ne peut pas retrouver autrement. Le reste se calcule, à un seul endroit.

| Domaine | Ce qu'il contient |
|---|---|
| Heure | L'heure actuelle, si elle est connue. Dernière lecture réussie du serveur de temps, dernier essai |
| Écran | Verrouillé ou déverrouillé. Doigt posé ou non. Dernier geste |
| Jour choisi | Automatique, aujourd'hui, demain, puis dans 2, 3, 4, 5 ou 6 jours |
| Prise | Mise en service ou non, et son adresse. Dernier contact, début et résultat du dernier essai. Dernier rapport lu, et les causes trouvées à ce moment-là. Dernier envoi. Programme pris en compte par le dernier échange réussi. Commande manuelle demandée |
| Prise : l'échange | Aucun, en attente, en cours ou confirmé. En cours : son numéro, s'il est celui du réveil, si un geste l'a demandé, s'il corrige la prise. Confirmé : ce qu'il a fait |
| Batterie | Charge. Faible ou non : les deux seuils diffèrent, donc cela ne se déduit pas de la charge |
| Programme | Plages, choix des sept jours. Actions à annuler et à rétablir |
| Contrôle ouvert | Aucun, cadran ou feuille |
| Alertes | Problèmes déjà annoncés, problèmes ignorés. Effet immédiat à annoncer ou non |
| Réglages perdus | Oui ou non : la flash était illisible, et aucune prise n'a été remise en service depuis |
| Mode technique | Aucun, saisie (les plages, ou le réseau WiFi du contrôleur), mise en service, WiFi de la prise actif et jusqu'à quand. Dernière commande reçue |

| Valeur calculée | Se déduit de |
|---|---|
| Jour affiché | Le jour choisi. S'il est automatique, la journée que contient la prise, ou aujourd'hui si elle est passée |
| Heure vérifiée ou non | La dernière lecture réussie du serveur. Elle ne l'est pas non plus si la prise la contredit encore après un échange (`HOR-01`) |
| Prise inaccessible, et depuis quand | Le résultat du dernier essai, le dernier contact |
| État inexpliqué | Les causes trouvées au moment du rapport. Les recalculer plus tard serait faux : l'heure a avancé |
| Prise allumée ou éteinte maintenant | Le dernier rapport, avec la durée d'allumage qui reste, la programmation et l'heure : la prise change seule entre deux lectures |
| « Manuellement » (`AFF-15`) | Cet état comparé à la programmation, et l'origine du dernier ordre |
| « Modifié » | La programmation à envoyer maintenant, calculée avec le programme et avec celui que le dernier échange a pris en compte : elles diffèrent |
| « La prise va s'allumer » (`SAI-11`) | L'état prévu maintenant, calculé avec ces deux mêmes programmes, diffère, et la prise n'y est pas déjà |

**Pourquoi deux programmes :** comparer les choix à ce que la prise contient donnerait « Modifié » sans changement de l'utilisateur, quand
la dernière plage vient de finir ou quand un inconnu a changé la prise. La copie dit exactement ce qui reste à envoyer, même après une
extinction. À minuit, elle se décale comme le programme.

**Deux temps différents :** la boucle donne à chaque appel l'heure et un compteur, donc un toucher sait quand il a lieu. Le serveur de
temps peut corriger l'heure d'un coup. Une durée de 2 ou 10 secondes se compte donc sur un compteur qui ne recule jamais, pas sur l'heure
affichée.

## La vue

L'écran ne reçoit pas l'état. Il reçoit la vue, qui ne contient que des réponses :

| Champ | Valeurs |
|---|---|
| Centre de l'anneau | Rien, heure, heure non vérifiée, prise avec trois points, prise avec deux flèches, prise cochée, chat « Problème », logo |
| Texte du centre | Aucun, « Modifié », « Synchronisation », « Enregistré », « La prise répond », « Prise allumée », « Prise éteinte », la cause d'un problème |
| Bandeau | Aucun, chaque problème, « La prise va s'allumer », « La prise va s'éteindre » |
| Bouton du bandeau | Aucun, « Réessayer », « Annuler » |
| Ligne de la prise dans la feuille | Chaque ligne de [ce tableau](screen_design.md#la-ligne-de-la-prise) |
| Les plages réagissent au toucher | Oui ou non |
| Contrôle ouvert | Aucun, cadran, feuille |

S'y ajoutent les données à dessiner : les plages, le jour affiché, l'heure, « depuis 20:30 ».

- **Le dessin choisit une image ou un mot selon ces valeurs, sans autre condition.** Il connaît les textes, pas les raisons.
- **L'ordre de priorité** des tableaux de [screen_design.md](screen_design.md#le-centre-de-lanneau) n'est écrit qu'une fois, dans le calcul
  de la vue. C'est une fonction pure : les tests vérifient ses priorités sans comparer d'images.
- **La vue se recalcule à chaque dessin.** Elle n'est pas dans l'état, donc elle n'est jamais en retard sur lui.
- **La vue est une copie,** sans adresse vers l'état. La boucle peut ainsi la comparer à la dernière dessinée, même si l'état a changé sur
  place entre-temps. L'heure du cadran n'y entre qu'à sa fermeture : ouvert, [il se dessine seul](design.md#le-cadran-un-contrôle-modal).

**Sources :** [Redux](https://redux.js.org/recipes/computingderiveddata) recommande un état minimal et des valeurs calculées à part.
[Android](https://developer.android.com/topic/architecture/ui-layer/stateholders) prépare l'état de l'écran hors de l'interface.
[Martin Fowler](https://www.martinfowler.com/eaaDev/PresentationModel.html) appelle cette partie « Presentation Model ». Pages connues par
des extraits de recherche.

## Les actions

| Source | Actions |
|---|---|
| Toucher | Nom d'une plage, heure, cadran, jour, bouton, ailleurs, doigt levé |
| Molette | Haut, bas |
| Horloge | Une échéance est arrivée, ou une minute est passée |
| Serveur de temps | Lu, ou sans réponse |
| Échange avec la prise | Correction commencée, fini avec le rapport, échoué à cause du serveur de temps ou de la prise. Chacune porte le numéro de l'échange |
| Contrôleur | Réveillé par la molette ou par l'horloge, charge de la batterie, dessin terminé, heure montrée par le cadran, enregistrement en flash raté |
| Console | Plage ajoutée, renommée ou retirée. Mode technique commencé ou fini. Prise mise en service |

## Au démarrage

Contrôleur éteint, la mémoire est perdue. L'état se reconstruit donc à chaque réveil :

- **Relus en flash :**
  - le programme, et celui que le dernier échange a pris en compte. Si rien n'est encore enregistré, le contrôleur crée les plages
    d'exemple de `PLG-07`. Elles restent actives quand il apprend la date. Si l'enregistrement est illisible, il fait de même, sans
    prise en service, et [le note au journal](design.md#conservation-de-létat). Les réglages sont alors perdus, ce qui s'enregistre aussi ;
  - la prise : mise en service ou non, son adresse, dernier contact, résultat du dernier essai, causes trouvées, dernier envoi, envoi commencé,
    extinction à la main ;
  - la batterie : faible ou non, sinon l'alerte clignoterait entre les deux seuils (`NRJ-02`) ;
  - le WiFi de la prise : actif et jusqu'à quand, pour le couper même après un redémarrage (`SEC-01`) ;
  - les dates du serveur de temps.
- **Lus sur le matériel :** l'heure, la charge de la batterie.
- **Toujours au départ :** jour choisi automatique, aucun contrôle ouvert, rien à annuler, aucun problème ignoré.
- **Selon la cause du réveil :** l'écran est déverrouillé si c'est la molette, verrouillé si c'est l'horloge. Un échange commence.

## Les transitions

La fonction suit toujours ces étapes, dans cet ordre. Ce qui n'est pas dans ces tables ne change rien.

- Dans une table, la première ligne qui convient gagne.
- « Écran verrouillé » est un état, pas seulement l'instant du verrouillage.
- Une étape voit l'effet des précédentes. Verrouiller pendant un réglage ferme le cadran, donc change le programme, puis l'envoie, en une
  seule action. Pour cela, l'étape 5 relit sa table une fois après un passage à « en attente ».

### 1. Noter ce que dit l'action

| Action | Effet sur l'état |
|---|---|
| Heure | Elle avance. Si la date change, toute la semaine se décale |
| Serveur de temps lu, ou sans réponse | L'heure et ses dates sont mises à jour |
| Échange fini | Dernier contact, rapport, causes, dernier envoi et programme pris en compte sont mis à jour. Les causes se cherchent avec le programme donné à cet échange |
| Échange échoué, ou plus de 2 minutes depuis son début | Dernier essai de la prise échoué, sauf si l'échec vient du serveur de temps. Une commande manuelle est abandonnée : elle ne doit pas partir une demi-heure après |
| Charge de la batterie | Notée, et comparée aux seuils |
| Enregistrement en flash raté | Noté au journal, et recommencé une seule fois avant de dormir |
| Prise mise en service | Son adresse remplace l'ancienne. Le dernier envoi, le dernier rapport et les causes de l'ancienne prise sont oubliés (`SRV-02`). Les réglages ne sont plus perdus |

La réponse d'un ancien échange est ignorée, grâce à son numéro.

### 2. Écran

| Est | Action | Devient |
|---|---|---|
| Verrouillé | Molette, dans n'importe quel sens, hors mode technique | Déverrouillé. Le geste n'a pas d'autre effet |
| Déverrouillé | « Verrouiller » dans la feuille, ou mode technique commencé | Verrouillé |
| Déverrouillé | 2 minutes sans geste | Verrouillé |

Le doigt levé compte comme un geste. Le doigt qui reste posé, non : il ne retarde pas la veille.

En v1, un mode technique passe par la console. Il laisse donc l'écran verrouillé, et le contrôleur ne dort pas.

- Aucun échange ne commence pendant ce mode. Un changement en attente part avec l'échange de la fin du mode.
- Un échange déjà en cours se termine, et la console attend sa fin avant d'agir.
- Un seul mode à la fois. Pendant que le WiFi de la prise est actif, la console refuse les autres : finir le second mode couperait ce WiFi.
- Le mode finit seul après 30 minutes sans commande. Le WiFi de la prise se coupe à la demande, ou après 30 minutes (`SRV-04`).
- L'échange de la fin du mode coupe ce WiFi. Après un redémarrage, le mode reprend pour le temps qui reste.

Après la v1, la saisie depuis un navigateur montre un QR code dans la feuille, écran déverrouillé. Pendant ce temps, le seul geste permis
est de fermer la feuille ([#30](https://github.com/psol/chaudavant/issues/30)).

### 3. Contrôle ouvert

| Est | Action | Condition | Devient |
|---|---|---|---|
| Aucun | Heure d'une plage touchée | Prise accessible | Cadran |
| Aucun | Molette vers le haut | | Feuille |
| Aucun, cadran | Échange du réveil fini | Prise commandée à la main, aucun problème | Feuille |
| Feuille | Molette vers le bas | | Aucun |
| Cadran | Délai écoulé sans toucher, ou toucher ailleurs | | Aucun |
| Cadran | Autre heure touchée | Prise accessible | Cadran sur cette heure |
| Cadran | Il va montrer une autre heure | | Cadran : cette heure est retenue, corrigée si besoin (`SAI-07`, `SAI-08`) |
| Cadran | Molette | | Cadran : elle est ignorée |
| Tous | Écran verrouillé | | Aucun |

- Quelle que soit la façon dont le cadran se ferme, l'heure réglée est gardée.
- Le délai est de 6 secondes, ou de 1 seconde si l'heure a été réglée par le doigt qui a ouvert le cadran, sans se lever. Un appui sur le
  cadran rétablit les 6 secondes.
- Il part du dernier toucher ou, s'il est plus tardif, du dernier « dessin terminé ». Le doigt posé le suspend.
- Si la feuille s'ouvre sous le doigt, le geste en cours n'a plus d'effet. Il faut lever le doigt.
- Si la prise devient inaccessible, le cadran déjà ouvert le reste. Le message s'affiche à sa fermeture.

### 4. Programme et jour choisi

| Action | Condition | Programme | Jour choisi |
|---|---|---|---|
| Nom d'une plage touché | Prise accessible, aucun contrôle ouvert | Choisit ou enlève la plage | Le jour affiché |
| Cadran ouvert | | | Le jour affiché |
| Cadran fermé | Heure différente | Change la plage | |
| « Annuler », « Rétablir » | Prise accessible, et l'action nommée à l'écran est bien la suivante | Revient ou avance d'une action | Le jour de cette action (`SAI-12`) |
| Jour touché | Cadran fermé, prise accessible | | Ce jour |
| La date change | | La semaine se décale. Plus rien à annuler | Il garde sa date : demain devient aujourd'hui. Aujourd'hui et automatique ne changent pas |
| Plage ajoutée, renommée ou retirée | | Change les plages. Plus rien à annuler | |
| Écran verrouillé | | Plus rien à annuler | Automatique |

Annuler l'heure d'une plage qui n'est pas choisie le jour affiché montre le premier jour où elle l'est. S'il n'y en a pas, le jour
affiché ne change pas.

Chaque action a un numéro, qui ne sert qu'une fois. L'écran le donne avec l'appui sur « Annuler » ou « Rétablir ». Un appui fait avant
que l'écran nomme l'action suivante porte encore l'ancien numéro : il est ignoré (`SAI-04`, `SAI-12`).

Le jour choisi ne redevient automatique qu'au verrouillage. Tout changement du programme demande un enregistrement en flash.

### 5. Échange avec la prise

Un échange lit la prise, la corrige s'il le faut et la relit. S'il faut aussi lire le serveur de temps, il commence par là. Il n'y en a
jamais deux à la fois.

| Est | Action | Condition | Devient |
|---|---|---|---|
| Tout sauf en cours | Réveil, « Réessayer », fin d'un mode technique | | En cours |
| Tout sauf en cours | « Allumer 1 h », « Éteindre » ou « Rallumer » | Prise accessible | En cours, avec la commande et les changements en attente |
| Aucun, confirmé | Programme changé | Prise accessible | En attente, 10 secondes |
| Aucun | 30 minutes depuis le début du dernier essai, réussi ou non | Cadran fermé | En cours |
| En attente | Programme changé, mais encore différent de celui du dernier échange réussi | | En attente, 10 secondes de plus |
| En attente | Programme revenu à celui du dernier échange réussi | | Aucun |
| En attente | Fin de l'attente, ou écran verrouillé | Cadran fermé | En cours |
| En cours | « Allumer 1 h », « Éteindre » ou « Rallumer » | Prise accessible | En cours. La commande est notée, sauf si cet échange fait déjà la même |
| En cours | Écran déverrouillé | | En cours : il compte comme celui du réveil |
| En cours | Fini | Commande notée | En cours : un nouvel échange, avec la commande et les changements |
| En cours | Fini | Programme changé entre-temps | En attente |
| En cours | Fini | Écran verrouillé, ou état inexpliqué | Aucun |
| En cours | Fini | Sinon | Confirmé, 10 secondes |
| En cours | Échoué | | Aucun |
| Confirmé | 10 secondes, cadran ouvert, ou écran verrouillé | | Aucun |

- **Qui fait quoi :** l'échange reçoit une copie du programme et du dernier envoi. Il compare avec `plug_check()`, corrige et relit. La
  fonction de transition juge ensuite le rapport final, avec le même programme.
- **Un changement annulé pendant l'attente,** par « Annuler » ou par un deuxième appui, ne laisse rien à envoyer. L'attente s'arrête sans
  échange. Sinon, l'écran montrerait « Synchronisation », puis « La prise répond », sans raison visible. Si un seul changement sur deux
  est annulé, l'autre part normalement.
- **Un double appui sur « Allumer 1 h »** ne lance pas deux échanges : le second vient avant que l'écran ait retiré le bouton.
- **Avant la première commande à la prise,** « correction commencée » demande de noter en flash qu'un envoi commence. L'échange attend que
  ce soit fait. Sinon, une coupure ressemblerait à une prise modifiée par quelqu'un d'autre. L'accord porte le numéro de l'échange, comme
  l'abandon.
- **La confirmation** dit « Prise allumée » ou « Prise éteinte » si l'échange a changé la sortie ou exécuté une commande manuelle, sinon
  « Enregistré » s'il a envoyé des tâches, sinon « La prise répond ».
- **« Réessayer »** lit aussi le serveur de temps, même si le dernier essai a moins d'une heure. Il n'impose l'état prévu que si l'état
  est inexpliqué : une prise allumée au bouton le reste.
- **Aucune prise mise en service :** l'échange lit seulement le serveur de temps, s'il est temps de le faire.
- **Heure inconnue :** l'échange lit d'abord le serveur de temps. Sans réponse, il échoue sans contacter la prise.
- **Après 2 minutes,** la transition demande d'abandonner l'échange. Le composant Bluetooth arrête toujours l'ancien avant d'en commencer
  un autre. Ses propres délais finissent normalement bien avant.
- Après un échec, un changement du programme n'est pas perdu : l'échange suivant compare et renvoie.
- Écran verrouillé, aucun échange et aucun mode technique : l'effet est d'endormir le contrôleur, avec l'heure du prochain réveil : le
  réveil périodique, ou celui de la nuit du [passage à l'heure d'été](design.md#passage-à-lheure-dété). Cet effet est rendu tant que ces
  conditions sont vraies. La boucle l'exécute une fois l'écran dessiné.

| Échec | Dans le même échange | Ensuite |
|---|---|---|
| La prise ne répond pas | 3 essais de connexion de suite, puis l'écran l'annonce | Un essai à chaque réveil, ou avec « Réessayer ». L'intervalle ne grandit pas |
| La liaison coupe pendant un envoi | La même règle : l'envoi reprend au début | Au réveil suivant |
| La relecture n'est pas conforme | Un second envoi complet, aussitôt | L'état est inexpliqué, et l'écran l'annonce |
| Le serveur de temps ne répond pas | Aucun | Au premier réveil après une heure |
| Commande manuelle non reçue | Comme la prise | Aucun : elle est abandonnée |

Le nombre d'essais et les délais se règlent avec la vraie prise, dans [#18](https://github.com/psol/chaudavant/issues/18).

### 6. Alertes

| Action | Effet |
|---|---|
| Écran déverrouillé | Tous les problèmes sont annoncés, aucun n'est ignoré |
| Geste, sauf « Réessayer » et le doigt levé | Le problème visible dans le bandeau est ignoré, lui seul. Le suivant prend sa place. Ceux qui attendaient un geste sont annoncés |
| Changement qui allume ou éteint la prise tout de suite | L'effet immédiat est à annoncer, jusqu'au geste suivant. Un geste fait cadran ouvert ne compte pas : l'annonce était cachée. « Annuler » non plus, si l'effet doit encore avoir lieu |
| Échange demandé par un geste, fini | Les problèmes trouvés sont annoncés |
| Problème résolu | Il est oublié |

Le bandeau montre, dans l'ordre, un problème bloquant, l'effet immédiat, puis les autres problèmes. L'effet passe avant eux, car il est
urgent et disparaît vite.

Un problème bloquant s'affiche toujours : on ne peut pas l'ignorer. Ce sont, dans l'ordre, l'heure inconnue, les réglages perdus, la prise
jamais mise en service et la prise inaccessible. Dans toutes ces tables, « prise accessible » veut dire qu'il n'y en a aucun.

## Options écartées

| Sujet | Écarté | Raison |
|---|---|---|
| Structure | Plusieurs machines à états qui s'envoient des actions, ou des « régions » de statechart | Leur ordre compterait, et il faudrait les synchroniser. On les lirait aussi comme des objets indépendants. Une seule fonction voit tout l'état et le change en une fois |
| Prise | Un domaine pour la prise, un autre pour l'échange | Ils changent ensemble : la fin d'un échange dit si la prise répond |
| Prise | Un état « inaccessible » | Il se déduit du dernier essai. Enregistré, il pourrait le contredire |
| Relecture non conforme | Attendre le réveil suivant pour réessayer | L'écran ne saurait pas quoi dire jusque-là, et il faudrait retenir ce premier échec |
| Alertes | Ignorer tous les problèmes d'un seul geste | La batterie faible cacherait toujours celui qui a un bouton |
| Alertes | Un état par problème | Doublon : le problème se calcule déjà. On garde seulement s'il a été annoncé ou ignoré |
| Affichage | Enregistrer le texte exact à afficher | Chaque transition devrait le mettre à jour, et les tests changeraient avec chaque mot |
| Affichage | Enregistrer l'énumération de ce qu'il faut afficher | Elle pourrait être en retard sur l'état. La recalculer à chaque dessin ne coûte presque rien |
| Affichage | Laisser l'écran choisir entre l'heure, le chat et un texte | La logique du produit finirait dans le dessin, en tests dispersés |
| Jour affiché | Le figer tant que le doigt est posé, ou dès le premier toucher | Il faudrait suivre la saisie, pour des cas presque irréels. Un jour choisi suffit |
| Feuille ouverte seule | Attendre que le doigt se lève, ou renoncer si l'utilisateur a commencé | Il faudrait mémoriser l'événement. « Synchronisation » prévient déjà que l'écran peut changer |
| Changement annulé pendant l'attente | Interroger quand même la prise | Remarqué à l'essai : l'écran annonce un échange alors que rien n'a changé |
| Molette pendant un réglage | Fermer le cadran et ouvrir la feuille | Un geste involontaire interromprait la saisie |
| Commande manuelle | Attendre la fin de la temporisation, ou l'envoyer dans un second échange | On attend un effet immédiat, et un seul échange suffit pour tout |
| Commande manuelle | La renvoyer après un échec | Le chauffage s'allumerait une demi-heure plus tard, sans personne |
| Nouveaux essais | Un intervalle qui grandit après chaque échec | Les réveils périodiques existent déjà. Les espacer retarderait la reprise sans économiser de réveil |
| Nom | « Réduction », ou « reducer » en français | Le mot vient de la fonction `reduce` de JavaScript. « Transition » est le terme général des machines à états |

## Les règles toujours vraies

Le test des [suites au hasard](testing.md#les-états-et-les-événements) les vérifie après chaque action.

1. Écran verrouillé : aucun contrôle ouvert, rien à annuler, et le toucher ne change rien.
2. Problème bloquant : aucun toucher ne change le programme, sauf fermer un cadran déjà ouvert.
3. Un changement est en attente, en cours d'envoi, retenu par un problème affiché, ou par un mode technique. Il n'est jamais oublié.
4. « Enregistré » ne s'affiche que si la prise contient les derniers choix.
5. Il n'y a jamais deux échanges à la fois.
6. Écran déverrouillé, un échange en cours se voit toujours, sauf sous le cadran.
7. Une heure réglée est gardée, quelle que soit la façon dont le cadran se ferme.
8. Toucher une plage ne change pas le jour affiché. Un jour choisi le reste jusqu'au verrouillage.
9. Une commande manuelle part tout de suite, ou à la fin de l'échange en cours. Jamais plus tard.
10. Sans geste, le contrôleur finit toujours par dormir, même si la prise ne répond jamais.

**Essai :** un modèle jetable de ces tables a joué 20 000 suites d'actions au hasard sans violer ces règles. Il a trouvé les quatre fautes
glissées exprès. Il ne joue ni les modes techniques, ni le démarrage, ni les seuils de la batterie, ni une correction de l'heure.
