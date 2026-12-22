# Roguelike Survival

Roguelike survival low poly pour Unreal Engine 5 (C++). Vagues infinies, un boss toutes les 5 vagues, la partie s'arrête à la mort du héros.

![Combat en forêt](Docs/foret.png)
![Les dix héros, avec skins, accessoires et évolutions](Docs/heros.png)

Ces images sont produites par `Tests/Preview.cpp`, un petit moteur de rendu qui affiche les vraies scènes du jeu sans Unreal. L'éclairage dans Unreal sera un peu différent.

## Lancer le jeu

Il faut Unreal Engine 5 (projet associé à la 5.7) et un compilateur C++ (Visual Studio 2022 avec « Développement de jeux en C++ », ou Xcode).

1. Double-cliquer sur `RoguelikeSurvival.uproject` et accepter de compiler le module. Pour une autre version 5.x : clic droit > *Switch Unreal Engine version*.
2. Cliquer sur *Play*. Il n'y a aucune carte à ouvrir : décor, lumière, modèles et interface sont créés par le code.

| Action | Clavier | Manette |
|---|---|---|
| Se déplacer | ZQSD, WASD ou flèches | Stick gauche |
| Ruée (invulnérable un instant) | Espace | A / Croix |
| Pause | P ou Échap (Échap arrête le jeu dans l'éditeur) | Start |

Les attaques sont automatiques. Les menus se jouent à la souris.

## Contenu et règles

- **10 héros**, chacun avec une arme ou un sort unique, 10 skins et un arbre de compétences. Ils gagnent des niveaux en éliminant des monstres et évoluent seuls tous les 20 niveaux (5 évolutions, 100 niveaux). L'arme unique suit l'évolution du héros.
- **20 armes et sorts communs**, 100 niveaux et 5 évolutions différentes. Ils gagnent de l'expérience sur les monstres qu'ils éliminent, et restent bloqués aux niveaux 20, 40, 60 et 80 tant que le forgeron ne les a pas fait évoluer contre de l'or et des ressources.
- **Le forgeron** est au menu, et apparaît dans l'arène après chaque boss.
- **10 mondes**, 5 monstres et 3 boss par monde, **240 ressources** toutes différentes et toutes utiles à une évolution.
- **Drop** : chaque tirage donne une seule ressource, commune (75 %), rare (20 %) ou ultra rare (5 %), plus de l'or. Un monstre fait 1 tirage, un boss 10.
- **En partie** : jusqu'à 4 armes ou sorts communs en plus de l'arme unique, choisis entre les vagues. Des bénédictions, valables pour la partie, complètent les choix.
- **Boutique** : 30 accessoires (tête, dos, bijou), visibles sur le héros.
- **Mode créatif** : mondes illimités, pose libre des décors du jeu, 5 monstres et 3 boss maximum. On choisit les ressources, mais chaque emplacement n'accepte que sa rareté, ce qui garde les taux fixes. Ces mondes rapportent expérience, or et ressources, sans compter pour les déblocages.

Seuls Aldric, son premier skin (comme celui de chaque héros) et la Forêt d'Émeraude sont offerts. Toutes les autres conditions sont affichées en jeu avec leur progression.

## Organisation

| Dossier | Rôle |
|---|---|
| `Content/Data/*.json` | Tout le contenu : héros, armes, mondes, ressources, accessoires, textes. Modifiable sans recompiler. |
| `Source/RoguelikeSurvival/Rules` | Règles, combat, progression, sauvegarde et modèles low poly, en C++ standard sans dépendance à Unreal. |
| `Source/RoguelikeSurvival/Game` | Couche Unreal : affichage, caméra, entrées, sauvegarde sur disque. |
| `Source/RoguelikeSurvival/UI` | Interface Slate. |
| `Tests` | Tests des règles, simulateur d'équilibrage, aperçus. |

Les données sont contrôlées au chargement (nombre de héros, unicité des ressources, coûts, conditions...). Les erreurs apparaissent dans l'*Output Log*, catégorie `LogSurvival`.

## Tester sans Unreal

```bash
cmake -S Tests -B Tests/build && cmake --build Tests/build -j && ctest --test-dir Tests/build --output-on-failure
```

`Tests/build/balance 60` simule 60 parties avec un joueur automatique, utile après un changement de données. `Tests/build/preview heroes sortie.ppm` génère un aperçu.
