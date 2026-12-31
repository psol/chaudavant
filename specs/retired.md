# Identifiants retirés

Un identifiant de cette liste n'est jamais réutilisé, ni cité dans le code ou les tests.

| Identifiant | Libellé d'origine | Date | Raison ou conclusion | Remplacé par |
|---|---|---|---|---|
| `SEC-04` | Prise réservée au contrôleur | 2026-12-29 | Le risque qu'un voisin commande la prise en Bluetooth est jugé faible, vu la portée. S'en passer évite l'appairage, reporté après la v1, voir [design.md](design.md#bluetooth-entre-le-contrôleur-et-la-prise). | |
| `AFF-07` | Barre de 24 heures | 2026-12-29 | Une barre par plage permet mal de les comparer, une seule barre rend les plages courtes illisibles. La fin reste maintenant visible. | `AFF-10` |
| `HYP-01` | Semainier | 2026-12-29 | Essayée sur le M5Paper, avec une zone de modification à part. Abandonnée : les heures se règlent là où elles s'affichent. | `AFF-02` |
| `HYP-02` | Plages seules | 2026-12-29 | Essayée sur le M5Paper. Abandonnée quand l'anneau et le semainier ont été retenus. | `AFF-02` |
| `HYP-03` | Semainier avec modification directe | 2026-12-29 | Retenue, avec un seul jour en grand et l'anneau. Les heures se règlent là où elles s'affichent. | `AFF-10`, `AFF-02` |
| `AFF-06` | Écran à jour pendant une plage | 2026-12-29 | Montrer que la prise est allumée n'est pas utile : l'anneau montre les plages, et l'appareil est proche. Une [thèse sur les thermostats](https://carleton.scholaris.ca/server/api/core/bitstreams/d53e6b05-1153-4ec0-bd6a-5ecdecdb31f3/content) (p. 42 à 44) va dans ce sens : on sait que le chauffage marche surtout par le bruit et la chaleur. Limite : elle porte surtout sur des chaudières à air pulsé. | |
| `HYP-11` | Aujourd'hui modifiable | 2026-12-29 | Retenue en discussion, sans essai : un tableau de bord se modifie sur place. | `SAI-09` |
| `HYP-12` | À partir de demain seulement | 2026-12-29 | Écartée au profit de `HYP-11`. | `SAI-09` |
| `HYP-04` | Contrôles existants | 2026-12-29 | Confirmée : Curve Dial, avec un effet Vernier, convient. Il n'est pas retenu, car le cadran est plus rapide et suit la logique de l'anneau, voir [time_control_trials.md](time_control_trials.md). | `SAI-10` |
| `HYP-05` | Contrôles conçus pour l'eInk | 2026-12-29 | Confirmée et retenue : le cadran à trois anneaux. | `SAI-10` |
| `HYP-06` | Toucher et molette combinés | 2026-12-29 | Écartée : plus lente pour les grands écarts. La molette sert maintenant à la feuille. | `SAI-10` |
| `HYP-07` | Bouton de la prise | 2026-12-30 | Tranchée en discussion et sur dessins, sans essai. Écrire l'état ne suffit pas : l'écran propose aussi d'éteindre ou de rallumer. Le texte n'est plus en haut à droite, mais dans le bandeau. | `AFF-15` |
| `HYP-09` | Plage en cours protégée | 2026-12-30 | Écartée en discussion, sans essai : avec le semainier, bloquer une plage en cours empêcherait de préparer les autres jours. | `SAI-11` |
| `HYP-10` | Plage en cours modifiable | 2026-12-30 | Retenue en discussion et sur dessins, sans essai avec la prise. Le changement s'applique tout de suite, et l'écran l'annonce. | `SAI-11` |
| `AFF-08` | Message en bas de l'écran | 2026-12-30 | Le bandeau confirmait aussi les réglages ordinaires. Essayé sur le M5Paper : très énervant, et l'écran montre déjà le changement. Il est réservé aux effets immédiats et aux problèmes. | `AFF-14` |
| `AFF-13` | Prise commandée au bouton | 2026-12-30 | Le contrôleur peut maintenant commander la prise aussi. Le bandeau est remplacé par la feuille. | `AFF-15` |
| `SRV-03` | Écran de mise en service | 2026-12-30 | La mise en service demande de la saisie : elle passe par la console USB en v1, puis par un navigateur. | `SRV-04` |
| `HYP-13` | Pile d'écrans | 2026-12-30 | Écartée en discussion, puis sur le M5Paper : la molette ouvre une feuille sur le même écran. | `AFF-16` |
| `AFF-12` | Confirmation de la prise | 2026-12-31 | La synchronisation du réveil était silencieuse. Son résultat change pourtant l'écran quelques secondes plus tard, sans explication. L'écran montre maintenant chaque échange. | `AFF-17` |
| `JRN-02` | Incidents gardés sans carte | 2026-12-31 | Une liste d'incidents ne suffit pas pour chercher un bogue du contrôleur : il y manque ce qui précède, et les erreurs qu'il ne voit pas. | `JRN-03` |
