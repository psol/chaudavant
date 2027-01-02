# Besoins

Ce que fait le produit, jamais comment. Les besoins d'affichage et d'interaction sont dans
[ux.md](ux.md).

## Format

Le format est une version réduite de Volere.

```markdown
### PLG-01 Titre court

Le comportement attendu, en une ou deux phrases.

**Justification :** pourquoi ce besoin existe.

**Critère de satisfaction :** la valeur, la tolérance ou le fait observable qui permet de
dire si le besoin est rempli. Une liste numérotée s'il y en a plusieurs.

**Vérification :** hôte, banc, humain, ou aucune avec la raison.
```

Une ligne vide sépare les éléments. Quand le critère contient plusieurs points à vérifier
séparément, une liste numérotée est plus lisible. Avec un seul point, une phrase suffit.

« Humain, une fois » veut dire qu'on ne recommence que si ce que décrit le besoin change, voir
[testing.md](testing.md#répartition).

Ces quatre éléments sont obligatoires. On peut en ajouter d'autres quand ils sont utiles,
par exemple **Note**, **Dépend de** ou **En conflit avec**.

Le respect de ce format est important : `tools/check_identifiers.py` lit ces fichiers pour
vérifier que chaque besoin testable sur l'hôte a un test. Un besoin mal mis en forme peut lui
échapper, et son test manquant aussi. Le script s'appuie sur :

- **Le titre.** Il est de niveau 3 et commence par l'identifiant : trois majuscules, un tiret,
  deux chiffres, une espace.
- **La vérification.** Le paragraphe commence par `**Vérification :**` et cite au moins un des
  mots hôte, banc, humain ou aucune. Le mot « hôte » rend le test obligatoire. On ne l'écrit
  donc pas pour dire qu'un besoin n'est pas testable sur l'hôte.
- **Le thème.** Il figure dans le tableau des thèmes du même fichier, entre accents graves.
- **Le retrait.** L'identifiant est dans la première colonne du tableau de
  [retired.md](retired.md), et son titre n'est plus ici ni dans `ux.md`.

Un bloc de code est ignoré : on n'y met que des exemples.

## Thèmes

Un thème figure dans un seul des deux fichiers, ici ou dans `ux.md`. `HYP` est réservé aux
hypothèses.

| Thème | Sujet |
|---|---|
| `PLG` | Plages |
| `EXE` | Exécution de la programmation |
| `HOR` | Heure |
| `SRV` | Mise en service |
| `SEC` | Sécurité |
| `NRJ` | Énergie |
| `JRN` | Journal |

## Périmètre de la v1

La v1 couvre tous les besoins numérotés, ici et dans `ux.md`, sauf `HOR-03`. Elle est terminée quand chaque
critère est vérifié et que le produit a servi une semaine en usage réel.

La [campagne de fiabilité](testing.md#campagne-de-fiabilité) vient ensuite. Les fonctions repoussées
sont dans [Après la v1](#après-la-v1).

## Besoins

### PLG-01 Définition d'une plage

Une plage a un nom et un seul intervalle d'allumage, compris dans une journée.

**Justification :** choisir une plage suffit pour choisir un réglage de la prise.

**Critère de satisfaction :**

1. Le début et la fin se règlent de 5 en 5 minutes, de 0:00 à 24:00.
2. La fin d'une plage suit toujours son début.
3. Une plage dure au moins 15 minutes (`SAI-08`).

**Vérification :** hôte.

**Notes :**

- Ces règles portent sur la plage enregistrée. Pendant la saisie, ce n'est pas une erreur à signaler :
  l'écran déplace les heures pour les respecter, voir `SAI-07` dans [ux.md](ux.md).
- Le nom se saisit comme le réseau WiFi, voir [design.md](design.md#saisie-des-textes-et-mise-en-service).

### PLG-02 Plusieurs plages le même jour

Plusieurs plages peuvent être actives le même jour. La prise est allumée sur leur union.

**Justification :** deux personnes d'un même foyer peuvent avoir des horaires différents. Le
contrôleur calcule l'union plus vite que l'utilisateur.

**Critère de satisfaction :** avec 9:00–10:00, 9:30–11:00 et 18:00–19:00, la prise est allumée
de 9:00 à 11:00 et de 18:00 à 19:00, sans autre changement d'état.

**Vérification :** hôte.

### PLG-03 Continuité à minuit

Deux plages qui se touchent à minuit s'enchaînent sans coupure.

**Justification :** une plage ne dépasse pas minuit, mais un besoin peut le faire.

**Critère de satisfaction :** avec 22:00–24:00 un jour et 0:00–1:00 le lendemain, la prise
reste allumée de 22:00 à 1:00, sans extinction à minuit.

**Vérification :** hôte, avec la [prise simulée](testing.md#la-prise-simulée), banc pour la vraie prise.

### PLG-04 Modification d'une plage

Modifier une plage change tous les jours où elle est active.

**Justification :** l'affichage reste le reflet fiable de l'activité de la prise.

**Critère de satisfaction :** si le début d'une plage active sur deux jours passe de 14:00 à
14:15, la prise s'allume à 14:15 ces deux jours.

**Vérification :** hôte.

### PLG-05 Conservation des plages

Les plages et les choix de l'utilisateur survivent à une extinction du contrôleur, à une
batterie vide et à une mise à jour du firmware.

**Justification :** ressaisir ses plages est la corvée que le produit doit éviter.

**Critère de satisfaction :** les plages et les choix sont identiques avant et après :

1. une extinction du contrôleur ;
2. une batterie vide ;
3. une mise à jour du firmware.

**Vérification :** hôte pour l'enregistrement et la relecture, y compris des données écrites par une version précédente ou
coupées en cours d'écriture. Banc pour la mémoire flash du contrôleur.

### PLG-06 Ajout et retrait d'une plage

L'utilisateur peut ajouter une plage, la renommer ou la retirer.

**Justification :** les besoins changent avec les saisons et les appareils.

**Critère de satisfaction :**

1. On peut avoir jusqu'à cinq plages (`REP-01`). Une sixième est refusée, et les autres ne changent pas.
2. Une plage ajoutée n'est active aucun jour.
3. Une plage retirée disparaît de tous les jours.
4. Renommer une plage ne change ni ses heures, ni les jours où elle est active.
5. Deux plages n'ont jamais le même nom. L'ajout ou le renommage est refusé, et rien ne change.

**Vérification :** hôte.

**Note :** c'est une opération rare. Elle ne se fait pas à l'écran, voir
[design.md](design.md#saisie-des-textes-et-mise-en-service).

### PLG-07 Au moins deux plages

Le contrôleur, même neuf, a toujours au moins deux plages.

**Justification :** avec une seule plage, il n'y a rien à choisir, et l'application n'a pas de sens.

**Critère de satisfaction :**

1. Un contrôleur neuf a trois plages d'exemple. L'une est active chaque jour, les deux autres non. Elles se règlent, se renomment et se
   retirent comme les autres.
2. S'il ne reste que deux plages, en retirer une est refusé, et rien ne change.

**Vérification :** hôte.

**Note :** les plages d'exemple portent des noms de chat, comme le logo : Félix, de 7:00 à 8:00, active, Caramel, de 10:30 à 11:30, et
Moustache, de 14:00 à 18:00. Elles ne se chevauchent pas et ne passent pas midi : l'écran reste simple, et montre déjà le matin et
l'après-midi.

### EXE-01 Exécution sans le contrôleur

Une fois programmée, la prise s'allume et s'éteint seule, sans intervention du contrôleur.

**Justification :** le contrôleur fonctionne sur batterie et sera moins éprouvé qu'une prise
du commerce. Sa panne ne doit pas laisser un chauffage allumé.

**Critère de satisfaction :** le contrôleur est éteint juste après la programmation. La prise
exécute quand même tous les allumages et toutes les extinctions des 24 heures suivantes.

**Vérification :** hôte, avec la [prise simulée](testing.md#la-prise-simulée) : une fois programmée, elle ne reçoit plus rien
pendant 24 heures. Banc pour la vraie prise.

### EXE-02 Précision

La prise change d'état à l'heure prévue, à une minute près.

**Justification :** pour un chauffage ou une lampe, un écart de quelques secondes n'a aucun
effet pratique.

**Critère de satisfaction :** l'écart entre l'heure prévue et le changement d'état mesuré ne
dépasse jamais 60 secondes, en avance ou en retard.

**Exception :** la prise doit changer de journée à minuit si la dernière plage finit après le dernier réveil de la soirée. Le contrôleur le
fait au premier réveil qui suit (`AFF-11`). D'ici là, l'allumage de la nouvelle journée peut être en retard, et celui de la journée finie peut
se répéter. Avancer un réveil à minuit pour ce cas rare compliquerait le produit. Deux plages qui se touchent à minuit
s'enchaînent quand même (`PLG-03`), sauf dans [un cas](design.md#limites-acceptées).

**Vérification :** banc.

### EXE-03 Programmation d'un seul jour

La prise contient la programmation d'une seule journée. Le contrôleur la remplace chaque
jour. S'il n'y arrive pas, par exemple avec une batterie vide, la prise répète la même
journée.

**Justification :** si le contrôleur tombe en panne, on sait ce que fait la prise : elle
exécute la programmation restée affichée à l'écran. L'écran eInk garde cet affichage même en panne : on voit donc
encore à quelles heures la prise s'allumera. Avec plusieurs jours d'avance, on ne saurait pas où elle en est.

**Critère de satisfaction :**

1. Contrôleur éteint, la prise s'allume et s'éteint aux mêmes heures trois jours de suite.
2. Après un remplacement, aucun allumage ni aucune extinction de l'ancienne programmation
   n'est exécuté.
3. Une journée envoyée la veille ne s'exécute pas avant son jour. Avec 8:00–9:00 mercredi et 14:00–15:00 jeudi, jeudi est
   envoyé mercredi avant 10:00, et la prise reste éteinte mercredi à 14:00.

**Vérification :** hôte, avec la [prise simulée](testing.md#la-prise-simulée), banc pour la vraie prise, avec des jours
simulés en avançant son heure.

**Note :** la répétition a des [limites acceptées](design.md#limites-acceptées).

### EXE-04 Réveil périodique

Le contrôleur se réveille seul, à intervalle régulier, pour vérifier la prise et tenir le journal.
Les autres besoins renvoient ici pour le délai.

**Justification :** personne ne regarde le contrôleur en permanence. Un seul réveil pour toutes les
tâches économise la batterie, et le délai se règle à un seul endroit.

**Critère de satisfaction :**

1. Sans utilisation, deux réveils sont espacés de 30 minutes au plus.
2. À chaque réveil périodique, le contrôleur se synchronise avec la prise (`EXE-08`) et tient le journal (`JRN-01`).
3. S'il reste réveillé, deux synchronisations sont espacées de 30 minutes au plus.

**Vérification :** hôte pour la date du prochain réveil et ce que le contrôleur y fait, banc pour le réveil lui-même.

### EXE-05 Commande manuelle

L'utilisateur peut allumer ou éteindre la prise depuis le contrôleur. La programmation ne change pas.

- **Allumée** en dehors des plages, elle le reste une heure. Si une plage commence pendant cette heure, la prise suit de nouveau la
  programmation.
- **Rallumée** pendant une plage, elle suit de nouveau la programmation, donc elle s'éteint à l'extinction prévue.
- **Éteinte,** elle le reste jusqu'au prochain allumage prévu.

**Justification :** un besoin imprévu ne mérite pas de modifier une plage. Limiter l'allumage à une heure évite de laisser un
chauffage allumé par oubli.

**Critère de satisfaction :**

Soit les plages 9:00–10:00, 9:30–11:00 et 18:00–19:00, actives aujourd'hui. La prise doit donc être allumée de 9:00 à 11:00 et de
18:00 à 19:00 (`PLG-02`). Chaque critère part de cette situation, sans autre commande que celles qu'il cite.

1. Allumée à 13:00, la prise s'éteint à 14:00, même si le contrôleur est éteint entre-temps.
2. Allumée à 17:30, elle reste allumée jusqu'à 19:00, sans coupure à 18:30.
3. Allumée à 13:00 puis éteinte à 13:20, elle reste éteinte jusqu'à 18:00.
4. Éteinte à 9:15, elle reste éteinte jusqu'à 18:00. La plage qui commence à 9:30 ne la rallume pas.
5. Éteinte à 9:15 puis rallumée à 9:20, elle s'éteint à 11:00.

**Vérification :** hôte, avec la [prise simulée](testing.md#la-prise-simulée), banc pour la vraie prise.

**Note :** la durée d'une heure est à confirmer à l'usage. L'affichage est décrit dans `AFF-15`.

### EXE-06 État inexpliqué

Le contrôleur reconnaît que la programmation de la prise, son état ou son heure diffère de ce qu'il attend. S'il en connaît la
cause, il termine son travail sans rien demander. Sinon, il signale un problème et ne corrige rien de lui-même.

**Justification :** la prise exécute ce qu'elle contient, pas ce que l'utilisateur a choisi. Sans ce diagnostic, l'écart
passerait inaperçu. Reprendre un envoi interrompu ne demande aucune décision. Mais corriger en silence un écart sans cause
connue cacherait une erreur, peut-être dans la logique du contrôleur.

**Critère de satisfaction :** le contrôleur diagnostique un état inexpliqué dans chacun de ces cas :

1. Les allumages et les extinctions programmés dans la prise ne sont pas ceux du jour dans le contrôleur.
2. La prise est allumée alors qu'elle devrait être éteinte, ou l'inverse, sauf si cela vient de son bouton ou d'une commande
   manuelle du contrôleur (`AFF-15`).
3. L'heure de la prise s'écarte de celle du contrôleur de plus que la tolérance d'`EXE-02`.

Il réagit ensuite selon la cause :

4. Un envoi interrompu reprend à la synchronisation suivante (`EXE-08`).
5. Si la prise contient encore la dernière programmation envoyée, alors que le jour a changé, il la remplace par celle du jour
   et le note au journal. Par exemple, la batterie du contrôleur est restée vide trois jours.
6. Après le passage à l'heure d'été, il remet la prise à l'heure et dans l'état prévu.
7. Une coupure de courant suit `EXE-07`, une heure différente suit `HOR-01`. Dans tous les cas de cause connue,
   l'écran montre la correction en cours (`AFF-17`), mais ne signale pas de problème.
8. Dans tous les autres cas, l'écran signale le problème (`AFF-04`), et la prise ne reçoit aucun ordre du contrôleur tant que
   l'utilisateur ne le demande pas. La seule exception est l'envoi normal de la journée suivante (`AFF-11`).
9. « Réessayer », ou un changement qui concerne la journée que la prise contient, renvoie toute la programmation et remet la
   prise dans l'état prévu.

**Vérification :** hôte pour la comparaison et la réaction à chaque cause, avec la [prise simulée](testing.md#la-prise-simulée).
Banc pour la lecture de la prise.

**Notes :**

- Une erreur dans la logique du contrôleur ne se détecte pas toujours, et ne se corrige pas d'elle-même. Le journal
  (`JRN-01`, `JRN-03`) permet d'en chercher la cause après coup.
- Les causes connues sont dans [design.md](design.md#contrôle-de-la-prise).
- « Du jour » désigne la journée que la prise doit contenir (`EXE-03`) : celle du lendemain, une fois envoyée.

### EXE-07 Reprise après une coupure de courant

Quand le courant revient, la prise reprend la programmation sans l'aide de l'utilisateur.

**Justification :** la panne est finie, et l'utilisateur n'a rien à décider. Mais une prise éteinte au bouton l'a été exprès.

**Critère de satisfaction :** une plage va de 8:00 à 10:00, et le contrôleur est à portée. La prise reprend à la
première synchronisation (`EXE-08`) après le retour du courant.

1. Le courant est coupé à 8:30 et revient à 8:40. La prise se rallume au plus tard à 9:10, au réveil
   périodique (`EXE-04`), et s'éteint à 10:00. Si l'utilisateur réveille le contrôleur à 8:42, elle se rallume aussitôt.
2. Le courant est coupé à 7:00 et revient à 7:10. La prise s'allume à 8:00.
3. La prise est éteinte au bouton à 8:15, et le contrôleur l'a constaté avant la coupure de 8:30. Elle reste éteinte
   (`AFF-15`).
4. Tant qu'elle ne connaît pas l'heure, la prise n'exécute aucun allumage programmé.
5. L'écran ne signale un problème que si la prise est inaccessible (`AFF-04`).

**Vérification :** hôte, avec la [prise simulée](testing.md#la-prise-simulée), banc pour la vraie prise.

**Note :** si le contrôleur n'a pas constaté l'appui avant la coupure, la prise se rallume : le redémarrage a effacé la trace de
cet appui.

### EXE-08 Synchronisation à chaque réveil

Chaque fois que le contrôleur se réveille, il compare la prise à ce qu'il attend. Il corrige ou signale les différences.

**Justification :** celui qui réveille le contrôleur, par exemple après une panne de courant, veut savoir tout de suite où en est la
prise. Attendre le réveil périodique lui montrerait un écran faux.

**Critère de satisfaction :**

1. La synchronisation est la même à tous les réveils, quelle que soit leur cause : horloge, utilisateur ou autre.
2. Elle commence dès le réveil, sans autre geste.
3. Un changement de l'utilisateur, après sa temporisation (`SAI-03`), et « Réessayer » (`AFF-04`) déclenchent aussi une synchronisation.
4. Le contrôleur relit l'heure, la programmation et l'état de la prise. Chaque résultat a sa suite :

| Résultat | Suite |
|---|---|
| Tout est conforme | Rien à faire, rien à signaler |
| Différence à corriger : la journée a changé (`AFF-11`), l'utilisateur a fait un changement, ou l'écart a une cause connue (`EXE-06`, `EXE-07`, `HOR-01`) | Le contrôleur corrige, et l'écran le montre (`AFF-17`) |
| Différence acceptée : prise allumée ou éteinte à la main | Le contrôleur ne corrige pas, et l'écran le dit si c'est l'utilisateur qui l'a réveillé (`AFF-15`) |
| Différence sans cause connue | L'écran signale un problème (`EXE-06`, `AFF-04`) |
| La prise ne répond pas | L'écran signale un problème (`AFF-04`) |

**Vérification :** hôte, avec la [prise simulée](testing.md#la-prise-simulée), chaque résultat pour chaque sorte de réveil. Banc pour les
réveils eux-mêmes.

### HOR-01 Horloges à l'heure

Le contrôleur et la prise restent à l'heure sans intervention de l'utilisateur.

**Justification :** une dérive s'accumule. À 20 secondes par jour, l'écart atteint plus de
deux minutes en une semaine et dix minutes en un mois.

**Critère de satisfaction :** après 30 jours sans réglage manuel, `EXE-02` est toujours
respecté, et l'horloge du contrôleur est à moins de 60 secondes de l'heure exacte.

**En cas de conflit d'heure :** les deux horloges n'ont jamais exactement la même heure. Il y a conflit quand l'écart dépasse la
tolérance d'`EXE-02`, soit 60 secondes.

1. Le contrôleur lit d'abord l'heure exacte à une source extérieure. L'horloge qui se trompe est corrigée, que ce soit celle
   de la prise ou celle du contrôleur.
2. Si cette source ne répond pas, il ne touche pas à l'heure de la prise, et l'écran indique que l'heure n'est pas
   vérifiée (`AFF-04`).
3. Si la prise n'a plus d'heure, il lui donne la sienne, même non vérifiée.
4. Un écart de 60 secondes ou moins est normal : l'écran n'en dit rien.

**Vérification :** hôte pour la correction, sur 30 jours simulés avec des horloges qui dérivent. Banc pour les vraies
horloges, avec une dérive provoquée pour ne pas attendre 30 jours.

**Note :** avec deux horloges qui se contredisent, on ne sait pas laquelle se trompe. Il en faut une troisième. La solution est
dans [design.md](design.md#heure-fournie-par-un-serveur-de-temps).

### HOR-02 Heure d'été et heure d'hiver

Le passage à l'heure d'été ou d'hiver est automatique. Une plage garde son heure locale.

**Justification :** évite les erreurs et un réglage deux fois par an.

**Critère de satisfaction :** une plage de 14:00 à 15:00, active la veille et le jour du
changement, allume la prise à 14:00, heure locale, ces deux jours. À vérifier dans les
deux sens.

**Vérification :** hôte pour le calcul, banc pour la prise.

**Note :** aucun comportement n'est garanti pour une plage qui touche l'heure supprimée ou
répétée cette nuit-là.

### HOR-03 Choix du fuseau horaire

L'utilisateur choisit son fuseau horaire, au même endroit que l'accès au réseau WiFi et au serveur de temps.

**Justification :** un serveur de temps donne l'heure universelle. Il ne connaît ni le fuseau, ni l'heure d'été ou d'hiver
(`HOR-02`).

**Critère de satisfaction :** après un changement de fuseau, sans nouveau firmware :

1. l'heure affichée est l'heure locale du nouveau fuseau ;
2. une plage de 14:00 à 15:00 allume la prise à 14:00 dans ce fuseau.

**Vérification :** hôte pour le calcul, banc pour la prise.

**Note :** ce besoin vient après la v1. D'ici là, le fuseau est fixe.

### SRV-01 Sans application

L'usage quotidien ne demande pas d'application sur téléphone ou de compte en ligne. La prise se
met en service depuis le contrôleur, dans un mode dédié.

**Justification :** c'est l'essence du projet, pas de téléphone au coucher. Le produit ne doit
pas non plus dépendre d'une application que son éditeur peut retirer.

**Critère de satisfaction :**

1. Choisir une plage, la modifier et vérifier la programmation se font sans téléphone ni compte en
   ligne.
2. Après la mise en service depuis le contrôleur, la prise exécute une première programmation.

**Vérification :** hôte pour le premier point, avec un parcours sans réseau. Banc pour le second : la console USB se pilote
par un script.

**Note :** la mise en service et une mise à jour du firmware de la prise peuvent demander un ordinateur ou un navigateur, voir
`SRV-04`.

### SRV-02 Remplacement de la prise

La même procédure sert à remplacer la prise.

**Justification :** une panne de la prise ne doit pas obliger à tout recommencer.

**Critère de satisfaction :**

1. La nouvelle prise exécute les plages et les choix déjà enregistrés, sans nouvelle saisie.
2. Le contrôleur ne pilote plus l'ancienne prise.

**Vérification :** hôte, avec deux [prises simulées](testing.md#la-prise-simulée), banc pour la vraie prise.

### SRV-04 Mode de mise en service

Dans un mode dédié du contrôleur, l'utilisateur peut mettre en service une prise, activer temporairement le WiFi de la prise
puis le couper.

**Justification :** les opérations rares sur la prise sont réunies au même endroit, hors de l'usage
quotidien. Les plus complexes, comme la mise à jour de son firmware, se font par le WiFi. Le risque
vient d'un accès ouvert en permanence, pas d'un accès de quelques minutes.

**Critère de satisfaction :**

1. L'utilisateur voit l'étape en cours, puis si la mise en service a réussi ou échoué.
2. À la fin de la mise en service, la prise est à l'heure, le contrôleur la pilote et `SEC-01` est
   respecté.
3. Le WiFi de la prise s'active dans ce mode, qui indique qu'il est actif.
4. La programmation continue de s'exécuter pendant que le WiFi est actif.
5. Le WiFi se coupe à la demande, ou de lui-même après 30 minutes au plus.
6. Une fois le WiFi coupé, le contrôleur pilote de nouveau la prise et `SEC-01` est respecté.

**Vérification :** hôte pour les étapes annoncées, leur ordre et la coupure après 30 minutes, avec la
[prise simulée](testing.md#la-prise-simulée). Banc pour la vraie prise. Humain, une fois, pour la clarté des messages.

**Note :** l'accès à ce mode est dans [design.md](design.md#saisie-des-textes-et-mise-en-service).

### SEC-01 Prise absente du réseau WiFi

En usage normal, la prise n'est ni connectée à un réseau WiFi, ni visible comme point
d'accès.

**Justification :** la prise reçoit peu de mises à jour. Sur le réseau local, elle serait un
point d'attaque permanent. Son propre point d'accès serait à portée des voisins.

**Critère de satisfaction :** après la mise en service, puis après une coupure de courant :

1. la prise n'apparaît pas dans une recherche des réseaux WiFi ;
2. sa configuration indique que ses connexions WiFi et son point d'accès sont désactivés.

**Vérification :** hôte pour la configuration envoyée puis relue, avec la [prise simulée](testing.md#la-prise-simulée). Banc
pour la recherche des réseaux WiFi et la coupure de courant.

**Note :** le WiFi peut être activé quelques minutes pour une opération précise, voir `SRV-04`.

### SEC-02 Pas de connexion entrante

Le contrôleur refuse toute connexion entrante en WiFi, sauf dans un mode dédié que
l'utilisateur active et que l'écran signale.

**Justification :** le contrôleur est moins sécurisé qu'un produit du commerce.

**Critère de satisfaction :** hors de ce mode, un balayage des ports du contrôleur connecté au
WiFi n'en trouve aucun d'ouvert.

**Vérification :** banc.

**Notes :**

- Aucun mode de ce type n'existe en v1 : le contrôleur refuse donc toujours. Le premier
  prévu est la saisie depuis un navigateur, voir [Après la v1](#après-la-v1).
- Une connexion sortante, par exemple vers un serveur de temps, reste permise.

### SEC-03 Aucun mot de passe exposé

Aucun mot de passe ne figure dans le dépôt, le firmware, S3 ou les journaux.

**Justification :** le dépôt est public, et un journal ou un firmware se partage facilement.

**Critère de satisfaction :** un mot de passe d'essai, saisi dans le contrôleur, est
introuvable dans le firmware livré, le journal série et la carte microSD.

**Vérification :** hôte pour le journal série et le journal microSD, banc pour le firmware livré et la vraie carte. Le dépôt
est contrôlé avant chaque envoi.

**Note :** le mot de passe peut être enregistré non chiffré dans la mémoire du contrôleur. Le
risque, limité à un accès physique, est accepté.

### NRJ-01 Autonomie

La batterie du contrôleur se recharge rarement.

**Justification :** charger une batterie est une corvée.

**Critère de satisfaction :** au moins 30 jours entre deux charges, avec un choix de plage par
jour et le journal actif.

**Vérification :** banc, par une mesure de consommation sur 24 heures, ramenée à la capacité de la batterie. Ensuite, hôte
pour le nombre de réveils, de dessins et de connexions d'une journée type, qui ne doit pas dépasser celui de la journée
mesurée.

### NRJ-02 Batterie faible signalée à temps

Le contrôleur signale que sa batterie est faible assez tôt pour qu'on la recharge avant qu'il ne s'arrête.

**Justification :** un contrôleur qui ne peut plus se réveiller ne modifie plus la programmation. La prise répète alors
la même journée (`EXE-03`), sans que rien ne le signale. Avec 30 jours entre deux charges (`NRJ-01`), on n'y pense pas.

**Critère de satisfaction :**

1. Après le début de l'alerte, le contrôleur continue à se réveiller et à programmer la prise pendant un délai suffisant
   pour réagir. Ce délai et le niveau de batterie qui le garantit seront fixés au banc.
2. L'alerte apparaît au plus tard au réveil périodique (`EXE-04`) qui suit, même si personne n'utilise le contrôleur.
3. Elle ne clignote pas : une petite variation de la mesure ne la retire pas.

L'affichage est décrit dans `AFF-04`.

**Vérification :** hôte pour le moment de l'alerte et sa stabilité, avec des mesures de batterie simulées. Banc pour le délai
qui reste, par une décharge complète, accélérée pour tenir en une journée.

### JRN-01 Journal sur microSD

Si une carte microSD est présente, le contrôleur y tient un journal détaillé.

**Justification :** permettre une analyse après coup, par exemple de la température de la
pièce ou d'un allumage manqué. Une erreur dans la logique du contrôleur ne se comprend qu'ainsi : il ne peut pas la
reconnaître lui-même.

**Critère de satisfaction :**

1. À chaque réveil périodique (`EXE-04`), une ligne donne la date, l'heure, la température et la
   charge de la batterie.
2. Chaque envoi à la prise, chaque erreur et chaque correction d'horloge ajoute une ligne.
3. Chaque synchronisation (`EXE-08`), même sans différence, note ce que le contrôleur attendait, ce qu'il a lu, ce qu'il a décidé et
   pourquoi. Cela comprend l'heure, la programmation, l'état et l'origine du dernier ordre.
4. À partir du seul journal, on retrouve la cause d'un écart provoqué dans un essai.
5. Le journal s'ouvre dans un tableur.
6. Quand la carte est pleine, les lignes les plus anciennes laissent la place aux nouvelles. Le contrôleur n'efface que son
   propre journal.
7. Sans carte microSD, le reste du produit fonctionne normalement.

**Vérification :** hôte pour les lignes écrites, le format et une carte absente ou pleine. Banc pour la vraie
carte.

### JRN-03 Dernières lignes du journal sans carte

Le contrôleur garde lui-même les dernières lignes de son journal, avec ou sans carte microSD.

**Justification :** un problème rare arrive souvent le jour où il n'y a pas de carte. Le but est de trouver les bogues du contrôleur, par
exemple une synchronisation mal jugée. Il ne peut pas les reconnaître lui-même : il faut donc toutes les lignes, pas seulement les
incidents.

**Critère de satisfaction :**

1. Les lignes gardées sont les mêmes que sur la carte (`JRN-01`), qu'elles signalent un incident ou non.
2. Un incident se reconnaît dans sa ligne. C'est l'un de ces cas :
   - une synchronisation (`EXE-08`) trouve une différence imprévue, corrigée ou non : cause connue ou inconnue (`EXE-06`), coupure de
     courant (`EXE-07`) ou conflit d'heure (`HOR-01`) ;
   - la prise devient inaccessible (`AFF-04`) ;
   - le firmware redémarre à cause d'une erreur.
3. Les lignes survivent à une extinction, à une batterie vide et à un plantage. Une coupure pendant une écriture ne perd que la ligne en
   cours.
4. En usage normal, la dernière semaine au moins est gardée. Avant chaque écriture, le contrôleur vérifie que la ligne tient dans la place
   réservée. Sinon, il efface d'abord les jours les plus anciens.
5. Le journal ne prend jamais la place des plages ni des réglages.
6. L'utilisateur peut lire toutes les lignes, ou seulement les incidents, sans carte microSD et sans ouvrir le boîtier.

**Vérification :** hôte pour ce qui est gardé et effacé, banc pour la mémoire du contrôleur.

**Notes :**

- Ne sont pas des incidents : le passage au jour suivant (`AFF-11`), un changement de l'utilisateur et une prise commandée à la
  main (`AFF-15`). Ils sont prévus.
- Pour un problème qui dure plus d'une semaine, on met une carte microSD.
- La façon de lire ces lignes est dans [design.md](design.md#saisie-des-textes-et-mise-en-service).

## Après la v1

Des idées à reprendre, sans identifiant. Aucune n'est un besoin.

- **Campagne de fiabilité.** Sept jours d'essais sur le banc, avec des pannes provoquées. Elle
  décide si le contrôleur peut corriger seul un écart sans cause connue, voir
  [design.md](design.md#contrôle-de-la-prise).
- **Préchauffage.** Pour un chauffage : quelques minutes avant l'heure, si la pièce est trop
  froide, l'allumage est avancé.
- **Lever et coucher du soleil.** Pour un éclairage : l'extinction du matin et l'allumage du
  soir suivent la lumière du jour.
- **Type d'appareil.** Chauffage, éclairage ou générique. Il ne sert qu'aux deux idées
  précédentes.
- **Allumage anticipé.** Le contrôleur avance un allumage en réponse à un capteur ou à un autre
  événement extérieur. Le préchauffage en est un exemple.
- **Saisie depuis un navigateur.** Le contrôleur ouvre un réseau WiFi et affiche un QR code, depuis la
  [feuille](screen_design.md#la-feuille).
  Elle remplace la console USB. Ce qu'elle permet est listé dans
  [design.md](design.md#saisie-des-textes-et-mise-en-service).
- **Télécommande de l'appareil.** Un émetteur infrarouge ou 433 MHz (M5Stack U002, U114) donne
  des ordres à l'appareil une fois la prise allumée.
- **Multi-prises.** Le contrôleur peut contrôler plusieurs prises. L'interaction reste à trouver : la molette sert maintenant à
  la [feuille](screen_design.md#la-feuille).

## Hors périmètre

- **Thermostat.** Le produit agit sur des horaires. Il ne maintient pas une température.
