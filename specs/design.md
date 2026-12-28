# Conception

La solution du moment. Elle évolue avec le produit. Les règles stables sont dans
[development.md](development.md).

## Format

```markdown
### Titre de la décision

Ce qui est décidé, et pourquoi.

**Écarté :** l'option, et sa raison en une ou deux phrases.
```

## Matériel

Les éléments matériels et le rôle de chacun. À décrire.

## Composants

L'organisation logique du logiciel. À décrire.

## Décisions

### État d'application unique

L'état affiché ou enregistré est réuni dans une seule structure, modifiée par des actions,
sur le principe de Redux. On peut ainsi le dessiner, le sauver avant la veille, l'annuler et
le tester d'un bloc.

**Écarté :** des états locaux et un composant qui en compose une vue. Il faudrait garantir que
toutes les lectures datent du même instant.

**Sources :** des outils d'interface embarquée séparent aussi l'état de l'affichage, comme
[TouchGFX](https://support.touchgfx.com/docs/development/ui-development/software-architecture/screen-definition-and-mvp)
et [LVGL](https://lvgl.io/docs/open/main-modules/data_binding/overview). Pages connues par des
extraits de recherche, pas encore lues en entier.
