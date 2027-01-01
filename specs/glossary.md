# Vocabulaire

Un mot a un seul sens dans tous les documents. La colonne « Dans le code » donne le nom
anglais à utiliser.

## Termes généraux

| Terme | Dans le code | Sens |
|---|---|---|
| Composant | component | Unité logique du logiciel, au sens d'ESP-IDF : un dossier sous `components/`. Jamais du matériel. |
| Élément matériel | hardware part | Tout ce qui est physique : carte, prise, alimentation, capteur, puce, diode, résistance. On préfère le nom exact quand il existe. |
| Carte | board | Un circuit prêt à l'emploi, comme le M5Paper ou le Metro. Pour la mémoire amovible, on écrit toujours « carte microSD ». Pour l'extinction du M5Paper, on écrit « contrôleur éteint ». |
| Firmware principal | | Le logiciel du contrôleur, celui du produit. |
| Firmware temporaire | | Un logiciel écrit pour valider un point technique ou fonctionnel. |
| Hôte | host | L'ordinateur qui exécute les tests sans matériel : session cloud ou GitHub. |
| Parcours | scenario | Une suite de gestes et d'attentes rejouée par un test, avec le résultat voulu. |
| Écran de référence | reference screen | L'image enregistrée d'un écran jugé correct. Un test y compare l'écran actuel. |
| Prise simulée | simulated plug | Un modèle de la prise, utilisé par les tests sur l'hôte. |

## Matériel

| Terme | Dans le code | Sens |
|---|---|---|
| Contrôleur | controller | Le M5Paper, avec lequel l'utilisateur programme la prise. |
| Prise | plug | La Shelly Plug M Gen3, qui allume et éteint l'appareil. |
| Appareil | appliance | Ce qui est branché sur la prise : chauffage, éclairage, machine. |
| Metro | metro | L'Adafruit Metro ESP32-S3, qui pilote le banc. |
| Banc | bench | Le montage qui teste le contrôleur et la prise sans intervention humaine. |

## Mot à éviter

« Module » : il désigne aussi bien du logiciel que du matériel, par exemple une puce ESP32
montée avec son antenne.

## Termes du produit

| Terme | Dans le code | Sens |
|---|---|---|
| Plage | slot | Un intervalle d'allumage qui porte un nom, comme « Tigre ». Les plages sont des variantes d'un même besoin : on les définit une fois, puis on choisit celle qui convient au jour. |
| Plage active | active slot | Une plage choisie pour un jour donné. |
| Union | union | L'ensemble des moments couverts par au moins une plage active. |
| Programme | program | Les plages définies par l'utilisateur, et celles qui sont actives chacun des sept jours. Il est gardé par le contrôleur. La programmation envoyée à la prise en est tirée. |
| Programmation | schedule | Les allumages et extinctions d'une journée, enregistrés dans la prise. |
| Repère | guideline | Une indication pour concevoir l'écran. Contrairement à un besoin, on peut s'en écarter avec une bonne raison. |
| Semainier | week | La rangée de sept petits anneaux en bas de l'écran, d'aujourd'hui aux six jours suivants. Toucher un jour l'affiche en grand. |
| Jour affiché | shown day | Le jour que montrent l'anneau et les plages autour (`AFF-11`). |
| Jour choisi | chosen day | Le jour que l'utilisateur a demandé d'afficher, ou « automatique » s'il n'a rien demandé. |
| Journée à envoyer | day to send | La journée que la prise doit contenir maintenant : aujourd'hui, puis demain une fois la dernière plage du jour finie (`AFF-11`). |
| Envoi du lendemain | next-day sending | L'envoi que le contrôleur fait seul une fois la programmation du jour exécutée, sans action de l'utilisateur. |
| Plage choisie | chosen slot | Sur l'écran, une plage active le jour affiché. |
| Anneau | ring | Le cercle de 12 heures qui montre les plages d'un jour (`AFF-10`). |
| Couloir | lane | La part d'épaisseur qu'occupe une plage quand plusieurs se chevauchent dans l'anneau. |
| Cadran | dial | Le contrôle à trois anneaux de chiffres qui règle une heure. |
| Action | action | Ce qui peut changer l'état d'application : un geste de l'utilisateur, l'horloge, la prise ou la fin d'un dessin. |
| Fonction de transition | transition | L'unique fonction qui calcule le nouvel état d'application, d'après l'état et une action. |
| Effet | effect | Ce que la fonction de transition demande d'exécuter ensuite, comme lancer un échange avec la prise. |
| Vue | view | Ce que l'écran doit montrer, calculé d'après l'état d'application. Le dessin la suit sans rien décider. |
| File d'actions | action queue | Le composant qui reçoit les actions des autres tâches et les livre à la boucle principale au rythme de l'écran. |
| Boucle principale | main loop | La tâche qui reçoit les actions, appelle la fonction de transition, exécute les effets et dessine l'écran. Seule à lire et à changer l'état d'application. |
| Zone à toucher | target | Une partie de l'écran qui réagit au toucher, avec l'action qu'elle donne. |
| Boîte aux lettres | mailbox | Une file d'une seule place, qui copie une donnée d'une tâche à l'autre. La nouvelle remplace l'ancienne. |
| Répétition | repeated action | Une action produite par un geste répétitif, comme une molette tenue ou un glissé. |
| Dessin terminé | drawn | L'action qui annonce que l'écran montre la nouvelle image. |
| Alerte | alert | Un message qui annonce un effet immédiat sur la prise, ou un problème (`AFF-14`). |
| Bandeau | message band | La partie basse de l'écran qui montre une alerte, avec au plus une action. MMD l'appelle « snackbar ». |
| Feuille | sheet | La partie de l'écran que la molette ouvre en bas, pour annuler, rétablir et commander la prise (`AFF-16`). MMD l'appelle « bottom sheet ». |
| Manuellement | manually | Se dit d'une prise dont l'état contredit la programmation après un geste, sur son bouton ou sur le contrôleur (`AFF-15`). |
| État inexpliqué | unexplained state | La programmation de la prise, son état ou son heure n'est pas ce que le contrôleur attend, sans qu'un geste l'explique (`EXE-06`). |
| Conflit d'heure | clock conflict | L'heure de la prise et celle du contrôleur diffèrent de plus de 60 secondes (`HOR-01`). |
| Journal | journal | Les lignes que le contrôleur écrit, une par événement, sur la carte microSD (`JRN-01`) et dans sa mémoire (`JRN-03`). Pour les messages techniques lus par USB, on écrit « journal série ». |
| Incident | incident | Une différence imprévue, une prise devenue inaccessible ou un redémarrage après une erreur. Il se reconnaît dans sa ligne du journal (`JRN-03`). |
| Bogue | bug | Une erreur dans la logique du contrôleur. Il ne peut pas la reconnaître lui-même : on l'analyse avec le journal (`JRN-01`). |
| Réveil | wake-up | Le passage du contrôleur de la veille profonde ou de l'extinction à la marche, quelle qu'en soit la cause. « Allumage » se dit de la prise. |
| Synchronisation | sync | L'échange où le contrôleur relit la prise, la compare à ce qu'il attend, puis corrige ou signale les différences (`EXE-08`). |
| Écran verrouillé | locked screen | L'écran quand le toucher est ignoré : contrôleur endormi, éteint, ou réveillé seul (`AFF-05`, `SAI-06`). |
| Réveil périodique | periodic wake-up | Le réveil du contrôleur à intervalle régulier, sans l'utilisateur, pour vérifier la prise et tenir le journal (`EXE-04`). |
| Mise en service | provisioning | Les étapes qui rendent une prise neuve utilisable par le contrôleur. |
| Bluetooth | ble | Toujours le Bluetooth Low Energy (BLE), jamais le Bluetooth classique. |
