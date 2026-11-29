/**
 * @file player.c
 * @author BATTAREL Tao
 * @brief Intelligence Artificielle pour le jeu Pacman (Projet INFO 1 - ENSSAT).
 * @details Ce fichier contient la fonction principale pacman() ainsi que l'ensemble
 *          des fonctions auxiliaires permettant d'analyser le labyrinthe (distances par
 *          parcours en largeur, détection des impasses) et de choisir la direction à jouer.
 */

// add the needed C libraries below
#include <stdbool.h> // bool, true, false
#include <stdlib.h>  // malloc, calloc, free, NULL
#include <stdio.h>   // printf
#include <limits.h>  // INT_MAX

// look at the file below for the definition of the direction type
// .h must not be modified!
#include "pacman_dec.h"
#include "pacman_def.h"

// put the student names below (mandatory)
const char *student_name = "BATTAREL Tao";

#define MAX_ENERGIES 32
#define NB_FANTOMES 4
#define ENERGY_EXPLORE_WEIGHT 1

typedef struct object {
  int x;
  int y;
  bool present;
} object;

typedef struct point {
  int x;
  int y;
} point;

typedef struct bfs_map {
  int **dist;
  int **first_dir;
  bool valid;
} bfs_map;

typedef struct dead_end_map {
  int **exit_dist;
  int **exit_x;
  int **exit_y;
  bool valid;
} dead_end_map;

// Prototypes des fonctions auxiliaires (locales à player.c grâce à static)
static void directionprinter(direction d);

static void get_next_position(int x, int y, int xsize, int ysize, direction d, int *nx, int *ny);

static bool is_walkable(char **map, int x, int y);

static bool is_opposite_direction(direction d, direction lastdirection);

static int min_value(int a, int b);

static void object_coordinates(char **map, char caract, int xmax, int ymax, object *entity);

static int **create_weight_map(char **map, int xmax, int ymax);

static void free_weight_map(int **weight_map, int ymax);

static int **create_int_grid(int xmax, int ymax, int init_value);

static void free_int_grid(int **grid, int ymax);

static int **compute_ghost_distances(char **map, int xmax, int ymax, const object ghosts[], int nb_ghosts);

static int count_walkable_neighbors(char **map, int cx, int cy, int xmax, int ymax);

static dead_end_map create_dead_end_map(char **map, int xmax, int ymax);

static void free_dead_end_map(dead_end_map *de, int ymax);

static int **compute_dot_distances(char **map, int **weight_map, int xmax, int ymax);

static bfs_map run_pacman_bfs(
    char **map,
    int **weight_map,
    int xmax,
    int ymax,
    int px,
    int py,
    int **dist_ghost,
    int safety_margin);

static direction find_escape_direction(
    char **map,
    int xmax,
    int ymax,
    int px,
    int py,
    int **dist_ghost,
    int **weight_map,
    int **dist_dot,
    const dead_end_map *dead_ends,
    const object energies[],
    int nb_energies,
    int danger_radius,
    direction lastdirection,
    int safety_margin);

static bool find_chase_direction(
    char **map,
    int xmax,
    int ymax,
    int px,
    int py,
    const object ghosts[],
    int nb_ghosts,
    int remaining_energy_rounds,
    direction lastdirection,
    direction *out_dir);

static bool find_explore_direction(
    char **map,
    int xmax,
    int ymax,
    int px,
    int py,
    int **weight_map,
    int **dist_ghost,
    const dead_end_map *dead_ends,
    int danger_radius,
    direction lastdirection,
    direction *out_dir);

/**
 * @brief Fonction principale de prise de décision appelée à chaque tour par le moteur.
 *
 * @details Stratégie de résolution :
 * Reconstruit l'état courant à partir de map sans conserver de variable globale entre
 * les appels : repère les 4 fantômes et les énergies 'O', puis construit la matrice
 * des poids (weight_map), les distances aux fantômes (dist_ghost), la carte des
 * impasses (dead_ends) et les distances aux points restants (dist_dot).
 * Enchaîne ensuite 4 priorités :
 * 1) Chasser un fantôme proche si Pacman est en mode énergie et a le temps de l'atteindre ;
 * 2) Fuir vers une boucle sûre (en évitant les demi-tours inutiles) si un fantôme est
 *    dans danger_radius (ou à <= 3 cases quand il reste <= 4 tours d'énergie) ;
 * 3) Explorer le point '.' ou 'O' de meilleur rapport poids / distance (sans bloquer
 *    sur les fantômes s'il reste > 4 tours d'énergie, et sans entrer dans une impasse piège) ;
 * 4) Se replier en zone sûre tout en se rapprochant des points restants.
 *
 * @param map                        La carte du jeu (tableau 2D de caractères).
 * @param xsize                      Largeur de la carte (nombre de colonnes).
 * @param ysize                      Hauteur de la carte (nombre de lignes).
 * @param x                          Abscisse actuelle de Pacman.
 * @param y                          Ordonnée actuelle de Pacman.
 * @param lastdirection              Dernière direction jouée (-1 au tout premier tour).
 * @param energy                     Indique si le mode énergie est actif.
 * @param remainingenergymoderounds  Nombre de tours restants en mode énergie.
 * @return Direction retenue pour le tour courant (NORTH, EAST, SOUTH ou WEST).
 */
direction pacman(
    char **map,                   // the map as a dynamic array of strings, ie of arrays of chars
    int xsize,                    // number of columns of the map
    int ysize,                    // number of lines of the map
    int x,                        // x-position of pacman in the map
    int y,                        // y-position of pacman in the map
    direction lastdirection,      // last move made by pacman (see pacman.h for the direction type; lastdirection value is -1 at the beginning of the game
    bool energy,                  // is pacman in energy mode?
    int remainingenergymoderounds // number of remaining rounds in energy mode, if energy mode is true
) {
  direction d = NORTH; // Direction par défaut retournée au moteur

  // 1. Localisation des fantômes et des boules d'énergie ('O') sur la carte courante
  object blinky, inky, pinky, clyde;
  object energies[MAX_ENERGIES];
  int nb_energies = 0;

  object_coordinates(map, GHOST1, xsize, ysize, &blinky);
  object_coordinates(map, GHOST2, xsize, ysize, &inky);
  object_coordinates(map, GHOST3, xsize, ysize, &pinky);
  object_coordinates(map, GHOST4, xsize, ysize, &clyde);

  // Remplissage du tableau des énergies ('O') avec la borne MAX_ENERGIES
  for (int ey = 0; ey < ysize && nb_energies < MAX_ENERGIES; ey++) {
    for (int ex = 0; ex < xsize && nb_energies < MAX_ENERGIES; ex++) {
      if (map[ey][ex] == ENERGY) {
        energies[nb_energies].x = ex;
        energies[nb_energies].y = ey;
        energies[nb_energies].present = true;
        nb_energies++;
      }
    }
  }
  for (int i = nb_energies; i < MAX_ENERGIES; i++) {
    energies[i].x = -1;
    energies[i].y = -1;
    energies[i].present = false;
  }

  // 2. Construction des grilles d'analyse pour le tour courant
  int **weight_map = create_weight_map(map, xsize, ysize);
  object ghosts[NB_FANTOMES] = {blinky, inky, pinky, clyde};
  int **dist_ghost = compute_ghost_distances(map, xsize, ysize, ghosts, NB_FANTOMES);
  dead_end_map dead_ends = create_dead_end_map(map, xsize, ysize);
  int **dist_dot = compute_dot_distances(map, weight_map, xsize, ysize);

  // Affichages de diagnostic uniquement lorsque DEBUG est activé
  if (DEBUG) {
    int nx = 0;
    int ny = 0;
    bool north = false;
    bool east = false;
    bool south = false;
    bool west = false;
    object door;

    object_coordinates(map, DOOR, xsize, ysize, &door);
    get_next_position(x, y, xsize, ysize, NORTH, &nx, &ny);
    north = is_walkable(map, nx, ny);
    get_next_position(x, y, xsize, ysize, EAST, &nx, &ny);
    east = is_walkable(map, nx, ny);
    get_next_position(x, y, xsize, ysize, SOUTH, &nx, &ny);
    south = is_walkable(map, nx, ny);
    get_next_position(x, y, xsize, ysize, WEST, &nx, &ny);
    west = is_walkable(map, nx, ny);

    printf("Pacman can go: ");
    if (north) {
      directionprinter(NORTH);
      printf(" ");
    }
    if (east) {
      directionprinter(EAST);
      printf(" ");
    }
    if (south) {
      directionprinter(SOUTH);
      printf(" ");
    }
    if (west) {
      directionprinter(WEST);
    }
    printf("\n");

    printf("PACMAN: '%c' (%d, %d) | WALL: '%c' | PATH: '%c' | DOOR: '%c' | VIRGIN_PATH: '%c'\n"
           "ENERGY: '%c' | GHOSTS: ['%c', '%c', '%c', '%c']\n"
           "SCORES -> Dot: %d pts | Energizer: %d pts\n",
           PACMAN, x, y, WALL, PATH, DOOR, VIRGIN_PATH,
           ENERGY, GHOST1, GHOST2, GHOST3, GHOST4,
           VIRGIN_PATH_SCORE, ENERGY_SCORE);
    printf("Blinky (%d,%d) [%d] | Inky (%d,%d) [%d] | Pinky (%d,%d) [%d] | Clyde (%d,%d) [%d] | Door (%d,%d)\n",
           blinky.x, blinky.y, blinky.present,
           inky.x, inky.y, inky.present,
           pinky.x, pinky.y, pinky.present,
           clyde.x, clyde.y, clyde.present,
           door.x, door.y);
    printf("Energies trouvees (%d):", nb_energies);
    for (int i = 0; i < nb_energies; i++) {
      printf(" (%d,%d)", energies[i].x, energies[i].y);
    }
    printf("\n");

    if (weight_map != NULL) {
      int unexplored_count = 0;
      for (int cy = 0; cy < ysize; cy++) {
        for (int cx = 0; cx < xsize; cx++) {
          if (weight_map[cy][cx] == VIRGIN_PATH_SCORE) {
            unexplored_count++;
          }
        }
      }
      printf("Cases '.' inexplorees dans weight_map : %d\n", unexplored_count);
    }

    if (dead_ends.valid && dist_dot != NULL) {
      printf("Distance sortie impasse : %d | Distance point le plus proche : %d\n",
             dead_ends.exit_dist[y][x], dist_dot[y][x]);
    }

    if (dist_ghost != NULL) {
      printf("Distance au fantome le plus proche : %d\n", dist_ghost[y][x]);
      printf("Carte dist_ghost :\n");
      for (int cy = 0; cy < ysize; cy++) {
        for (int cx = 0; cx < xsize; cx++) {
          if (dist_ghost[cy][cx] == INT_MAX) {
            printf("  *");
          } else {
            printf("%3d", dist_ghost[cy][cx]);
          }
        }
        printf("\n");
      }
    }
  }

  // 3. Choix de la direction : Chasse (si énergie) -> Fuite (si danger) -> Exploration -> Repli
  const int danger_radius = 6;
  bool decision_made = false;

  // Priorité 1 : en mode énergie, tente d'intercepter un fantôme à portée
  if (energy) {
    decision_made = find_chase_direction(
        map, xsize, ysize, x, y, ghosts, NB_FANTOMES, remainingenergymoderounds, lastdirection, &d);
  }

  // Priorité 2 : hors mode énergie (ou juste avant la fin), fuit si un fantôme est proche
  if (!decision_made && dist_ghost != NULL &&
      ((!energy && dist_ghost[y][x] <= danger_radius) ||
       (energy && remainingenergymoderounds <= 4 && dist_ghost[y][x] <= 3))) {
    d = find_escape_direction(
        map, xsize, ysize, x, y, dist_ghost, weight_map, dist_dot, &dead_ends,
        energies, nb_energies, danger_radius, lastdirection, 1);
    decision_made = true;
  }

  // Priorité 3 : exploration des points (sans craindre les fantômes tant qu'il reste > 4 tours d'énergie)
  if (!decision_made) {
    int **explore_ghost_dist = dist_ghost;
    if (energy && remainingenergymoderounds > 4) {
      explore_ghost_dist = NULL;
    }
    decision_made = find_explore_direction(
        map, xsize, ysize, x, y, weight_map, explore_ghost_dist, &dead_ends,
        danger_radius, lastdirection, &d);
  }

  // Priorité 4 : repli en zone sûre (marge 1) tout en se rapprochant des points restants
  if (!decision_made) {
    d = find_escape_direction(
        map, xsize, ysize, x, y, dist_ghost, weight_map, dist_dot, &dead_ends,
        energies, nb_energies, danger_radius, lastdirection, 1);
  }

  if (DEBUG) {
    printf("Next direction: ");
    directionprinter(d);
    printf("\n");
  }

  // 4. Libération complète de toute la mémoire allouée durant ce tour
  free_int_grid(dist_dot, ysize);
  free_dead_end_map(&dead_ends, ysize);
  free_weight_map(weight_map, ysize);
  free_int_grid(dist_ghost, ysize);

  return d;
}

/**
 * @brief Affiche le nom lisible d'une direction sur la sortie standard.
 *
 * @details Stratégie de résolution :
 * Utilise un switch sur la valeur de l'énumération compass afin d'afficher
 * le nom correspondant lors des affichages de débogage.
 *
 * @param d  Direction à afficher (NORTH, EAST, SOUTH ou WEST).
 */
static void directionprinter(direction d) {
  // Correspondance entre chaque valeur de direction et son nom lisible
  switch (d) {
  case NORTH:
    printf("NORTH");
    break;
  case EAST:
    printf("EAST");
    break;
  case SOUTH:
    printf("SOUTH");
    break;
  case WEST:
    printf("WEST");
    break;
  }
}

/**
 * @brief Calcule les coordonnées de la case voisine dans une direction donnée.
 *
 * @details Stratégie de résolution :
 * Le labyrinthe de Pacman possède des tunnels sur ses bords.
 * Pour calculer la position suivante sans sortir des limites du tableau (0 à xsize-1
 * et 0 à ysize-1), on applique le décalage correspondant à la direction (NORTH, EAST,
 * SOUTH, WEST), puis on utilise l'opérateur modulo : (coord + décalage + taille) % taille.
 *
 * @param x         Abscisse actuelle (colonne).
 * @param y         Ordonnée actuelle (ligne).
 * @param xsize     Largeur totale de la carte (nombre de colonnes).
 * @param ysize     Hauteur totale de la carte (nombre de lignes).
 * @param d         Direction du mouvement envisagé.
 * @param[out] nx   Pointeur vers l'abscisse calculée de la case d'arrivée.
 * @param[out] ny   Pointeur vers l'ordonnée calculée de la case d'arrivée.
 */
static void get_next_position(int x, int y, int xsize, int ysize, direction d, int *nx, int *ny) {
  // Initialisation sur la position actuelle
  *nx = x;
  *ny = y;

  // Décalage des coordonnées selon la direction demandée (avec gestion des tunnels)
  switch (d) {
  case NORTH:
    *ny = (y - 1 + ysize) % ysize;
    break;
  case EAST:
    *nx = (x + 1) % xsize;
    break;
  case SOUTH:
    *ny = (y + 1) % ysize;
    break;
  case WEST:
    *nx = (x - 1 + xsize) % xsize;
    break;
  }
}

/**
 * @brief Vérifie si une case de la carte est franchissable par Pacman.
 *
 * @details Stratégie de résolution :
 * Consulte le caractère présent dans la matrice map aux coordonnées (x, y).
 * Une case est praticable si et seulement si elle ne contient ni un mur (WALL)
 * ni la porte de l'antre des fantômes (DOOR).
 *
 * @param map   La carte du jeu (tableau 2D de caractères).
 * @param x     Abscisse de la case à tester.
 * @param y     Ordonnée de la case à tester.
 * @return true si Pacman a le droit de se déplacer sur cette case, false sinon.
 */
static bool is_walkable(char **map, int x, int y) {
  // Pacman perd immédiatement s'il touche un mur ou la porte des fantômes
  return (map[y][x] != WALL && map[y][x] != DOOR);
}

/**
 * @brief Indique si une direction correspond à un demi-tour par rapport au coup précédent.
 *
 * @details Stratégie de résolution :
 * Vérifie d'abord que lastdirection est bien entre NORTH (0) et WEST (3), car le moteur
 * passe -1 au tout premier tour. Compare ensuite d à (lastdirection + 2) % 4 selon
 * l'ordre de l'énumération compass.
 *
 * @param d              Direction candidate à tester.
 * @param lastdirection  Dernière direction jouée par Pacman (-1 au tour 0).
 * @return true si d inverse exactement lastdirection, false sinon.
 */
static bool is_opposite_direction(direction d, direction lastdirection) {
  bool opposite = false;
  int last = (int)lastdirection;

  // Au tour 0 (lastdirection == -1), aucun demi-tour n'existe encore
  if (last >= 0 && last <= 3) {
    // NORTH(0)<->SOUTH(2) et EAST(1)<->WEST(3) diffèrent de 2 modulo 4
    opposite = ((int)d == ((last + 2) % 4));
  }

  return opposite;
}

/**
 * @brief Retourne le minimum entre deux entiers.
 *
 * @details Stratégie de résolution :
 * Compare a et b avec un test conditionnel simple pour plafonner les compteurs
 * utilisés lors de l'évaluation des directions.
 *
 * @param a  Première valeur entière.
 * @param b  Deuxième valeur entière.
 * @return Plus petite des deux valeurs.
 */
static int min_value(int a, int b) {
  int res = b;

  if (a < b) {
    res = a;
  }

  return res;
}

/**
 * @brief Retourne la position d'un objet.
 *
 * @details Stratégie de résolution :
 * Parcourt le tableau à deux dimensions à la recherche du caractère demandé
 * et renseigne ses coordonnées dans la structure passée par adresse.
 *
 * @param map     La carte du jeu (tableau 2D de caractères).
 * @param caract  Caractère de l'objet à trouver.
 * @param xmax    Abscisse maximale de la carte.
 * @param ymax    Ordonnée maximale de la carte.
 * @param entity  Pointeur vers la structure object.
 */
static void object_coordinates(char **map, char caract, int xmax, int ymax, object *entity) {
  // Valeurs sûres si l'entité est absente de la carte
  entity->x = -1;
  entity->y = -1;
  entity->present = false;

  int y = 0;
  while (!entity->present && y < ymax) {
    int x = 0;
    while (!entity->present && x < xmax) {
      if (map[y][x] == caract) {
        entity->x = x;
        entity->y = y;
        entity->present = true;
      }
      x++;
    }
    y++;
  }
}

/**
 * @brief Construit une matrice 2D des poids de la carte pour l'exploration.
 *
 * @details Stratégie de résolution :
 * Alloue dynamiquement un tableau 2D de même dimension que map (ysize x xmax)
 * afin de traduire chaque caractère ASCII en poids exploitable :
 * - Les murs (WALL) et la porte des fantômes (DOOR) valent -1 (infranchissables).
 * - Les cases non explorées (VIRGIN_PATH, '.') reçoivent VIRGIN_PATH_SCORE.
 * - Les boules d'énergie (ENERGY, 'O') reçoivent ENERGY_EXPLORE_WEIGHT (plus faible
 *   que '.') afin de ramasser d'abord les points voisins sans gaspiller les 'O'.
 * - Les cases déjà explorées ou occupées reçoivent 0.
 *
 * @param map   La carte du jeu (tableau 2D de caractères).
 * @param xmax  Largeur de la carte (nombre de colonnes).
 * @param ymax  Hauteur de la carte (nombre de lignes).
 * @return Pointeur vers la matrice 2D allouée (weight_map[y][x]), ou NULL en cas d'échec.
 */
static int **create_weight_map(char **map, int xmax, int ymax) {
  int **weights = NULL;

  if (ymax > 0 && xmax > 0) {
    // Allocation du tableau de pointeurs de lignes initialisé à NULL
    weights = calloc(ymax, sizeof(int *));
    if (weights != NULL) {
      bool alloc_ok = true;

      // Allocation et remplissage ligne par ligne [y][x]
      for (int cy = 0; cy < ymax; cy++) {
        if (alloc_ok) {
          weights[cy] = malloc(xmax * sizeof(int));
          if (weights[cy] == NULL) {
            alloc_ok = false;
          } else {
            for (int cx = 0; cx < xmax; cx++) {
              char cell = map[cy][cx];
              if (cell == WALL || cell == DOOR) {
                weights[cy][cx] = -1; // Case bloquée pour Pacman
              } else if (cell == VIRGIN_PATH) {
                weights[cy][cx] = VIRGIN_PATH_SCORE; // Point '.' à ramasser en priorité
              } else if (cell == ENERGY) {
                weights[cy][cx] = ENERGY_EXPLORE_WEIGHT; // Poids faible pour préserver 'O'
              } else {
                weights[cy][cx] = 0; // Case déjà explorée ou entité franchissable
              }
            }
          }
        }
      }
      if (!alloc_ok) {
        free_weight_map(weights, ymax);
        weights = NULL;
      }
    }
  }

  return weights;
}

/**
 * @brief Libère la mémoire allouée pour la matrice des poids.
 *
 * @details Stratégie de résolution :
 * Parcourt toutes les lignes de la matrice 2D pour les libérer une par une,
 * puis libère le tableau de pointeurs principal. Ne fait rien si weight_map vaut NULL.
 *
 * @param weight_map  Matrice 2D des poids à libérer.
 * @param ymax        Hauteur de la carte (nombre de lignes allouées).
 */
static void free_weight_map(int **weight_map, int ymax) {
  if (weight_map != NULL) {
    // Libération de chaque ligne avant le tableau principal
    for (int cy = 0; cy < ymax; cy++) {
      free(weight_map[cy]);
    }
    free(weight_map);
  }
}

/**
 * @brief Alloue et initialise une matrice 2D d'entiers de taille ymax x xmax.
 *
 * @details Stratégie de résolution :
 * Alloue dynamiquement un tableau 2D indexé en [y][x] (comme map et weight_map)
 * et remplit chaque case avec init_value (ex. -1 ou INT_MAX pour marquer les
 * cases non encore visitées avant un parcours en largeur).
 *
 * @param xmax        Largeur de la grille (nombre de colonnes).
 * @param ymax        Hauteur de la grille (nombre de lignes).
 * @param init_value  Valeur initiale affectée à chaque case.
 * @return Pointeur vers la matrice 2D allouée, ou NULL en cas d'erreur d'allocation.
 */
static int **create_int_grid(int xmax, int ymax, int init_value) {
  int **grid = NULL;

  if (ymax > 0 && xmax > 0) {
    // Allocation du tableau de pointeurs de lignes initialisé à NULL
    grid = calloc(ymax, sizeof(int *));
    if (grid != NULL) {
      bool alloc_ok = true;

      // Allocation et initialisation ligne par ligne
      for (int y = 0; y < ymax; y++) {
        if (alloc_ok) {
          grid[y] = malloc(xmax * sizeof(int));
          if (grid[y] == NULL) {
            alloc_ok = false;
          } else {
            for (int x = 0; x < xmax; x++) {
              grid[y][x] = init_value;
            }
          }
        }
      }
      if (!alloc_ok) {
        free_int_grid(grid, ymax);
        grid = NULL;
      }
    }
  }

  return grid;
}

/**
 * @brief Libère la mémoire allouée pour une matrice 2D d'entiers.
 *
 * @details Stratégie de résolution :
 * Libère successivement chaque ligne de la grille puis le tableau principal
 * de pointeurs. Ne fait rien si grid vaut NULL.
 *
 * @param grid  Matrice 2D à libérer.
 * @param ymax  Nombre de lignes de la matrice.
 */
static void free_int_grid(int **grid, int ymax) {
  if (grid != NULL) {
    for (int cy = 0; cy < ymax; cy++) {
      free(grid[cy]);
    }
    free(grid);
  }
}

/**
 * @brief Calcule la carte des distances minimales aux fantômes par parcours en largeur.
 *
 * @details Stratégie de résolution :
 * Place tous les fantômes présents dans la file d'attente au départ à distance 0,
 * puis propage les distances en largeur sur toutes les cases accessibles aux fantômes
 * (murs WALL bloqués, porte DOOR autorisée, tunnels gérés via get_next_position).
 *
 * @param map        La carte du jeu (tableau 2D de caractères).
 * @param xmax       Largeur de la carte (xsize).
 * @param ymax       Hauteur de la carte (ysize).
 * @param ghosts     Tableau des fantômes localisés sur la carte.
 * @param nb_ghosts  Nombre d'entrées dans le tableau ghosts.
 * @return Matrice 2D dist_ghost[y][x] des distances au fantôme le plus proche, ou NULL.
 */
static int **compute_ghost_distances(char **map, int xmax, int ymax, const object ghosts[], int nb_ghosts) {
  int **dist_ghost = create_int_grid(xmax, ymax, INT_MAX);

  if (dist_ghost != NULL) {
    point *queue = malloc(xmax * ymax * sizeof(point));
    if (queue == NULL) {
      free_int_grid(dist_ghost, ymax);
      dist_ghost = NULL;
    } else {
      // Initialisation de la file d'attente avec tous les fantômes détectés
      int head = 0;
      int tail = 0;
      for (int i = 0; ghosts != NULL && i < nb_ghosts; i++) {
        if (ghosts[i].present) {
          int gx = ghosts[i].x;
          int gy = ghosts[i].y;
          if (gx >= 0 && gx < xmax && gy >= 0 && gy < ymax && dist_ghost[gy][gx] != 0) {
            // Marquage à distance 0 sans doublon si deux fantômes coïncident
            dist_ghost[gy][gx] = 0;
            queue[tail].x = gx;
            queue[tail].y = gy;
            tail++;
          }
        }
      }

      // Propagation des distances couche par couche autour des fantômes
      while (head < tail) {
        point current = queue[head];
        head++;
        for (int dir = 0; dir < 4; dir++) {
          int nx = 0;
          int ny = 0;
          get_next_position(current.x, current.y, xmax, ymax, (direction)dir, &nx, &ny);

          // Un fantôme ne traverse pas les murs (WALL) mais peut passer par la porte (DOOR)
          if (map[ny][nx] != WALL && dist_ghost[ny][nx] == INT_MAX) {
            dist_ghost[ny][nx] = dist_ghost[current.y][current.x] + 1;
            queue[tail].x = nx;
            queue[tail].y = ny;
            tail++;
          }
        }
      }
      free(queue);
    }
  }

  return dist_ghost;
}

/**
 * @brief Compte le nombre de sorties praticables autour d'une case pour Pacman.
 *
 * @details Stratégie de résolution :
 * Teste les 4 directions (NORTH, EAST, SOUTH, WEST) autour de (cx, cy) grâce à
 * get_next_position et compte celles qui mènent à une case praticable par Pacman.
 * Permet d'identifier les bouts de couloir (degré <= 1) et les carrefours (degré >= 3).
 *
 * @param map   La carte du jeu (tableau 2D de caractères).
 * @param cx    Abscisse de la case évaluée.
 * @param cy    Ordonnée de la case évaluée.
 * @param xmax  Largeur de la carte (xsize).
 * @param ymax  Hauteur de la carte (ysize).
 * @return Nombre de sorties praticables autour de (cx, cy) dans [0, 4].
 */
static int count_walkable_neighbors(char **map, int cx, int cy, int xmax, int ymax) {
  int degre = 0;

  // Test des 4 voisins en gérant les tunnels via get_next_position
  for (int i = 0; i < 4; i++) {
    int nx = 0;
    int ny = 0;
    get_next_position(cx, cy, xmax, ymax, (direction)i, &nx, &ny);
    if (is_walkable(map, nx, ny)) {
      degre++;
    }
  }

  return degre;
}

/**
 * @brief Repère les impasses du labyrinthe et calcule leur sortie vers une boucle.
 *
 * @details Stratégie de résolution :
 * Retire d'abord les bouts de couloir (cases avec au plus 1 voisin libre), puis recule
 * étape par étape le long de chaque couloir sans issue : quand on supprime une case,
 * le voisin qui n'a plus qu'1 sortie restante devient lui aussi partie de l'impasse.
 * Les cases qui restent à la fin forment uniquement les boucles du labyrinthe.
 * Un parcours en largeur depuis ces boucles mémorise enfin pour chaque case d'impasse
 * la distance de sortie exit_dist[y][x] et les coordonnées (exit_x, exit_y) de sa porte de sortie.
 *
 * @param map   La carte du jeu (tableau 2D de caractères).
 * @param xmax  Largeur de la carte (xsize).
 * @param ymax  Hauteur de la carte (ysize).
 * @return Structure dead_end_map allouée (valid = true si l'analyse a réussi).
 */
static dead_end_map create_dead_end_map(char **map, int xmax, int ymax) {
  dead_end_map de;
  de.exit_dist = NULL;
  de.exit_x = NULL;
  de.exit_y = NULL;
  de.valid = false;

  if (map != NULL && xmax > 0 && ymax > 0) {
    int **deg = create_int_grid(xmax, ymax, -1);
    int **in_dead_end = create_int_grid(xmax, ymax, 0);
    int **exit_dist = create_int_grid(xmax, ymax, 0);
    int **exit_x = create_int_grid(xmax, ymax, -1);
    int **exit_y = create_int_grid(xmax, ymax, -1);
    point *queue = malloc(xmax * ymax * sizeof(point));

    if (deg != NULL && in_dead_end != NULL && exit_dist != NULL &&
        exit_x != NULL && exit_y != NULL && queue != NULL) {
      int head = 0;
      int tail = 0;

      // 1. Repérage des bouts de couloir initiaux (au plus 1 sortie praticable)
      for (int y = 0; y < ymax; y++) {
        for (int x = 0; x < xmax; x++) {
          if (is_walkable(map, x, y)) {
            deg[y][x] = count_walkable_neighbors(map, x, y, xmax, ymax);
            if (deg[y][x] <= 1) {
              in_dead_end[y][x] = 1;
              queue[tail].x = x;
              queue[tail].y = y;
              tail++;
            }
          }
        }
      }

      // 2. Remontée des impasses vers l'intérieur jusqu'à isoler les boucles
      while (head < tail) {
        point cur = queue[head];
        head++;
        for (int dir = 0; dir < 4; dir++) {
          int nx = 0;
          int ny = 0;
          get_next_position(cur.x, cur.y, xmax, ymax, (direction)dir, &nx, &ny);
          if (is_walkable(map, nx, ny) && in_dead_end[ny][nx] == 0) {
            deg[ny][nx]--;
            if (deg[ny][nx] <= 1) {
              in_dead_end[ny][nx] = 1;
              queue[tail].x = nx;
              queue[tail].y = ny;
              tail++;
            }
          }
        }
      }

      // 3. Parcours en largeur depuis les boucles pour noter la distance et le point de sortie
      head = 0;
      tail = 0;
      for (int y = 0; y < ymax; y++) {
        for (int x = 0; x < xmax; x++) {
          if (is_walkable(map, x, y) && in_dead_end[y][x] == 0) {
            exit_dist[y][x] = 0;
            exit_x[y][x] = x;
            exit_y[y][x] = y;
            queue[tail].x = x;
            queue[tail].y = y;
            tail++;
          } else if (is_walkable(map, x, y)) {
            exit_dist[y][x] = -1;
          }
        }
      }

      if (tail > 0) {
        while (head < tail) {
          point cur = queue[head];
          head++;
          for (int dir = 0; dir < 4; dir++) {
            int nx = 0;
            int ny = 0;
            get_next_position(cur.x, cur.y, xmax, ymax, (direction)dir, &nx, &ny);
            if (is_walkable(map, nx, ny) && exit_dist[ny][nx] == -1) {
              exit_dist[ny][nx] = exit_dist[cur.y][cur.x] + 1;
              exit_x[ny][nx] = exit_x[cur.y][cur.x];
              exit_y[ny][nx] = exit_y[cur.y][cur.x];
              queue[tail].x = nx;
              queue[tail].y = ny;
              tail++;
            }
          }
        }
      } else {
        // Carte sans aucune boucle : on laisse exit_dist à 0 pour ne bloquer aucune case
        for (int y = 0; y < ymax; y++) {
          for (int x = 0; x < xmax; x++) {
            exit_dist[y][x] = 0;
          }
        }
      }

      de.exit_dist = exit_dist;
      de.exit_x = exit_x;
      de.exit_y = exit_y;
      de.valid = true;
    } else {
      free_int_grid(exit_dist, ymax);
      free_int_grid(exit_x, ymax);
      free_int_grid(exit_y, ymax);
    }

    free(queue);
    free_int_grid(deg, ymax);
    free_int_grid(in_dead_end, ymax);
  }

  return de;
}

/**
 * @brief Libère les grilles allouées pour la structure dead_end_map.
 *
 * @details Stratégie de résolution :
 * Libère successivement exit_dist, exit_x et exit_y via free_int_grid puis
 * remet les pointeurs à NULL et valid à false.
 *
 * @param de    Pointeur vers la structure dead_end_map à libérer.
 * @param ymax  Hauteur de la carte (ysize).
 */
static void free_dead_end_map(dead_end_map *de, int ymax) {
  if (de != NULL) {
    free_int_grid(de->exit_dist, ymax);
    free_int_grid(de->exit_x, ymax);
    free_int_grid(de->exit_y, ymax);
    de->exit_dist = NULL;
    de->exit_x = NULL;
    de->exit_y = NULL;
    de->valid = false;
  }
}

/**
 * @brief Calcule la distance de chaque case au point ('.' ou 'O') le plus proche.
 *
 * @details Stratégie de résolution :
 * Lance un parcours en largeur sur les cases franchissables par Pacman en mettant au
 * départ toutes les cases de weight_map > 0 à distance 0 dans la file. Permet en mode
 * repli de choisir une zone sûre tout en se rapprochant des points restants.
 *
 * @param map         La carte du jeu (tableau 2D de caractères).
 * @param weight_map  Matrice des poids des cases à collecter.
 * @param xmax        Largeur de la carte (xsize).
 * @param ymax        Hauteur de la carte (ysize).
 * @return Matrice 2D dist_dot[y][x] des distances aux points restants, ou NULL si échec.
 */
static int **compute_dot_distances(char **map, int **weight_map, int xmax, int ymax) {
  int **dist_dot = NULL;

  if (map != NULL && weight_map != NULL) {
    dist_dot = create_int_grid(xmax, ymax, INT_MAX);
    if (dist_dot != NULL) {
      point *queue = malloc(xmax * ymax * sizeof(point));
      if (queue == NULL) {
        free_int_grid(dist_dot, ymax);
        dist_dot = NULL;
      } else {
        // Insertion simultanée de toutes les cases contenant un point '.' ou une énergie 'O'
        int head = 0;
        int tail = 0;
        for (int y = 0; y < ymax; y++) {
          for (int x = 0; x < xmax; x++) {
            if (weight_map[y][x] > 0) {
              dist_dot[y][x] = 0;
              queue[tail].x = x;
              queue[tail].y = y;
              tail++;
            }
          }
        }

        // Propagation des distances sur les cases praticables par Pacman
        while (head < tail) {
          point cur = queue[head];
          head++;
          for (int dir = 0; dir < 4; dir++) {
            int nx = 0;
            int ny = 0;
            get_next_position(cur.x, cur.y, xmax, ymax, (direction)dir, &nx, &ny);
            if (is_walkable(map, nx, ny) && dist_dot[ny][nx] == INT_MAX) {
              dist_dot[ny][nx] = dist_dot[cur.y][cur.x] + 1;
              queue[tail].x = nx;
              queue[tail].y = ny;
              tail++;
            }
          }
        }

        free(queue);
      }
    }
  }

  return dist_dot;
}

/**
 * @brief Exécute un parcours en largeur (BFS) depuis la position de Pacman.
 *
 * @details Stratégie de résolution :
 * Calcule en une passe les distances minimales de Pacman et la première direction à prendre
 * depuis (px, py) sur les cases praticables (sans WALL ni DOOR).
 * Si dist_ghost est fourni (non NULL) avec safety_margin >= 0, n'accepte que les cases
 * où Pacman arrive avant les fantômes (dist_pac + safety_margin <= dist_ghost).
 *
 * @param map            Carte ASCII (ou NULL pour tester la praticabilité via weight_map).
 * @param weight_map     Matrice des poids (utilisée si map vaut NULL).
 * @param xmax           Largeur de la carte (xsize).
 * @param ymax           Hauteur de la carte (ysize).
 * @param px             Abscisse actuelle de Pacman.
 * @param py             Ordonnée actuelle de Pacman.
 * @param dist_ghost     Matrice dist_ghost[y][x] (ou NULL pour un BFS sans filtre fantôme).
 * @param safety_margin  Marge de sécurité par rapport aux fantômes.
 * @return Structure bfs_map contenant les matrices dist et first_dir (valid = true si OK).
 */
static bfs_map run_pacman_bfs(
    char **map,
    int **weight_map,
    int xmax,
    int ymax,
    int px,
    int py,
    int **dist_ghost,
    int safety_margin) {
  bfs_map res;
  res.dist = NULL;
  res.first_dir = NULL;
  res.valid = false;

  bool start_ok = false;
  if (px >= 0 && px < xmax && py >= 0 && py < ymax) {
    if (map != NULL) {
      start_ok = is_walkable(map, px, py);
    } else if (weight_map != NULL && weight_map[py][px] != -1) {
      start_ok = true;
    }
  }

  if (start_ok) {
    int **dist_pac = create_int_grid(xmax, ymax, INT_MAX);
    int **first_dir = create_int_grid(xmax, ymax, -1);
    point *queue = malloc(xmax * ymax * sizeof(point));

    if (dist_pac != NULL && first_dir != NULL && queue != NULL) {
      int head = 0;
      int tail = 0;

      // Initialisation à 1 source : la position actuelle de Pacman
      dist_pac[py][px] = 0;
      queue[tail].x = px;
      queue[tail].y = py;
      tail++;

      while (head < tail) {
        point curr = queue[head];
        head++;

        for (int dir = 0; dir < 4; dir++) {
          int nx = 0;
          int ny = 0;
          get_next_position(curr.x, curr.y, xmax, ymax, (direction)dir, &nx, &ny);

          bool walkable = false;
          if (map != NULL) {
            walkable = is_walkable(map, nx, ny);
          } else if (weight_map != NULL && weight_map[ny][nx] != -1) {
            walkable = true;
          }

          if (walkable && dist_pac[ny][nx] == INT_MAX) {
            int next_dist = dist_pac[curr.y][curr.x] + 1;

            // Filtre optionnel de sécurité face aux fantômes
            if (dist_ghost == NULL || next_dist + safety_margin <= dist_ghost[ny][nx]) {
              dist_pac[ny][nx] = next_dist;

              // Mémorisation de la première direction prise depuis (px, py)
              if (curr.x == px && curr.y == py) {
                first_dir[ny][nx] = dir;
              } else {
                first_dir[ny][nx] = first_dir[curr.y][curr.x];
              }

              queue[tail].x = nx;
              queue[tail].y = ny;
              tail++;
            }
          }
        }
      }

      free(queue);
      res.dist = dist_pac;
      res.first_dir = first_dir;
      res.valid = true;
    } else {
      free(queue);
      free_int_grid(first_dir, ymax);
      free_int_grid(dist_pac, ymax);
    }
  }

  return res;
}

/**
 * @brief Détermine la meilleure direction de fuite ou de repli sûr.
 *
 * @details Stratégie de résolution :
 * Lance deux parcours en largeur depuis (px, py) : l'un avec la contrainte
 * dist_pac + safety_margin <= dist_ghost et l'autre avec une marge de 2 cases
 * (dist_pac + 2 <= dist_ghost). Regroupe ensuite les résultats pour chacune des
 * 4 directions possibles : accès aux boucles du labyrinthe, nombre de cases sûres,
 * carrefours, sortie éventuelle d'impasse, distance aux fantômes et proximité aux
 * points restants (dist_dot). Prend une énergie 'O' sûre si un fantôme menace de près
 * ou si l'énergie est juste à côté, et pénalise les demi-tours inutiles via lastdirection.
 *
 * @param map            La carte du jeu (tableau 2D de caractères).
 * @param xmax           Largeur de la carte (xsize).
 * @param ymax           Hauteur de la carte (ysize).
 * @param px             Abscisse actuelle de Pacman.
 * @param py             Ordonnée actuelle de Pacman.
 * @param dist_ghost     Matrice des distances minimales aux fantômes.
 * @param weight_map     Matrice des poids de la carte ('.', 'O', murs = -1).
 * @param dist_dot       Matrice des distances au point le plus proche.
 * @param dead_ends      Informations sur les impasses et leur sortie.
 * @param energies       Tableau des positions des énergies 'O'.
 * @param nb_energies    Nombre d'énergies trouvées dans energies.
 * @param danger_radius  Rayon de danger autour des fantômes.
 * @param lastdirection  Dernière direction jouée par Pacman (-1 au tour 0).
 * @param safety_margin  Marge de sécurité minimale (>= 1) par rapport aux fantômes.
 * @return Direction de fuite choisie parmi NORTH, EAST, SOUTH, WEST.
 */
static direction find_escape_direction(
    char **map,
    int xmax,
    int ymax,
    int px,
    int py,
    int **dist_ghost,
    int **weight_map,
    int **dist_dot,
    const dead_end_map *dead_ends,
    const object energies[],
    int nb_energies,
    int danger_radius,
    direction lastdirection,
    int safety_margin) {
  direction best_dir = NORTH;

  if (map != NULL && px >= 0 && px < xmax && py >= 0 && py < ymax) {
    bool has_walkable = false;
    int fallback_best_score = INT_MIN;
    bool in_danger = false;
    if (dist_ghost != NULL && dist_ghost[py][px] <= danger_radius) {
      in_danger = true;
    }

    // Plan B si aucune zone sûre n'est accessible : choisit le voisin immédiat le plus sûr
    for (int dir = 0; dir < 4; dir++) {
      int nx = 0;
      int ny = 0;
      get_next_position(px, py, xmax, ymax, (direction)dir, &nx, &ny);

      if (is_walkable(map, nx, ny)) {
        int gdist = xmax + ymax;
        if (dist_ghost != NULL && dist_ghost[ny][nx] != INT_MAX) {
          gdist = dist_ghost[ny][nx];
        }
        int deg = count_walkable_neighbors(map, nx, ny, xmax, ymax);
        int score = 100 * gdist + 5 * deg;

        if (dead_ends != NULL && dead_ends->valid && dead_ends->exit_dist[ny][nx] == 0) {
          score += 20;
        }
        if ((int)lastdirection == dir) {
          score += 4;
        }
        if (is_opposite_direction((direction)dir, lastdirection)) {
          score -= 5;
        }

        if (!has_walkable || score > fallback_best_score) {
          fallback_best_score = score;
          best_dir = (direction)dir;
          has_walkable = true;
        }
      }
    }

    // Calcul des zones sûres à marge safety_margin (1) et à marge confortable (2)
    bfs_map bfs = run_pacman_bfs(map, weight_map, xmax, ymax, px, py, dist_ghost, safety_margin);
    bfs_map bfs_m2 = run_pacman_bfs(map, weight_map, xmax, ymax, px, py, dist_ghost, 2);

    if (bfs.valid) {
      int safe_count[4] = {0, 0, 0, 0};
      int safe_m2_count[4] = {0, 0, 0, 0};
      int safe_loops[4] = {0, 0, 0, 0};
      int safe_junc[4] = {0, 0, 0, 0};
      int max_gdist[4] = {0, 0, 0, 0};
      int min_dot_dist[4];
      int energy_dist[4];

      for (int i = 0; i < 4; i++) {
        min_dot_dist[i] = INT_MAX;
        energy_dist[i] = INT_MAX;
      }

      // Cumul des compteurs pour chacune des 4 directions de départ depuis (px, py)
      for (int cy = 0; cy < ymax; cy++) {
        for (int cx = 0; cx < xmax; cx++) {
          int d_pac = bfs.dist[cy][cx];
          int dir = bfs.first_dir[cy][cx];
          if (d_pac > 0 && d_pac != INT_MAX && dir >= 0 && dir < 4) {
            int gdist = xmax + ymax;
            if (dist_ghost != NULL && dist_ghost[cy][cx] != INT_MAX) {
              gdist = dist_ghost[cy][cx];
            }

            bool in_loop = true;
            if (dead_ends != NULL && dead_ends->valid && dead_ends->exit_dist[cy][cx] > 0) {
              in_loop = false;
            }

            bool exit_ok = true;
            // Dans une impasse, vérifie qu'on peut ressortir jusqu'à la boucle avant le fantôme
            if (!in_loop && dist_ghost != NULL) {
              int ex = dead_ends->exit_x[cy][cx];
              int ey = dead_ends->exit_y[cy][cx];
              if (ex >= 0 && ey >= 0 && dist_ghost[ey][ex] != INT_MAX &&
                  d_pac + dead_ends->exit_dist[cy][cx] + 1 > dist_ghost[ey][ex]) {
                exit_ok = false;
              }
            }

            if (exit_ok) {
              safe_count[dir]++;
              if (gdist > max_gdist[dir]) {
                max_gdist[dir] = gdist;
              }
            }

            if (in_loop) {
              safe_loops[dir]++;
              if (count_walkable_neighbors(map, cx, cy, xmax, ymax) >= 3) {
                safe_junc[dir]++;
              }
              if (dist_dot != NULL && dist_dot[cy][cx] < min_dot_dist[dir]) {
                min_dot_dist[dir] = dist_dot[cy][cx];
              }
            }
          }

          if (bfs_m2.valid) {
            int d2 = bfs_m2.dist[cy][cx];
            int dir2 = bfs_m2.first_dir[cy][cx];
            if (d2 > 0 && d2 != INT_MAX && dir2 >= 0 && dir2 < 4) {
              bool in_loop2 = true;
              if (dead_ends != NULL && dead_ends->valid && dead_ends->exit_dist[cy][cx] > 0) {
                in_loop2 = false;
              }
              if (in_loop2) {
                safe_m2_count[dir2]++;
              }
            }
          }
        }
      }

      // Distance vers la boule d'énergie 'O' sûre la plus proche dans chaque direction
      for (int i = 0; energies != NULL && i < nb_energies; i++) {
        if (energies[i].present) {
          int ex = energies[i].x;
          int ey = energies[i].y;
          if (ex >= 0 && ex < xmax && ey >= 0 && ey < ymax && bfs.dist[ey][ex] != INT_MAX) {
            int dir = bfs.first_dir[ey][ex];
            if (dir >= 0 && dir < 4 && bfs.dist[ey][ex] < energy_dist[dir]) {
              energy_dist[dir] = bfs.dist[ey][ex];
            }
          }
        }
      }

      // Si danger immédiat (ou 'O' juste à côté), fonce vers la boule d'énergie sûre
      int best_energy_dir = -1;
      int best_energy_dist = INT_MAX;
      int total_safe_loops = safe_loops[0] + safe_loops[1] + safe_loops[2] + safe_loops[3];
      bool urgent_energy = (total_safe_loops <= 6);
      if (dist_ghost != NULL && dist_ghost[py][px] <= 4) {
        urgent_energy = true;
      }

      if (in_danger || total_safe_loops <= 4) {
        for (int dir = 0; dir < 4; dir++) {
          if (energy_dist[dir] < best_energy_dist && (urgent_energy || energy_dist[dir] <= 4)) {
            best_energy_dist = energy_dist[dir];
            best_energy_dir = dir;
          }
        }
      }

      if (best_energy_dir != -1) {
        best_dir = (direction)best_energy_dir;
      } else {
        bool found_safe = false;
        int best_dir_score = INT_MIN;

        // Compare chacune des 4 directions candidates avec une grille de critères lisible
        for (int dir = 0; dir < 4; dir++) {
          int nx = 0;
          int ny = 0;
          get_next_position(px, py, xmax, ymax, (direction)dir, &nx, &ny);

          if (is_walkable(map, nx, ny) && (safe_count[dir] > 0 || safe_loops[dir] > 0)) {
            int g_imm = xmax + ymax;
            if (dist_ghost != NULL && dist_ghost[ny][nx] != INT_MAX) {
              g_imm = dist_ghost[ny][nx];
            }

            int score = 0;

            // Priorité 1 : pouvoir rejoindre une boucle pour ne pas se faire coincer
            if (safe_loops[dir] > 0) {
              score += 2500;
            }
            // Priorité 2 : disposer d'au moins une case avec 2 coups d'avance
            if (safe_m2_count[dir] > 0) {
              score += 900;
            }
            // Priorité 3 : si Pacman est déjà dans une impasse, progresser vers la sortie
            if (dead_ends != NULL && dead_ends->valid) {
              int cur_exit = dead_ends->exit_dist[py][px];
              int next_exit = dead_ends->exit_dist[ny][nx];
              if (cur_exit > 0 && next_exit < cur_exit) {
                score += 400;
              }
            }

            // Taille de la zone sûre, nombre de carrefours et distance aux fantômes
            score += 35 * min_value(safe_m2_count[dir], 60);
            score += 25 * min_value(safe_loops[dir], 60);
            score += 15 * min_value(safe_count[dir], 60);
            score += 35 * min_value(safe_junc[dir], 10);
            score += 45 * min_value(g_imm, 8);
            score += 15 * min_value(max_gdist[dir], 20);

            // Rapprochement vers les points restants en repli (ou en fuite si le pas reste dégagé)
            if (safe_loops[dir] > 0 && min_dot_dist[dir] < INT_MAX) {
              int cap_dot = min_value(min_dot_dist[dir], 40);
              if (!in_danger) {
                score -= 8 * cap_dot;
              } else if (g_imm >= 3) {
                score -= 2 * cap_dot;
              }
            }

            // Continuité de direction pour éviter les allers-retours (plus forte en danger)
            if ((int)lastdirection == dir) {
              if (in_danger) {
                score += 40;
              } else {
                score += 15;
              }
            }
            if (is_opposite_direction((direction)dir, lastdirection)) {
              if (in_danger) {
                score -= 180;
              } else {
                score -= 45;
              }
            }

            if (!found_safe || score > best_dir_score) {
              best_dir_score = score;
              best_dir = (direction)dir;
              found_safe = true;
            }
          }
        }
      }

      free_int_grid(bfs.first_dir, ymax);
      free_int_grid(bfs.dist, ymax);
    }

    if (bfs_m2.valid) {
      free_int_grid(bfs_m2.first_dir, ymax);
      free_int_grid(bfs_m2.dist, ymax);
    }
  }

  return best_dir;
}

/**
 * @brief Recherche la direction pour chasser un fantôme en mode énergie par BFS.
 *
 * @details Stratégie de résolution :
 * Lorsque Pacman est en mode énergie, lance run_pacman_bfs depuis (px, py) pour calculer
 * la distance réelle vers chaque fantôme présent. Cible le fantôme le plus proche
 * atteignable avec une marge avant l'expiration de l'énergie (et dans un rayon maximal
 * de 6 cases afin de ne pas traverser toute la carte vers l'enclos des fantômes).
 * En cas d'égalité de distance, évite les demi-tours grâce à lastdirection.
 *
 * @param map                      La carte du jeu (tableau 2D de caractères).
 * @param xmax                     Largeur de la carte (xsize).
 * @param ymax                     Hauteur de la carte (ysize).
 * @param px                       Abscisse actuelle de Pacman.
 * @param py                       Ordonnée actuelle de Pacman.
 * @param ghosts                   Tableau des fantômes localisés.
 * @param nb_ghosts                Nombre de fantômes dans le tableau.
 * @param remaining_energy_rounds  Nombre de tours restants en mode énergie.
 * @param lastdirection            Dernière direction jouée (pour départager les égalités).
 * @param[out] out_dir             Direction vers le fantôme ciblé si trouvé.
 * @return true si un fantôme atteignable à temps a été ciblé, false sinon.
 */
static bool find_chase_direction(
    char **map,
    int xmax,
    int ymax,
    int px,
    int py,
    const object ghosts[],
    int nb_ghosts,
    int remaining_energy_rounds,
    direction lastdirection,
    direction *out_dir) {
  bool res = false;

  if (map != NULL && ghosts != NULL && out_dir != NULL && remaining_energy_rounds > 0) {
    // BFS sans contrainte fantôme car Pacman est temporairement invincible
    bfs_map bfs = run_pacman_bfs(map, NULL, xmax, ymax, px, py, NULL, 0);
    if (bfs.valid) {
      int best_ghost_dist = INT_MAX;
      bool best_is_rev = true;

      for (int i = 0; i < nb_ghosts; i++) {
        if (ghosts[i].present) {
          int gx = ghosts[i].x;
          int gy = ghosts[i].y;

          if (gx >= 0 && gx < xmax && gy >= 0 && gy < ymax) {
            int d_ghost = bfs.dist[gy][gx];
            // Les fantômes avancent à demi-vitesse en mode énergie : on garde une marge avant la fin
            bool reachable_in_time = (d_ghost == 1 && remaining_energy_rounds >= 2) ||
                                     (d_ghost >= 2 && d_ghost <= 6 && d_ghost * 2 + 2 <= remaining_energy_rounds);

            if (d_ghost != INT_MAX && bfs.first_dir[gy][gx] != -1 && reachable_in_time) {
              direction cand = (direction)bfs.first_dir[gy][gx];
              bool cand_rev = is_opposite_direction(cand, lastdirection);

              // Préfère le fantôme le plus proche, puis celui qui évite un demi-tour
              if (d_ghost < best_ghost_dist || (d_ghost == best_ghost_dist && best_is_rev && !cand_rev)) {
                best_ghost_dist = d_ghost;
                best_is_rev = cand_rev;
                *out_dir = cand;
                res = true;
              }
            }
          }
        }
      }

      free_int_grid(bfs.first_dir, ymax);
      free_int_grid(bfs.dist, ymax);
    }
  }

  return res;
}

/**
 * @brief Recherche la direction vers le point à collecter le plus intéressant par BFS.
 *
 * @details Stratégie de résolution :
 * Parcourt les cases accessibles depuis (px, py) via run_pacman_bfs (avec la marge 1
 * si dist_ghost est fourni) pour trouver la cible (weight_map > 0) de meilleur rapport
 * poids / distance. Rejette les cibles situées dans une impasse si Pacman n'a pas le temps
 * d'y entrer et d'en ressortir avant l'arrivée d'un fantôme à la sortie. Effectue deux
 * passes : la passe 0 évite d'entrer dans danger_radius, la passe 1 sert de repli.
 *
 * @param map            La carte du jeu (tableau 2D de caractères).
 * @param xmax           Largeur de la carte (xsize).
 * @param ymax           Hauteur de la carte (ysize).
 * @param px             Abscisse actuelle de Pacman.
 * @param py             Ordonnée actuelle de Pacman.
 * @param weight_map     Matrice des poids de la carte ('.' -> VIRGIN_PATH_SCORE, murs = -1).
 * @param dist_ghost     Matrice dist_ghost[y][x], ou NULL en mode énergie.
 * @param dead_ends      Informations sur les impasses et leur sortie.
 * @param danger_radius  Rayon de danger autour des fantômes.
 * @param lastdirection  Dernière direction jouée (pour départager les égalités).
 * @param[out] out_dir   Direction retenue pour l'exploration.
 * @return true si une cible d'exploration a été trouvée, false sinon.
 */
static bool find_explore_direction(
    char **map,
    int xmax,
    int ymax,
    int px,
    int py,
    int **weight_map,
    int **dist_ghost,
    const dead_end_map *dead_ends,
    int danger_radius,
    direction lastdirection,
    direction *out_dir) {
  bool res = false;

  if (weight_map != NULL && out_dir != NULL) {
    int margin = 0;
    if (dist_ghost != NULL) {
      margin = 1;
    }

    bfs_map bfs = run_pacman_bfs(map, weight_map, xmax, ymax, px, py, dist_ghost, margin);
    if (bfs.valid) {
      // Passe 0 : privilégie les cibles qui ne font pas entrer tout de suite dans danger_radius
      // Passe 1 : autorise toute cible sûre si la passe 0 n'en a trouvé aucune
      for (int pass = 0; pass < 2 && !res; pass++) {
        double best_ratio = -1.0;
        int best_dist = 1;
        bool best_is_rev = true;
        int best_clearance = -1;

        for (int cy = 0; cy < ymax; cy++) {
          for (int cx = 0; cx < xmax; cx++) {
            int d_pac = bfs.dist[cy][cx];
            int dir = bfs.first_dir[cy][cx];

            if (d_pac > 0 && d_pac != INT_MAX && dir != -1 && weight_map[cy][cx] > 0) {
              bool target_ok = true;

              // Vérification d'aller-retour dans les impasses : temps aller + retour <= dist_ghost(sortie)
              if (dist_ghost != NULL && dead_ends != NULL && dead_ends->valid &&
                  dead_ends->exit_dist[cy][cx] > 0) {
                int ex = dead_ends->exit_x[cy][cx];
                int ey = dead_ends->exit_y[cy][cx];
                if (ex >= 0 && ey >= 0 && dist_ghost[ey][ex] != INT_MAX &&
                    d_pac + dead_ends->exit_dist[cy][cx] + 1 > dist_ghost[ey][ex]) {
                  target_ok = false;
                }
              }

              // En passe 0, évite de franchir volontairement la limite danger_radius vers un fantôme
              if (target_ok && pass == 0 && dist_ghost != NULL && map != NULL) {
                int nx = 0;
                int ny = 0;
                get_next_position(px, py, xmax, ymax, (direction)dir, &nx, &ny);
                if (dist_ghost[py][px] > danger_radius && dist_ghost[ny][nx] <= danger_radius) {
                  target_ok = false;
                }
              }

              if (target_ok) {
                direction cand = (direction)dir;
                bool cand_rev = is_opposite_direction(cand, lastdirection);
                int clearance = 0;
                if (dist_ghost != NULL) {
                  clearance = dist_ghost[cy][cx];
                }

                // Comparaison du rapport poids / distance
                double ratio = (double)weight_map[cy][cx] / (double)d_pac;
                double diff = ratio - best_ratio;
                bool better = false;

                if (!res || diff > 1e-9) {
                  better = true;
                } else if (diff > -1e-9) {
                  // À ratio égal : distance la plus courte, puis continuité, puis meilleur dégagement
                  if (d_pac < best_dist) {
                    better = true;
                  } else if (d_pac == best_dist && best_is_rev && !cand_rev) {
                    better = true;
                  } else if (d_pac == best_dist && best_is_rev == cand_rev && clearance > best_clearance) {
                    better = true;
                  }
                }

                if (better) {
                  best_ratio = ratio;
                  best_dist = d_pac;
                  best_is_rev = cand_rev;
                  best_clearance = clearance;
                  *out_dir = cand;
                  res = true;
                }
              }
            }
          }
        }
      }

      free_int_grid(bfs.first_dir, ymax);
      free_int_grid(bfs.dist, ymax);
    }
  }

  return res;
}
