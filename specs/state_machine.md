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
| Fonction de transition | reducer | L'unique fonction qui calcule le nouvel état. Elle est pure |
| Vue | selector | Ce que l'écran doit montrer, calculé d'après l'état |
| Effet | effect | Ce que la boucle principale doit exécuter ensuite : lancer un échange, enregistrer en flash, endormir le contrôleur |

**La fonction de transition ne place jamais d'action dans la file.** Seul l'extérieur le fait. Une suite passe donc par un effet : elle
rend « lancer l'échange », la boucle le lance, et la tâche Bluetooth dépose plus tard l'action « échange fini ».

**Une action est traitée jusqu'au bout avant la suivante.** L'écran se dessine ensuite : personne ne voit un état à moitié changé.

**Aucune mémoire partagée.** Une seule tâche lit et change l'état. Le toucher, le Bluetooth et le WiFi tournent dans d'autres tâches :

- vers l'état, elles déposent une action dans la file, seule structure partagée, donc protégée par un verrou ;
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
| Prise | Mise en service ou non. Dernier contact et résultat du dernier essai. Dernier rapport lu, dernier envoi. Commande manuelle demandée. Échange : aucun, en attente, en cours, confirmé |
| Batterie | Charge. Faible ou non : les deux seuils diffèrent, donc cela ne se déduit pas de la charge |
| Programme | Plages, choix des sept jours. Actions à annuler et à rétablir |
| Contrôle ouvert | Aucun, cadran ou feuille |
| Alertes | Problèmes déjà annoncés, problèmes ignorés |
| Mode technique | Aucun, saisie des plages, mise en service, WiFi de la prise actif et jusqu'à quand |

| Valeur calculée | Se déduit de |
|---|---|
| Jour affiché | Le jour choisi. S'il est automatique, la journée que contient la prise, ou aujourd'hui si elle est passée |
| Heure vérifiée ou non | La dernière lecture réussie du serveur |
| Prise inaccessible, et depuis quand | Le résultat du dernier essai, le dernier contact |
| Prise allumée ou éteinte maintenant | Le dernier rapport, la programmation et l'heure : la prise change seule entre deux lectures |
| « Manuellement » (`AFF-15`) | Cet état comparé à la programmation, et l'origine du dernier ordre |
| « Modifié » | Les choix comparés à ce que la prise contient |
| « La prise va s'allumer » (`SAI-11`) | L'état prévu maintenant, selon les choix et selon ce que la prise contient |

**Deux temps différents :** le serveur de temps peut corriger l'heure d'un coup. Une durée de 2 ou 10 secondes se compte donc sur un
compteur qui ne recule jamais, pas sur l'heure affichée.

## La vue

L'écran ne reçoit pas l'état. Il reçoit la vue, qui ne contient que des réponses :

| Champ | Valeurs |
|---|---|
| Centre de l'anneau | Rien, heure, heure non vérifiée, prise avec trois points, prise cochée, chat « Problème », logo |
| Texte du centre | Aucun, « Modifié », « Synchronisation… », « Enregistré », « La prise répond », « Prise allumée », « Prise éteinte », la cause d'un problème |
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

**Sources :** [Redux](https://redux.js.org/recipes/computingderiveddata) recommande un état minimal et des valeurs calculées à part.
[Android](https://developer.android.com/topic/architecture/ui-layer/stateholders) prépare l'état de l'écran hors de l'interface.
[Martin Fowler](https://www.martinfowler.com/eaaDev/PresentationModel.html) appelle cette partie « Presentation Model ». Pages connues par
des extraits de recherche.

## Les actions

| Source | Actions |
|---|---|
| Toucher | Nom d'une plage, heure, cadran, jour, bouton, ailleurs, doigt levé |
| Molette | Haut, bas |
| Horloge | L'heure, chaque minute et à chaque échéance |
| Serveur de temps | Lu, ou sans réponse |
| Échange avec la prise | Correction commencée, fini avec le rapport, échoué. Chacune porte le numéro de l'échange |
| Contrôleur | Réveillé par la molette ou par l'horloge, charge de la batterie, dessin terminé, enregistrement en flash raté |
| Console | Plage ajoutée, renommée ou retirée. Mode technique commencé ou fini |

## Au démarrage

Contrôleur éteint, la mémoire est perdue. L'état se reconstruit donc à chaque réveil :

- **Relus en flash :** le programme, le dernier contact avec la prise, le dernier envoi, un envoi commencé, une extinction à la main, une
  première relecture non conforme, les dates du serveur de temps.
- **Lus sur le matériel :** l'heure, la charge de la batterie.
- **Toujours au départ :** jour choisi automatique, aucun contrôle ouvert, rien à annuler, aucun problème ignoré.
- **Selon la cause du réveil :** l'écran est déverrouillé si c'est la molette, verrouillé si c'est l'horloge. Un échange commence.

## Les transitions

La fonction suit toujours ces étapes, dans cet ordre. Ce qui n'est pas dans ces tables ne change rien.

### 1. Noter ce que dit l'action

| Action | Effet sur l'état |
|---|---|
| Heure | Elle avance. Si la date change, toute la semaine se décale |
| Serveur de temps lu, ou sans réponse | L'heure et ses dates sont mises à jour |
| Échange fini | Dernier contact, rapport et dernier envoi mis à jour |
| Échange échoué, ou plus de 2 minutes sans réponse | Dernier essai échoué. Une commande manuelle est abandonnée : elle ne doit pas partir une demi-heure après |
| Charge de la batterie | Notée, et comparée aux seuils |
| Enregistrement en flash raté | Noté au journal, et recommencé avant de dormir |

La réponse d'un ancien échange est ignorée, grâce à son numéro.

### 2. Écran

| Est | Action | Devient |
|---|---|---|
| Verrouillé | Molette, dans n'importe quel sens, hors mode technique | Déverrouillé. Le geste n'a pas d'autre effet |
| Déverrouillé | « Verrouiller » dans la feuille, ou mode technique commencé | Verrouillé |
| Déverrouillé | 2 minutes sans geste | Verrouillé |

En v1, un mode technique passe par la console. Il laisse donc l'écran verrouillé. Le contrôleur ne dort pas et ne lance pas d'échange avant la fin de ce mode. Le WiFi de
la prise se coupe à la demande, ou après 30 minutes (`SRV-04`).

Après la v1, la saisie depuis un navigateur montre un QR code dans la feuille, écran déverrouillé. Pendant ce temps, le seul geste permis
est de fermer la feuille ([#30](https://github.com/psol/chaudavant/issues/30)).

### 3. Contrôle ouvert

| Est | Action | Condition | Devient |
|---|---|---|---|
| Aucun | Heure d'une plage touchée | Prise accessible | Cadran |
| Aucun | Molette vers le haut | | Feuille |
| Aucun, cadran | Échange du réveil fini | Prise commandée à la main, aucun problème | Feuille |
| Feuille | Molette vers le bas | | Aucun |
| Cadran | 2 secondes sans toucher, ou toucher ailleurs | | Aucun |
| Cadran | Autre heure touchée | Prise accessible | Cadran sur cette heure |
| Cadran | Molette | | Cadran : elle est ignorée |
| Tous | Écran verrouillé | | Aucun |

- Quelle que soit la façon dont le cadran se ferme, l'heure réglée est gardée.
- Si la feuille s'ouvre sous le doigt, le geste en cours n'a plus d'effet. Il faut lever le doigt.
- Si la prise devient inaccessible, le cadran déjà ouvert le reste. Le message s'affiche à sa fermeture.

### 4. Programme et jour choisi

| Action | Condition | Programme | Jour choisi |
|---|---|---|---|
| Nom d'une plage touché | Prise accessible, aucun contrôle ouvert | Choisit ou enlève la plage | Le jour affiché |
| Cadran ouvert | | | Le jour affiché |
| Cadran fermé | Heure différente | Change la plage | |
| « Annuler », « Rétablir » | Prise accessible | Revient ou avance d'une action | Le jour de cette action (`SAI-12`) |
| Jour touché | Cadran fermé, prise accessible | | Ce jour |
| La date change | | La semaine se décale. Plus rien à annuler | Il garde sa date : demain devient aujourd'hui. Aujourd'hui et automatique ne changent pas |
| Plage ajoutée, renommée ou retirée | | Change les plages. Plus rien à annuler | |
| Écran verrouillé | | Plus rien à annuler | Automatique |

Le jour choisi ne redevient automatique qu'au verrouillage. Tout changement du programme demande un enregistrement en flash.

### 5. Échange avec la prise

Un échange lit la prise, la corrige s'il le faut et la relit. S'il faut aussi lire le serveur de temps, il commence par là. Il n'y en a
jamais deux à la fois.

| Est | Action | Condition | Devient |
|---|---|---|---|
| Tout sauf en cours | Réveil, « Réessayer », fin d'un mode technique | | En cours |
| Tout sauf en cours | « Allumer 1 h », « Éteindre » ou « Rallumer » | Prise accessible | En cours, avec la commande et les changements en attente |
| Aucun, confirmé | Programme changé | Prise accessible | En attente, 10 secondes |
| Aucun | 30 minutes depuis la dernière synchronisation | Cadran fermé | En cours |
| En attente | Programme changé | | En attente, 10 secondes de plus |
| En attente | Fin de l'attente, ou écran verrouillé | Cadran fermé | En cours |
| En cours | « Allumer 1 h », « Éteindre » ou « Rallumer » | | En cours. La commande part juste après |
| En cours | Écran déverrouillé | | En cours : il compte comme celui du réveil |
| En cours | Fini | Programme changé entre-temps | En attente |
| En cours | Fini | Écran verrouillé, ou problème trouvé | Aucun |
| En cours | Fini | Sinon | Confirmé, 10 secondes |
| En cours | Échoué | | Aucun |
| Confirmé | 10 secondes, cadran ouvert, ou écran verrouillé | | Aucun |

- Une prise jamais mise en service n'a pas d'échange. Elle s'affiche comme un problème bloquant.
- Heure inconnue, l'échange lit d'abord le serveur de temps. Sans réponse, il échoue sans contacter la prise.
- Après un échec, un changement du programme n'est pas perdu : l'échange suivant compare et renvoie.
- Écran verrouillé, aucun échange et aucun mode technique : l'effet est d'endormir le contrôleur, avec l'heure du prochain réveil.

| Échec | Dans le même échange | Ensuite |
|---|---|---|
| La prise ne répond pas | 3 essais de connexion de suite, puis l'écran l'annonce | Un essai à chaque réveil, ou avec « Réessayer ». L'intervalle ne grandit pas |
| La liaison coupe pendant un envoi | La même règle : l'envoi reprend au début | Au réveil suivant |
| La relecture n'est pas conforme | Aucun | Au réveil suivant. Au second échec, l'écran l'annonce |
| Le serveur de temps ne répond pas | Aucun | Au premier réveil après une heure |
| Commande manuelle non reçue | Comme la prise | Aucun : elle est abandonnée |

Le nombre d'essais et les délais se règlent avec la vraie prise, dans [#18](https://github.com/psol/chaudavant/issues/18).

### 6. Alertes

| Action | Effet |
|---|---|
| Écran déverrouillé | Tous les problèmes sont annoncés, aucun n'est ignoré |
| Geste, sauf « Réessayer » | Les problèmes du bandeau visible sont ignorés, puis ceux qui attendaient un geste sont annoncés |
| Échange demandé par un geste, fini | Les problèmes trouvés sont annoncés |
| Problème résolu | Il est oublié |

Un problème bloquant s'affiche toujours : on ne peut pas l'ignorer. Ce sont, dans l'ordre, l'heure inconnue, la prise jamais mise en
service et la prise inaccessible. Dans toutes ces tables, « prise accessible » veut dire qu'il n'y en a aucun.

## Options écartées

| Sujet | Écarté | Raison |
|---|---|---|
| Structure | Plusieurs machines à états qui s'envoient des actions, ou des « régions » de statechart | Leur ordre compterait, et il faudrait les synchroniser. On les lirait aussi comme des objets indépendants. Une seule fonction voit tout l'état et le change en une fois |
| Prise | Un domaine pour la prise, un autre pour l'échange | Ils changent ensemble : la fin d'un échange dit si la prise répond |
| Prise | Un état « inaccessible » | Il se déduit du dernier essai. Enregistré, il pourrait le contredire |
| Alertes | Un état par problème | Doublon : le problème se calcule déjà. On garde seulement s'il a été annoncé ou ignoré |
| Affichage | Enregistrer le texte exact à afficher | Chaque transition devrait le mettre à jour, et les tests changeraient avec chaque mot |
| Affichage | Enregistrer l'énumération de ce qu'il faut afficher | Elle pourrait être en retard sur l'état. La recalculer à chaque dessin ne coûte presque rien |
| Affichage | Laisser l'écran choisir entre l'heure, le chat et un texte | La logique du produit finirait dans le dessin, en tests dispersés |
| Jour affiché | Le figer tant que le doigt est posé, ou dès le premier toucher | Il faudrait suivre la saisie, pour des cas presque irréels. Un jour choisi suffit |
| Feuille ouverte seule | Attendre que le doigt se lève, ou renoncer si l'utilisateur a commencé | Il faudrait mémoriser l'événement. « Synchronisation… » prévient déjà que l'écran peut changer |
| Molette pendant un réglage | Fermer le cadran et ouvrir la feuille | Un geste involontaire interromprait la saisie |
| Commande manuelle | Attendre la fin de la temporisation, ou l'envoyer dans un second échange | On attend un effet immédiat, et un seul échange suffit pour tout |
| Commande manuelle | La renvoyer après un échec | Le chauffage s'allumerait une demi-heure plus tard, sans personne |
| Nouveaux essais | Un intervalle qui grandit après chaque échec | Les réveils périodiques existent déjà. Les espacer retarderait la reprise sans économiser de réveil |
| Nom | « Réduction », ou « reducer » en français | Le mot vient de la fonction `reduce` de JavaScript. « Transition » est le terme général des machines à états |

## Les règles toujours vraies

Le test des [suites au hasard](testing.md#les-états-et-les-événements) les vérifie après chaque action.

1. Écran verrouillé : aucun contrôle ouvert, rien à annuler, et le toucher ne change rien.
2. Problème bloquant : aucun toucher ne change le programme, sauf fermer un cadran déjà ouvert.
3. Un changement est en attente, en cours d'envoi, ou retenu par un problème affiché. Il n'est jamais oublié.
4. « Enregistré » ne s'affiche que si la prise contient les derniers choix.
5. Il n'y a jamais deux échanges à la fois.
6. Écran déverrouillé, un échange en cours se voit toujours, sauf sous le cadran.
7. Une heure réglée est gardée, quelle que soit la façon dont le cadran se ferme.
8. Toucher une plage ne change pas le jour affiché. Un jour choisi le reste jusqu'au verrouillage.
9. Une commande manuelle part tout de suite, ou à la fin de l'échange en cours. Jamais plus tard.
10. Sans geste, le contrôleur finit toujours par dormir, même si la prise ne répond jamais.

**Essai :** un modèle jetable de ces tables a joué 20 000 suites d'actions au hasard sans violer ces règles. Il a trouvé les quatre fautes
glissées exprès. Il ne joue ni les modes techniques, ni le démarrage, ni les seuils de la batterie, ni une correction de l'heure.
