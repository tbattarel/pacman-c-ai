# Pacman AI — Projet Langage C (1A Info / ENSSAT)

L'objectif est de coder le « cerveau » de Pacman dans [`player.c`](player.c) en implémentant la fonction [`pacman()`](player.c#L166), appelée à chaque tour par le moteur de jeu fourni ([`pacman.o`](pacman.o)).

Au lieu d'un déplacement aléatoire, l'IA modélise le labyrinthe (y compris les téléportations sur les bords) sous forme de graphes et s'appuie sur plusieurs **parcours en largeur (BFS)** ainsi que sur une **analyse topologique en 2-core** pour chasser, fuir, éviter les impasses ou explorer efficacement.

**Dépôt GitLab :** [https://gitlab.enssat.fr/tbattarel/pacman_c](https://gitlab.enssat.fr/tbattarel/pacman_c)

---

## Structure du projet

| Fichier / Dossier | Rôle |
| --- | --- |
| [`player.c`](player.c) | Code de l'IA (`pacman()` et toutes les fonctions auxiliaires `static`) |
| [`player.h`](player.h) | Prototype de `pacman()` imposé par le moteur |
| [`pacman_dec.h`](pacman_dec.h) | Constantes ASCII de la carte (`WALL`, `DOOR`, `VIRGIN_PATH`, `ENERGY`, fantômes...) et variable `DEBUG` |
| [`pacman_def.h`](pacman_def.h) | Définition du type `direction` (`NORTH`, `EAST`, `SOUTH`, `WEST`) |
| [`pacman.o`](pacman.o) | Moteur du jeu compilé (gère l'affichage, les fantômes, les collisions et le score) |
| [`CMakeLists.txt`](CMakeLists.txt) | Configuration CMake pour compiler l'exécutable `pacman` (utile sous CLion) |
| [`levels/`](levels) | Cartes de test : `level1.map`, `level2.map`, `level3.map` |
| [`Doxyfile`](Doxyfile) & [`docs/`](docs/html/index.html) | Configuration et documentation web générée avec Doxygen |

---

## Dépendances entre les modules et les données

À chaque appel de `pacman()`, l'IA reconstruit l'état courant à partir de la matrice `map` avant de déléguer le choix de direction à une fonction spécialisée. Le schéma ci-dessous résume **qui dépend de quoi** dans [`player.c`](player.c) :

```mermaid
flowchart LR
    MAP["Matrice ASCII map + paramètres du tour"]

    OBJ["object_coordinates()"]
    WMAP["create_weight_map() ('.'=10, 'O'=1)"]
    GHOST["compute_ghost_distances() (BFS multi-sources)"]
    DEAD["create_dead_end_map() (élagage 2-core)"]
    DOT["compute_dot_distances() (BFS cibles)"]

    NEXT["get_next_position() (tunnels modulo)"]
    WALK["is_walkable() (ni WALL ni DOOR)"]
    DEG["count_walkable_neighbors() (degré 0..4)"]
    OPP["is_opposite_direction() (lastdirection)"]
    GRID["create_int_grid() / free_int_grid()"]

    BFS["run_pacman_bfs() (BFS 1 source + marge D_F)"]

    CHASE["find_chase_direction()"]
    EXPLORE["find_explore_direction()"]
    ESCAPE["find_escape_direction()"]
    DEC{"Cascade de décision dans pacman()"}

    MAP --> OBJ
    MAP --> WMAP
    OBJ -->|"blinky, inky, pynky, clyde"| GHOST
    OBJ -->|"energies ('O')"| ESCAPE
    MAP --> GHOST
    MAP --> DEAD
    MAP --> DOT
    WMAP --> DOT

    NEXT --> GHOST
    NEXT --> DEG
    NEXT --> DEAD
    NEXT --> DOT
    NEXT --> BFS
    NEXT --> EXPLORE
    NEXT --> ESCAPE

    WALK --> DEG
    WALK --> DEAD
    WALK --> DOT
    WALK --> BFS
    WALK --> ESCAPE

    DEG --> DEAD
    DEG --> ESCAPE

    GRID --> GHOST
    GRID --> DEAD
    GRID --> DOT
    GRID --> BFS

    MAP --> BFS
    WMAP -->|"weight_map"| BFS
    GHOST -->|"dist_ghost"| BFS

    BFS -->|"marge 0, sans fantôme"| CHASE
    BFS -->|"marge 1 ou 0 (énergie)"| EXPLORE
    BFS -->|"marges 1 et 2"| ESCAPE

    OPP --> CHASE
    OPP --> EXPLORE
    OPP --> ESCAPE

    WMAP --> EXPLORE
    DEAD -->|"exit_dist, mouth"| EXPLORE
    DEAD -->|"exit_dist, mouth"| ESCAPE
    GHOST --> EXPLORE
    GHOST --> ESCAPE
    DOT -->|"dist_dot"| ESCAPE

    CHASE --> DEC
    EXPLORE --> DEC
    ESCAPE --> DEC
```

---

## Algorigramme du raisonnement de l'IA

À chaque tour, `pacman()` applique une hiérarchie stricte de priorités : **Chasser** si on est invincible et à portée raisonnable → **Fuir** si un fantôme menace (ou en fin de mode énergie) → **Explorer** les points sûrs en évitant les impasses piégées → **Se replier** en zone sûre (`safety_margin = 1`) en se rapprochant des cibles restantes.

```mermaid
flowchart TD
    START(["Début du tour : appel à pacman()"])
    INIT["1. Repérage des fantômes et des 'O' via object_coordinates()"]
    GRIDS["2. Calcul de weight_map ('.'=10, 'O'=1), dist_ghost D_F, dead_ends (2-core) et dist_dot"]

    E_CHECK{"energy == true ?"}
    CHASE["find_chase_direction() : BFS sans filtre fantôme"]
    CHASE_OK{"Fantôme à d_ghost == 1 (rem >= 2) ou (d_ghost <= 6 et 2*d_ghost + 2 <= rem) ?"}
    RET_CHASE(["Choisir direction vers ce fantôme"])

    DANGER_CHECK{"(!energy et D_F <= 6) ou (energy et rem <= 4 et D_F <= 3) ?"}
    ESC_DANGER["find_escape_direction(..., safety_margin = 1)"]

    EXPLORE["find_explore_direction() : BFS (marge 1, ou 0 si energy et rem > 4) + contrôle aller-retour 2-core (2 passes)"]
    EXP_OK{"Au moins une cible weight_map > 0 sûre ?"}
    RET_EXP(["Choisir cible maximisant poids / d_pac (tie-break sans demi-tour)"])

    ESC_FALLBACK["Repli sûr : find_escape_direction(..., safety_margin = 1)"]

    ESC_START["Dans find_escape_direction() : BFS Voronoï à marge 1 et marge 2 agrégés par direction"]
    ESC_NRJ{"Une 'O' sûre est proche (<= 4) ou danger imminent (D_F <= 4 ou 2-core <= 6) ?"}
    RET_NRJ(["Foncer vers la 'O' sûre la plus proche"])
    ESC_CELL{"Au moins un voisin atteint des cases sûres ?"}
    RET_SCORE(["Choisir la direction maximisant : 2-core, marge >= 2, sortie d'impasse, carrefours, g_imm, dist_dot et anti-demi-tour"])
    RET_PLANB(["Plan B : voisin praticable maximisant D_F, 2-core, degré et continuité"])

    FREE["Libération mémoire : dist_dot, dead_ends, weight_map et dist_ghost"]
    END(["Retour de la direction d au moteur"])

    START --> INIT --> GRIDS --> E_CHECK

    E_CHECK -->|Oui| CHASE --> CHASE_OK
    CHASE_OK -->|Oui| RET_CHASE --> FREE
    CHASE_OK -->|Non| DANGER_CHECK
    E_CHECK -->|Non| DANGER_CHECK

    DANGER_CHECK -->|Oui| ESC_DANGER --> ESC_START
    DANGER_CHECK -->|Non| EXPLORE --> EXP_OK

    EXP_OK -->|Oui| RET_EXP --> FREE
    EXP_OK -->|Non| ESC_FALLBACK --> ESC_START

    ESC_START --> ESC_NRJ
    ESC_NRJ -->|Oui| RET_NRJ --> FREE
    ESC_NRJ -->|Non| ESC_CELL
    ESC_CELL -->|Oui| RET_SCORE --> FREE
    ESC_CELL -->|Non| RET_PLANB --> FREE

    FREE --> END
```

---

## Détail des mécanismes utilisés

1. **Modélisation torique du labyrinthe (`get_next_position`)**
   Les bords de la carte communiquent par des tunnels : les déplacements utilisent le modulo `(coord + delta + taille) % taille` pour rester toujours dans `[0, size - 1]`.

2. **Carte des distances aux fantômes (`compute_ghost_distances`)**
   Un **BFS multi-sources** place les 4 fantômes (`GHOST1` à `GHOST4`) dans la même file au départ à distance `0`. Les fantômes peuvent franchir `DOOR` (la porte de leur enclos), tandis que `is_walkable()` bloque `WALL` et `DOOR` pour Pacman.

3. **Analyse topologique des impasses en 2-core (`create_dead_end_map`)**
   Un élagage itératif des sommets de degré `<= 1` extrait le **2-core** (l'ensemble des cases appartenant à au moins un cycle). Pour chaque case située dans une impasse, un BFS depuis le 2-core calcule la distance exacte de sortie `exit_dist` et l'entrée associée `(mouth_x, mouth_y)`. Lors de l'exploration, Pacman vérifie `D_P(c) + exit_dist(c) + 1 <= D_F(mouth)` pour ne jamais se laisser enfermer au fond d'un cul-de-sac.

4. **Conservation des énergies `'O'` et gestion du mode invincible (`create_weight_map`, `find_chase_direction`)**
   * `create_weight_map()` attribue un poids de `1` (`ENERGY_EXPLORE_WEIGHT`) aux `'O'` contre `10` (`VIRGIN_PATH_SCORE`) aux `.` afin de nettoyer les points voisins en priorité et préserver les `'O'` pour les situations critiques.
   * En mode `energy == true`, `find_chase_direction()` ne poursuit que les fantômes proches (`d_ghost <= 6` avec marge `2 * d_ghost + 2 <= remainingenergymoderounds`). Tant qu'il reste `> 4` tours d'énergie, l'exploration ignore la peur des fantômes (`dist_ghost = NULL`), puis réactive la prudence à l'approche de l'expiration (`<= 4` tours).

5. **Fuite Voronoï par direction et anti-oscillation (`find_escape_direction`)**
   * Deux BFS contraints depuis Pacman (`D_P + 1 <= D_F` et `D_P + 2 <= D_F`) sont agrégés par première direction (`NORTH`, `EAST`, `SOUTH`, `WEST`) plutôt que case par case.
   * Le score privilégie l'accès au **2-core**, la zone à marge `>= 2`, la sortie d'une impasse, les carrefours (`deg >= 3`), la distance aux fantômes et le rapprochement progressif vers les points restants (`compute_dot_distances()`), tout en appliquant une pénalité adaptative sur le demi-tour (`is_opposite_direction(dir, lastdirection)`).
   * Même en repli final, la marge reste `safety_margin = 1` pour éviter les collisions frontales à égalité de distance.

---

## Compiler et exécuter

### Cloner le dépôt et compiler avec GCC (Linux / WSL)

```bash
git clone https://gitlab.enssat.fr/tbattarel/pacman_c.git
cd pacman_c
gcc -std=c99 -Wall player.c pacman.o -o pacman -lm
```

### Lancer une partie

```bash
# Partie normale sur le niveau 1
./pacman levels/level1.map

# Mode debug (affiche dist_ghost, les coordonnées et la direction choisie)
./pacman -debug on -delay 1 levels/level1.map
```

*(Trois cartes sont disponibles dans `levels/` : `level1.map`, `level2.map` et `level3.map`. Utilisez toujours `-delay >= 1` pour éviter une division par zéro dans le moteur précompilé `pacman.o`.)*

### Documentation Doxygen

La documentation HTML générée est consultable dans [`docs/html/index.html`](docs/html/index.html) et peut être régénérée avec :

```bash
doxygen Doxyfile
```

---

## Limites connues et pistes d'amélioration

### Problèmes corrigés
* **Oscillations ping-pong supprimées :** la prise en compte de `lastdirection` (`is_opposite_direction`) et l'agrégation des métriques par direction dans `find_escape_direction()` éliminent les allers-retours stériles dans les couloirs et devant les carrefours.
* **Plus de suicide sur malus `-40` ni sur repli à marge `0` :** le malus fixe sur les culs-de-sac qui faisait foncer vers un fantôme a été remplacé par l'analyse 2-core (`create_dead_end_map()`), et le repli final conserve `safety_margin = 1`.
* **Gestion des énergies et fins de partie :** les `'O'` ne détournent plus Pacman des `.` adjacents en début de partie, et la transition en fin de mode énergie (`remainingenergymoderounds <= 4`) évite de rester piégé près de l'enclos des fantômes.

### Limites restantes et pistes futures
* **Cartes très contraintes en `-mode original` :** sur des labyrinthes étroits à un seul tunnel comme `level1.map` (taux de victoire observé en `-mode original` : `9/10` sur `level3.map`, `3/10` sur `level2.map`, `0/10` sur `level1.map` malgré un net nettoyage des points ; `8/9` en `-mode easy`), lorsque les 4 fantômes convergent simultanément à vitesse `1.0`, une prise en tenaille reste possible dans les longs couloirs périphériques sans anticipation multi-coups des trajectoires fantômes.
* **Comportement du moteur précompilé (`pacman.o`) :** un `SIGSEGV` interne au moteur (`ghost3`) peut survenir ponctuellement en `-mode original`, ainsi qu'une exception arithmétique (`FPE`) si `-delay 0` est passé en argument.
* **Piste d'évolution :** ajouter un modèle prédictif simple des cases ciblées à `t+2` / `t+3` par les fantômes pour anticiper les fermetures de couloirs à deux sorties avant d'y entrer.
