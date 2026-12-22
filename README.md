# Polybraves

Roguelike survival low poly pour Unreal Engine 5 (C++). Vagues infinies, un boss toutes les 5 vagues, la partie s'arrête à la mort du héros.

Le projet, le module et la sauvegarde gardent leur nom technique `RoguelikeSurvival`.

![Menu principal](Docs/menu.png)
![Combat en forêt](Docs/combat.png)
![Le forgeron](Docs/forgeron.png)
![Les boss](Docs/boss.png)

Ces images sont produites par `Tests/Preview.cpp`, un petit moteur de rendu qui affiche les vrais écrans et les vraies scènes du jeu sans Unreal. L'éclairage dans Unreal sera un peu différent. D'autres aperçus sont dans `Docs/`.

## Lancer le jeu

Il faut Unreal Engine 5 (projet associé à la 5.7) et un compilateur C++ (Visual Studio 2022 avec « Développement de jeux en C++ », ou Xcode).

1. Double-cliquer sur `RoguelikeSurvival.uproject` et accepter de compiler le module. Pour une autre version 5.x : clic droit > *Switch Unreal Engine version*.
2. Cliquer sur *Play*. Il n'y a aucune carte à ouvrir : décor, lumière, modèles et interface sont créés par le code.

Tout le jeu se joue au choix à la manette, au clavier ou à la souris, menus et mode créatif compris. Les aides à l'écran suivent le dernier appareil utilisé.

| Action | Manette | Clavier |
|---|---|---|
| Se déplacer, parcourir les menus | Stick gauche ou croix | ZQSD, WASD ou flèches |
| Valider | A | Entrée (ou clic) |
| Retour | B | Échap |
| Ruée (invulnérable un instant) | A | Espace |
| Parler au forgeron, passer à la vague suivante | A, Y | Entrée, R |
| Changer d'onglet, de monde ou de décor | LB / RB | C / V |
| Action secondaire (terrain, réinitialiser...) | X | F |
| Pause, lancer la partie | Start | P |
| Faire défiler | Stick droit | Molette |

Les attaques sont automatiques. Un clavier à l'écran permet de nommer mondes et créatures sans quitter la manette.

- Unreal reconnaît d'office les manettes Xbox et compatibles XInput. Une manette PlayStation passe par Steam (*Entrée Steam*) ou un outil équivalent.
- Dans l'éditeur Unreal, Échap arrête l'aperçu : utiliser le bouton « Retour » à l'écran, ou lancer en *Standalone Game*.

## Contenu et règles

- **10 héros**, chacun avec une arme ou un sort unique, 10 skins et un arbre de compétences. Ils gagnent des niveaux en éliminant des monstres et évoluent seuls tous les 20 niveaux (5 évolutions, 100 niveaux). L'arme unique suit l'évolution du héros.
- **20 armes et sorts communs**, 100 niveaux et 5 évolutions différentes. Ils gagnent de l'expérience sur les monstres qu'ils éliminent, et restent bloqués aux niveaux 20, 40, 60 et 80 tant que le forgeron ne les a pas fait évoluer contre de l'or et des ressources.
- **Le forgeron** est au menu, et apparaît dans l'arène après chaque boss.
- **10 mondes**, 5 monstres et 3 boss par monde, **240 ressources** toutes différentes et toutes utiles à une évolution.
- **Drop** : chaque tirage donne une seule ressource, commune (75 %), rare (20 %) ou ultra rare (5 %), plus de l'or. Un monstre fait 1 tirage, un boss 10.
- **En partie** : jusqu'à 4 armes ou sorts communs en plus de l'arme unique, choisis entre les vagues. Des bénédictions, valables pour la partie, complètent les choix.
- **Boutique** : 30 accessoires (tête, dos, bijou), visibles sur le héros.
- **Mode créatif** : mondes illimités, pose libre des décors du jeu, 5 monstres et 3 boss maximum. On choisit les ressources, mais chaque emplacement n'accepte que sa rareté, ce qui garde les taux fixes. Ces mondes rapportent expérience, or et ressources, sans compter pour les déblocages.
- **Sons et musiques** : 13 morceaux (un par monde, un pour les boss, le menu et le mode créatif) et 42 bruitages. Volumes réglables dans *Options* et dans la pause.
- **Qualité graphique** : *Fluide* (sans ombres, scène 3D à 70 % de la résolution), *Équilibrée* ou *Élevée*, dans *Options*. Le choix ne s'applique pas dans l'éditeur Unreal, qui garde ses propres réglages.

Seuls Aldric, son premier skin (comme celui de chaque héros) et la Forêt d'Émeraude sont offerts. Toutes les autres conditions sont affichées en jeu avec leur progression.

## Organisation

| Dossier | Rôle |
|---|---|
| `Content/Data/*.json` | Tout le contenu : héros, armes, mondes, ressources, accessoires, textes. Modifiable sans recompiler. |
| `Source/RoguelikeSurvival/Rules` | Règles, combat, progression, sauvegarde, modèles low poly, icônes, sons, écrans et navigation, en C++ standard sans dépendance à Unreal. |
| `Source/RoguelikeSurvival/Game` | Couche Unreal : affichage 3D, caméra, manette, clavier, souris, sauvegarde sur disque. |
| `Source/RoguelikeSurvival/UI` | Dessin de l'interface avec Slate. |
| `Tests` | Tests des règles et de l'interface, simulateur d'équilibrage, aperçus. |

Chaque icône est rendue pendant le jeu à partir du modèle 3D de l'objet (`RsIcons`) : ajouter une arme, une ressource ou un monstre dans les données suffit pour avoir son image partout.

Sons et musiques sont aussi calculés par le code (`RsAudio`), sans fichier audio. Les partitions y sont écrites en toutes lettres (tempo, gamme, instruments, accords, mélodie) et se modifient facilement. Chaque morceau est calculé en tâche de fond en moins d'une seconde environ, juste avant d'être joué.

Les données sont contrôlées au chargement (nombre de héros, unicité des ressources, coûts, conditions...). Les erreurs apparaissent dans l'*Output Log*, catégorie `LogSurvival`.

## Performances

- Chaque modèle devient un maillage statique partagé (`ALowPolyStage`) : Unreal regroupe tous ses exemplaires. Garder peu de couleurs par modèle, chacune coûte un appel de dessin.
- Les modèles d'un monde sont préparés pendant le choix des premières cartes, et l'interface regroupe ce qui ne se chevauche pas (`rs::ui::Layers`).
- `Tests/build/bench 45` mesure la logique jusqu'à la vague 45 et compte les dessins. Dans Unreal, `stat unit` et `stat scenerendering` donnent le reste.
- Pour juger la vitesse réelle, tester en *Standalone Game* ou en version packagée *Shipping* : l'éditeur est nettement plus lent.

## Tester sans Unreal

```bash
cmake -S Tests -B Tests/build && cmake --build Tests/build -j && ctest --test-dir Tests/build --output-on-failure
```

`Tests/build/balance 60` simule 60 parties avec un joueur automatique, utile après un changement de données. `Tests/build/preview heroes sortie.ppm` génère un aperçu, `Tests/build/preview ui:forge sortie.ppm` celui d'un écran (à terminer avec `Tests/compose.py`).
