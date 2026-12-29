# Identifiants retirés

Un identifiant de cette liste n'est jamais réutilisé, ni cité dans le code ou les tests.

| Identifiant | Libellé d'origine | Date | Raison ou conclusion | Remplacé par |
|---|---|---|---|---|
| `SEC-04` | Prise réservée au contrôleur | 2026-12-29 | Le risque qu'un voisin commande la prise en Bluetooth est jugé faible, vu la portée. S'en passer évite l'appairage, reporté après la v1, voir [design.md](design.md#bluetooth-entre-le-contrôleur-et-la-prise). | |
| `AFF-07` | Barre de 24 heures | 2026-12-29 | Une barre par plage permet mal de les comparer, une seule barre rend les plages courtes illisibles. La fin reste maintenant visible. | `AFF-10` |
| `HYP-01` | Semainier | 2026-12-29 | Essayée sur le M5Paper, avec une zone de modification à part. Abandonnée : les heures se règlent là où elles s'affichent. | `AFF-02` |
| `HYP-02` | Plages seules | 2026-12-29 | Essayée sur le M5Paper. Abandonnée quand l'anneau et la semaine ont été retenus. | `AFF-02` |
| `HYP-03` | Semainier avec modification directe | 2026-12-29 | Retenue, avec un seul jour en grand et l'anneau. Les heures se règlent là où elles s'affichent. | `AFF-10`, `AFF-02` |
