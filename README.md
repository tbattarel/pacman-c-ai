# Pacman AI — Projet Langage C (1A Info / ENSSAT)

L'objectif est de coder le « cerveau » de Pacman dans [`player.c`](player.c) en implémentant la fonction [`pacman()`](player.c#L117), appelée à chaque tour par le moteur de jeu fourni ([`pacman.o`](pacman.o)).

Au lieu d'un déplacement aléatoire, l'IA modélise le labyrinthe (y compris les téléportations sur les bords) sous forme de graphes et s'appuie sur plusieurs **parcours en largeur (BFS)** pour chasser, fuir ou explorer efficacement.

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
    WMAP["create_weight_map()"]
    GHOST["compute_ghost_distances() (BFS multi-sources)"]

    NEXT["get_next_position() (tunnels modulo)"]
    WALK["is_walkable() (ni WALL ni DOOR)"]
    DEG["count_walkable_neighbors() (degré 0..4)"]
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

    NEXT --> GHOST
    NEXT --> DEG
    NEXT --> BFS
    NEXT --> ESCAPE

    WALK --> DEG
    WALK --> BFS
    WALK --> ESCAPE

    GRID --> GHOST
    GRID --> BFS

    MAP --> BFS
    WMAP -->|"weight_map"| BFS
    GHOST -->|"dist_ghost"| BFS

    BFS -->|"marge 0, sans fantôme"| CHASE
    BFS -->|"marge = 1"| EXPLORE
    BFS -->|"marge = 1 ou 0"| ESCAPE

    WMAP --> EXPLORE
    WMAP --> ESCAPE
    GHOST --> ESCAPE
    DEG -->|"bonus carrefour / malus impasse"| ESCAPE

    CHASE --> DEC
    EXPLORE --> DEC
    ESCAPE --> DEC
```

---

## Algorigramme du raisonnement de l'IA

À chaque tour, `pacman()` applique une hiérarchie stricte de priorités : **Chasser** si on est invincible et à portée → **Fuir** si un fantôme est dans `danger_radius` (`6`) → **Explorer** les points sûrs → **Se replier** en zone sûre si aucune cible n'est atteignable sans risque.

```mermaid
flowchart TD
    START(["Début du tour : appel à pacman()"])
    INIT["1. Repérage des fantômes et des 'O' via object_coordinates()"]
    GRIDS["2. Calcul de weight_map ('.' et 'O') et dist_ghost D_F par BFS multi-sources"]

    E_CHECK{"energy == true ?"}
    CHASE["find_chase_direction() : BFS sans filtre fantôme"]
    CHASE_OK{"Fantôme atteignable avec d_ghost * 2 <= remainingenergymoderounds ?"}
    RET_CHASE(["Choisir direction vers ce fantôme"])

    DANGER_CHECK{"dist_ghost[y][x] <= danger_radius (6) ?"}
    ESC_DANGER["find_escape_direction(..., safety_margin = 1)"]

    EXPLORE["find_explore_direction() : BFS avec D_P + 1 <= D_F"]
    EXP_OK{"Au moins une case weight_map > 0 atteignable ?"}
    RET_EXP(["Choisir case maximisant poids / d_pac"])

    ESC_FALLBACK["Repli : find_escape_direction(..., safety_margin = 0)"]

    ESC_START["Dans find_escape_direction() : BFS contraint D_P + safety_margin <= D_F"]
    ESC_NRJ{"Une énergie 'O' est-elle dans la zone sûre ?"}
    RET_NRJ(["Foncer vers la 'O' la plus proche"])
    ESC_CELL{"Une case sûre avec d_pac > 0 existe-t-elle ?"}
    RET_SCORE(["Choisir la case maximisant : 10*gdist - 2*d_pac + w (+25 si deg >= 3, -40 si deg <= 1)"])
    RET_PLANB(["Plan B : voisin immédiat praticable avec dist_ghost max"])

    FREE["Libération mémoire : free_weight_map() et free_int_grid()"]
    END(["Retour de la direction d au moteur"])

    START --> INIT --> GRIDS --> E_CHECK

    E_CHECK -->|Oui| CHASE --> CHASE_OK
    CHASE_OK -->|Oui| RET_CHASE --> FREE
    CHASE_OK -->|Non| EXPLORE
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
   On lance un **BFS multi-sources** en mettant les 4 fantômes (`GHOST1` à `GHOST4`) dans la même file au départ à distance `0`.
   Point important : les fantômes peuvent passer par `DOOR` (la porte de leur enclos), alors que `is_walkable()` bloque `WALL` **et** `DOOR` pour Pacman.

3. **Zone de sécurité de type Voronoï (`run_pacman_bfs`)**
   Lors du BFS depuis Pacman `(px, py)`, on n'autorise une case voisine que si :
   ```text
   D_P(case) + safety_margin <= D_F(case)
   ```
   Autrement dit, Pacman ne s'engage sur un couloir que s'il est certain d'y arriver avant n'importe quel fantôme (avec une marge de sécurité).

4. **Évaluation topologique des cases de fuite (`find_escape_direction`)**
   * Si une boule d'énergie `'O'` est accessible en sécurité, elle devient prioritaire pour renverser la partie.
   * Sinon, chaque case sûre reçoit le score `10 * gdist - 2 * d_pac + w`, corrigé par son degré de liberté (`count_walkable_neighbors`) : **`+25`** sur un carrefour (`deg >= 3`) pour garder plusieurs sorties, **`-40`** dans un cul-de-sac (`deg <= 1`) pour éviter de se faire piéger.
   * Si Pacman est complètement encerclé, le **Plan B** prend simplement la case voisine praticable la plus éloignée des fantômes.

---

## Compiler et exécuter

### Avec GCC directement (Linux / WSL)

```bash
gcc -std=c99 -Wall player.c pacman.o -o pacman -lm
```

### Avec CMake (ou CLion via `CMakeLists.txt`)

```bash
cmake -B build
cmake --build build
```

### Lancer une partie

```bash
# Partie normale sur le niveau 1
./pacman levels/level1.map

# Mode debug (affiche dist_ghost, les coordonnées et la direction choisie)
./pacman -debug on -delay 1 levels/level1.map
```

*(Trois cartes sont disponibles dans `levels/` : `level1.map`, `level2.map` et `level3.map`.)*

### Documentation Doxygen

La documentation HTML générée est consultable dans [`docs/html/index.html`](docs/html/index.html) et peut être régénérée avec :

```bash
doxygen Doxyfile
```

---

## Limites connues et pistes d'amélioration

* **Oscillations (ping-pong) dans certains coins :** si les fantômes bloquent les accès vers les derniers points `.` sûrs, `find_explore_direction()` ne trouve plus de cible et bascule sur `find_escape_direction(..., 0)`. Comme la case actuelle (`d_pac == 0`) est exclue et que sortir du coin réduit `gdist`, Pacman peut faire des allers-retours sur deux cases en attendant qu'un fantôme s'approche.
* **Seuil `danger_radius = 6` :** à la frontière exacte de 6 cases, l'IA peut alterner entre fuite (`ESCAPE_DANGER`) et retour vers un point (`EXPLORE`).
* **Pistes pour la suite :**
  * ajouter une légère pénalité au demi-tour (`lastdirection` opposé) pour casser les oscillations ;
  * ajuster `danger_radius` et les coefficients de score via un script de benchmark multi-parties.
