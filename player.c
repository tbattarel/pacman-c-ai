/**
 * @file player.c
 * @author BATTAREL Tao
 * @brief Intelligence Artificielle pour le jeu Pacman (Projet INFO 1 - ENSSAT).
 * @details Ce fichier contient la fonction principale pacman() ainsi que l'ensemble
 *          des sous-modules permettant l'analyse topologique du labyrinthe par parcours
 *          en largeur, l'évaluation du danger (fantômes) et la prise de décision.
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

typedef struct object
{
  int x;
  int y;
  bool present;
} object;

typedef struct point
{
  int x;
  int y;
} point;

typedef struct bfs_map
{
  int **dist;
  int **first_dir;
  bool valid;
} bfs_map;

typedef struct dead_end_map
{
  int **exit_dist;
  int **mouth_x;
  int **mouth_y;
  bool valid;
} dead_end_map;

// put the prototypes of your additional functions/procedures below
// Using static functions because they are only used within this file
static void directionprinter(direction d);

static void get_next_position(int x, int y, int xsize, int ysize, direction d, int *nx, int *ny);

static bool is_walkable(char **map, int x, int y);

static bool is_opposite_direction(direction d, direction lastdirection);

static void object_coordinates(char **map, char caract, int xmax, int ymax, object *entity);

static int **create_weight_map(char **map, int xmax, int ymax);

static void free_weight_map(int **weight_map, int ymax);

// Algo prototype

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
 * appels : localise les 4 fantômes et les boules d'énergie 'O', puis génère la carte
 * des poids (weight_map), la matrice des distances aux fantômes (dist_ghost), l'analyse
 * topologique des impasses (dead_ends) et les distances aux cibles (dist_dot).
 * Applique ensuite une cascade de décisions hiérarchisée :
 * 1) Chasser un fantôme proche si Pacman est en mode énergie et a le temps de l'atteindre ;
 * 2) Fuir par Voronoï (marge 1 et 2, accès 2-core, anti-oscillation) si un fantôme est
 *    dans danger_radius (ou <= 3 en fin de mode énergie avec <= 4 tours restants) ;
 * 3) Explorer la cible '.' ou 'O' de meilleur rapport poids / distance (sans craindre
 *    les fantômes tant qu'il reste > 4 tours d'énergie, avec contrôle aller-retour des impasses) ;
 * 4) Se replier en zone sûre tout en se rapprochant des cibles restantes (dist_dot).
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
)
{
  direction d = NORTH; // Direction par défaut retournée au moteur

  // 1. Localisation des fantômes et des boules d'énergie ('O') sur la carte courante
  object blinky, inky, pynky, clyde;
  object energies[MAX_ENERGIES];
  int nb_energies = 0;

  object_coordinates(map, GHOST1, xsize, ysize, &blinky);
  object_coordinates(map, GHOST2, xsize, ysize, &inky);
  object_coordinates(map, GHOST3, xsize, ysize, &pynky);
  object_coordinates(map, GHOST4, xsize, ysize, &clyde);

  // Remplissage du tableau des énergies ('O') avec borne MAX_ENERGIES
  for (int ey = 0; ey < ysize && nb_energies < MAX_ENERGIES; ey++)
  {
    for (int ex = 0; ex < xsize && nb_energies < MAX_ENERGIES; ex++)
    {
      if (map[ey][ex] == ENERGY)
      {
        energies[nb_energies].x = ex;
        energies[nb_energies].y = ey;
        energies[nb_energies].present = true;
        nb_energies++;
      }
    }
  }
  for (int i = nb_energies; i < MAX_ENERGIES; i++)
  {
    energies[i].x = -1;
    energies[i].y = -1;
    energies[i].present = false;
  }

  // 2. Construction des matrices d'analyse pour le tour courant
  int **weight_map = create_weight_map(map, xsize, ysize);
  object ghosts[NB_FANTOMES] = {blinky, inky, pynky, clyde};
  int **dist_ghost = compute_ghost_distances(map, xsize, ysize, ghosts, NB_FANTOMES);
  dead_end_map dead_ends = create_dead_end_map(map, xsize, ysize);
  int **dist_dot = compute_dot_distances(map, weight_map, xsize, ysize);

  // Affichages détaillés uniquement lorsque le mode debug du moteur est activé
  if (DEBUG)
  {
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
    if (north)
    {
      directionprinter(NORTH);
      printf(" ");
    }
    if (east)
    {
      directionprinter(EAST);
      printf(" ");
    }
    if (south)
    {
      directionprinter(SOUTH);
      printf(" ");
    }
    if (west)
      directionprinter(WEST);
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
           pynky.x, pynky.y, pynky.present,
           clyde.x, clyde.y, clyde.present,
           door.x, door.y);
    printf("Energies trouvees (%d):", nb_energies);
    for (int i = 0; i < nb_energies; i++)
    {
      printf(" (%d,%d)", energies[i].x, energies[i].y);
    }
    printf("\n");

    if (weight_map != NULL)
    {
      int unexplored_count = 0;
      for (int cy = 0; cy < ysize; cy++)
      {
        for (int cx = 0; cx < xsize; cx++)
        {
          if (weight_map[cy][cx] == VIRGIN_PATH_SCORE)
          {
            unexplored_count++;
          }
        }
      }
      printf("Cases '.' inexplorees dans weight_map : %d\n", unexplored_count);
    }

    if (dead_ends.valid && dist_dot != NULL)
    {
      printf("Sortie 2-core locale : dist=%d | Dist cible la plus proche : %d\n",
             dead_ends.exit_dist[y][x], dist_dot[y][x]);
    }

    if (dist_ghost != NULL)
    {
      printf("Distance au fantome le plus proche : %d\n", dist_ghost[y][x]);
      printf("Carte dist_ghost :\n");
      for (int cy = 0; cy < ysize; cy++)
      {
        for (int cx = 0; cx < xsize; cx++)
        {
          if (dist_ghost[cy][cx] == INT_MAX)
          {
            printf("  *");
          }
          else
          {
            printf("%3d", dist_ghost[cy][cx]);
          }
        }
        printf("\n");
      }
    }
  }

  // 3. Cascade stratégique : Chasse (si énergie) -> Fuite (si danger) -> Exploration -> Repli sûr
  const int danger_radius = 6;
  bool decision_made = false;

  // Priorité 1 : en mode énergie, tente d'intercepter un fantôme à portée
  if (energy)
  {
    decision_made = find_chase_direction(
        map, xsize, ysize, x, y, ghosts, NB_FANTOMES, remainingenergymoderounds, lastdirection, &d);
  }

  // Priorité 2 : hors invincibilité (ou à l'approche de la fin d'énergie), fuit si un fantôme menace
  if (!decision_made && dist_ghost != NULL &&
      ((!energy && dist_ghost[y][x] <= danger_radius) ||
       (energy && remainingenergymoderounds <= 4 && dist_ghost[y][x] <= 3)))
  {
    d = find_escape_direction(
        map, xsize, ysize, x, y, dist_ghost, weight_map, dist_dot, &dead_ends,
        energies, nb_energies, danger_radius, lastdirection, 1);
    decision_made = true;
  }

  // Priorité 3 : exploration des points (sans craindre les fantômes tant qu'il reste > 4 tours d'énergie)
  if (!decision_made)
  {
    int **explore_ghost_dist = (energy && remainingenergymoderounds > 4) ? NULL : dist_ghost;
    decision_made = find_explore_direction(
        map, xsize, ysize, x, y, weight_map, explore_ghost_dist, &dead_ends,
        danger_radius, lastdirection, &d);
  }

  // Priorité 4 : repli sécurisé (marge 1) guidé vers les cibles restantes
  if (!decision_made)
  {
    d = find_escape_direction(
        map, xsize, ysize, x, y, dist_ghost, weight_map, dist_dot, &dead_ends,
        energies, nb_energies, danger_radius, lastdirection, 1);
  }

  if (DEBUG)
  {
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
 * Utilise un aiguillage switch sur la valeur de l'énumération compass afin
 * d'afficher la chaîne correspondante lors des traces de débogage.
 *
 * @param d  Direction à afficher (NORTH, EAST, SOUTH ou WEST).
 */
static void directionprinter(direction d)
{
  // Correspondance directe entre chaque valeur de direction et son libellé
  switch (d)
  {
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
 * SOUTH, WEST), puis on utilise l'opérateur modulo : (coord + decalage + taille) % taille.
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
  // Initialisation de la position actuelle
  *nx = x;
  *ny = y;
  // application du decalage
  switch (d) {
    case NORTH:
      *ny = (y - 1 + ysize) % ysize;
      break;
    case EAST:
      *nx = (x + 1) % xsize;
      break;
    case SOUTH:
      *ny = (y + 1) % ysize; // Descend d'une ligne (ou passe au bord sud si y == 0)
      break;
    case WEST:
      *nx = (x - 1 + xsize) % xsize; // Recule d'une colonne à gauche (ou passe à xsize - 1 si x == 0)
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
 * Vérifie d'abord que lastdirection est valide (entre NORTH=0 et WEST=3, car le moteur
 * passe -1 au tout premier tour). Compare ensuite d à l'opposé (lastdirection + 2) % 4
 * selon l'ordre cyclique de l'énumération compass.
 *
 * @param d              Direction candidate à tester.
 * @param lastdirection  Dernière direction jouée par Pacman (-1 au tour 0).
 * @return true si d inverse exactement lastdirection, false sinon.
 */
static bool is_opposite_direction(direction d, direction lastdirection)
{
  int last = (int)lastdirection;

  // Au premier tour (lastdirection == -1), aucun demi-tour n'est possible
  if (last < 0 || last > 3)
  {
    return false;
  }

  // NORTH(0)<->SOUTH(2) et EAST(1)<->WEST(3) diffèrent de 2 modulo 4
  return ((int)d == ((last + 2) % 4));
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
static void object_coordinates(char **map, char caract, int xmax, int ymax, object *entity)
{
  // Valeurs sûres si l'entité est absente de la carte
  entity->x = -1;
  entity->y = -1;
  entity->present = false;

  int y = 0;
  while (!entity->present && y < ymax)
  {
    int x = 0; // Remis à 0 à chaque nouvelle ligne
    while (!entity->present && x < xmax)
    {
      if (map[y][x] == caract)
      {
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
 * @brief Construit une matrice 2D des poids de la carte pour le BFS d'exploration.
 *
 * @details Stratégie de résolution :
 * Alloue dynamiquement un tableau 2D de même dimension que map (ysize x xmax)
 * afin de traduire chaque caractère ASCII en poids exploitable pour la recherche de chemin :
 * - Les murs (WALL) et la porte des fantômes (DOOR) valent -1 (infranchissables).
 * - Les cases inexplorées (VIRGIN_PATH, '.') reçoivent un poids prioritaire (VIRGIN_PATH_SCORE).
 * - Les boules d'énergie (ENERGY, 'O') reçoivent un poids faible (ENERGY_EXPLORE_WEIGHT)
 *   pour éviter de les gaspiller prématurément avant d'avoir collecté les points voisins.
 * - Les cases déjà explorées ou occupées (PATH, PACMAN, fantômes) reçoivent 0.
 *
 * @param map   La carte du jeu (tableau 2D de caractères).
 * @param xmax  Largeur de la carte (nombre de colonnes).
 * @param ymax  Hauteur de la carte (nombre de lignes).
 * @return Pointeur vers la matrice 2D allouée (weight_map[y][x]), ou NULL en cas d'échec.
 */
static int **create_weight_map(char **map, int xmax, int ymax)
{
  if (ymax <= 0 || xmax <= 0)
  {
    return NULL;
  }

  // Allocation initialisée à NULL du tableau de pointeurs de lignes (sûreté analyse statique)
  int **weights = calloc((size_t)ymax, sizeof(int *));
  if (weights == NULL)
  {
    return NULL;
  }

  // Allocation et remplissage ligne par ligne [y][x]
  for (int cy = 0; cy < ymax; cy++)
  {
    weights[cy] = malloc((size_t)xmax * sizeof(int));
    if (weights[cy] == NULL)
    {
      // Nettoyage en cas d'échec d'allocation
      free_weight_map(weights, cy);
      return NULL;
    }

    for (int cx = 0; cx < xmax; cx++)
    {
      char cell = map[cy][cx];
      if (cell == WALL || cell == DOOR)
      {
        weights[cy][cx] = -1; // Case bloquée pour Pacman
      }
      else if (cell == VIRGIN_PATH)
      {
        weights[cy][cx] = VIRGIN_PATH_SCORE; // Poids prioritaire pour case inexplorée '.'
      }
      else if (cell == ENERGY)
      {
        weights[cy][cx] = ENERGY_EXPLORE_WEIGHT; // Poids modéré pour préserver 'O' face aux fantômes
      }
      else
      {
        weights[cy][cx] = 0; // Case déjà explorée (' ') ou autre entité franchissable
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
static void free_weight_map(int **weight_map, int ymax)
{
  if (weight_map == NULL)
  {
    return;
  }

  // Libération de chaque ligne avant le tableau principal
  for (int cy = 0; cy < ymax; cy++)
  {
    free(weight_map[cy]);
  }
  free(weight_map);
}


/**
 * @brief Alloue et initialise une matrice 2D d'entiers de taille ymax x xmax.
 *
 * @details Stratégie de résolution :
 * Alloue dynamiquement un tableau 2D indexé en [y][x] (comme map et weight_map)
 * et remplit chaque case avec init_value (ex. -1 ou INT_MAX pour marquer les
 * sommets non encore visités avant un parcours BFS).
 *
 * @param xmax        Largeur de la grille (nombre de colonnes).
 * @param ymax        Hauteur de la grille (nombre de lignes).
 * @param init_value  Valeur initiale affectée à chaque case.
 * @return Pointeur vers la matrice 2D allouée, ou NULL en cas d'erreur d'allocation.
 */
static int **create_int_grid(int xmax, int ymax, int init_value)
{
  if (ymax <= 0 || xmax <= 0)
  {
    return NULL;
  }

  // Allocation du tableau de pointeurs de lignes initialisé à NULL
  int **grid = calloc((size_t)ymax, sizeof(int *));
  if (grid == NULL)
  {
    return NULL;
  }

  // Allocation et initialisation ligne par ligne
  for (int y = 0; y < ymax; y++)
  {
    grid[y] = malloc((size_t)xmax * sizeof(int));
    if (grid[y] == NULL)
    {
      // Nettoyage des y lignes déjà allouées + du tableau principal
      free_int_grid(grid, y);
      return NULL;
    }

    for (int x = 0; x < xmax; x++)
    {
      grid[y][x] = init_value;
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
static void free_int_grid(int **grid, int ymax)
{
  if (grid != NULL)
  {
    for (int cy = 0; cy < ymax; cy++) // Free each line of the grid
    {
      free(grid[cy]);
    }
    free(grid);
  }
}

/**
 * @brief Calcule la carte des distances minimales aux fantômes par Multi-source BFS.
 *
 * @details Stratégie de résolution :
 * Modélise la grille torique comme le graphe des fantômes G_F (murs WALL bloqués,
 * porte DOOR autorisée, téléportations gérées par get_next_position).
 * Initialise une file FIFO en y plaçant simultanément tous les fantômes présents
 * à distance 0, puis propage les distances en largeur pour obtenir D_F(y, x).
 *
 * @param map        La carte du jeu (tableau 2D de caractères).
 * @param xmax       Largeur de la carte (xsize).
 * @param ymax       Hauteur de la carte (ysize).
 * @param ghosts     Tableau des fantômes localisés sur la carte.
 * @param nb_ghosts  Nombre d'entrées dans le tableau ghosts.
 * @return Matrice 2D dist_ghost[y][x] des distances au fantôme le plus proche, ou NULL.
 */
static int **compute_ghost_distances(char **map, int xmax, int ymax, const object ghosts[], int nb_ghosts)
{
  int **dist_ghost = create_int_grid(xmax, ymax, INT_MAX);
  if (dist_ghost != NULL) {
    point *queue = malloc((size_t)xmax * (size_t)ymax * sizeof(point));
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
          if (gx >= 0 && gx < xmax && gy >= 0 && gy < ymax && dist_ghost[gy][gx] != 0)
          {
            // Marquage à distance 0 sans doublon si deux fantômes coïncident
            dist_ghost[gy][gx] = 0;
            queue[tail].x = gx;
            queue[tail].y = gy;
            tail++;
          }
        }
      }
      while (head < tail) {
        point current = queue[head];
        head++;
        for (int dir = 0; dir < 4; dir++)
        {
          int nx = 0;
          int ny = 0;
          get_next_position(current.x, current.y, xmax, ymax, (direction)dir, &nx, &ny);

          // Un fantôme ne traverse pas les murs (WALL) mais peut passer par la porte (DOOR)
          if (map[ny][nx] != WALL && dist_ghost[ny][nx] == INT_MAX)
          {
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
 * @brief Calcule le degré de liberté d'une case dans le graphe de Pacman.
 *
 * @details Stratégie de résolution :
 * Compte combien des 4 directions (NORTH, EAST, SOUTH, WEST) autour de (cx, cy)
 * mènent à une case praticable par Pacman (ni WALL ni DOOR, téléportations incluses).
 * Permet d'identifier les culs-de-sac (degre <= 1) et les carrefours (degre >= 3).
 *
 * @param map   La carte du jeu (tableau 2D de caractères).
 * @param cx    Abscisse de la case évaluée.
 * @param cy    Ordonnée de la case évaluée.
 * @param xmax  Largeur de la carte (xsize).
 * @param ymax  Hauteur de la carte (ysize).
 * @return Nombre de sorties praticables autour de (cx, cy) dans [0, 4].
 */
static int count_walkable_neighbors(char **map, int cx, int cy, int xmax, int ymax)
{
  int degre = 0;

  // Test des 4 voisins cardinaux en gérant les tunnels via get_next_position
  for (int i = 0; i < 4; i++)
  {
    int nx = 0;
    int ny = 0;
    get_next_position(cx, cy, xmax, ymax, (direction)i, &nx, &ny);
    if (is_walkable(map, nx, ny))
    {
      degre++;
    }
  }
  return degre;
}

/**
 * @brief Analyse la topologie du labyrinthe pour extraire les impasses et leur sortie.
 *
 * @details Stratégie de résolution :
 * Applique un élagage itératif des feuilles de degré <= 1 (calcul du 2-core) sur
 * le graphe praticable G_P afin de séparer les cases appartenant à un cycle (au moins
 * deux sorties indépendantes) des branches sans issue. Lance ensuite un BFS depuis
 * toutes les cases du 2-core vers les cases élaguées pour mémoriser la distance
 * exacte de sortie exit_dist[y][x] ainsi que les coordonnées (mouth_x, mouth_y) de
 * l'entrée du 2-core permettant d'en ressortir.
 *
 * @param map   La carte du jeu (tableau 2D de caractères).
 * @param xmax  Largeur de la carte (xsize).
 * @param ymax  Hauteur de la carte (ysize).
 * @return Structure dead_end_map allouée (valid = true si l'analyse a réussi).
 */
static dead_end_map create_dead_end_map(char **map, int xmax, int ymax)
{
  dead_end_map de = {.exit_dist = NULL, .mouth_x = NULL, .mouth_y = NULL, .valid = false};
  if (map == NULL || xmax <= 0 || ymax <= 0)
  {
    return de;
  }

  int **deg = create_int_grid(xmax, ymax, -1);
  int **peeled = create_int_grid(xmax, ymax, 0);
  int **exit_dist = create_int_grid(xmax, ymax, 0);
  int **mouth_x = create_int_grid(xmax, ymax, -1);
  int **mouth_y = create_int_grid(xmax, ymax, -1);
  point *queue = malloc((size_t)xmax * (size_t)ymax * sizeof(point));

  if (deg != NULL && peeled != NULL && exit_dist != NULL &&
      mouth_x != NULL && mouth_y != NULL && queue != NULL)
  {
    int head = 0;
    int tail = 0;

    // Étape 1 : calcul des degrés initiaux et mise en file des feuilles (deg <= 1)
    for (int y = 0; y < ymax; y++)
    {
      for (int x = 0; x < xmax; x++)
      {
        if (is_walkable(map, x, y))
        {
          deg[y][x] = count_walkable_neighbors(map, x, y, xmax, ymax);
          if (deg[y][x] <= 1)
          {
            peeled[y][x] = 1;
            queue[tail].x = x;
            queue[tail].y = y;
            tail++;
          }
        }
      }
    }

    // Étape 2 : élagage itératif vers l'intérieur jusqu'à isoler le 2-core (cycles)
    while (head < tail)
    {
      point cur = queue[head++];
      for (int dir = 0; dir < 4; dir++)
      {
        int nx = 0;
        int ny = 0;
        get_next_position(cur.x, cur.y, xmax, ymax, (direction)dir, &nx, &ny);
        if (is_walkable(map, nx, ny) && peeled[ny][nx] == 0)
        {
          deg[ny][nx]--;
          if (deg[ny][nx] <= 1)
          {
            peeled[ny][nx] = 1;
            queue[tail].x = nx;
            queue[tail].y = ny;
            tail++;
          }
        }
      }
    }

    // Étape 3 : BFS multi-sources depuis le 2-core pour calculer exit_dist et l'entrée (mouth)
    head = 0;
    tail = 0;
    for (int y = 0; y < ymax; y++)
    {
      for (int x = 0; x < xmax; x++)
      {
        if (is_walkable(map, x, y) && peeled[y][x] == 0)
        {
          exit_dist[y][x] = 0;
          mouth_x[y][x] = x;
          mouth_y[y][x] = y;
          queue[tail].x = x;
          queue[tail].y = y;
          tail++;
        }
        else if (is_walkable(map, x, y))
        {
          exit_dist[y][x] = -1;
        }
      }
    }

    if (tail > 0)
    {
      while (head < tail)
      {
        point cur = queue[head++];
        for (int dir = 0; dir < 4; dir++)
        {
          int nx = 0;
          int ny = 0;
          get_next_position(cur.x, cur.y, xmax, ymax, (direction)dir, &nx, &ny);
          if (is_walkable(map, nx, ny) && exit_dist[ny][nx] == -1)
          {
            exit_dist[ny][nx] = exit_dist[cur.y][cur.x] + 1;
            // Propagation des coordonnées de la porte d'entrée sur le 2-core
            mouth_x[ny][nx] = mouth_x[cur.y][cur.x];
            mouth_y[ny][nx] = mouth_y[cur.y][cur.x];
            queue[tail].x = nx;
            queue[tail].y = ny;
            tail++;
          }
        }
      }
    }
    else
    {
      // Cas dégénéré sans cycle : on laisse exit_dist à 0 pour ne bloquer aucune case
      for (int y = 0; y < ymax; y++)
      {
        for (int x = 0; x < xmax; x++)
        {
          exit_dist[y][x] = 0;
        }
      }
    }

    de.exit_dist = exit_dist;
    de.mouth_x = mouth_x;
    de.mouth_y = mouth_y;
    de.valid = true;
  }
  else
  {
    free_int_grid(exit_dist, ymax);
    free_int_grid(mouth_x, ymax);
    free_int_grid(mouth_y, ymax);
  }

  free(queue);
  free_int_grid(deg, ymax);
  free_int_grid(peeled, ymax);
  return de;
}

/**
 * @brief Libère les grilles allouées pour la structure dead_end_map.
 *
 * @details Stratégie de résolution :
 * Libère successivement exit_dist, mouth_x et mouth_y via free_int_grid puis
 * réinitialise les pointeurs et le drapeau valid.
 *
 * @param de    Pointeur vers la structure dead_end_map à libérer.
 * @param ymax  Hauteur de la carte (ysize).
 */
static void free_dead_end_map(dead_end_map *de, int ymax)
{
  if (de == NULL)
  {
    return;
  }

  free_int_grid(de->exit_dist, ymax);
  free_int_grid(de->mouth_x, ymax);
  free_int_grid(de->mouth_y, ymax);
  de->exit_dist = NULL;
  de->mouth_x = NULL;
  de->mouth_y = NULL;
  de->valid = false;
}

/**
 * @brief Calcule la distance de chaque case à la cible ('.' ou 'O') la plus proche.
 *
 * @details Stratégie de résolution :
 * Lance un BFS multi-sources sur le graphe praticable de Pacman G_P en plaçant
 * toutes les cases de weight_map > 0 à distance 0. Permet en mode repli de
 * naviguer autour des zones sûres tout en se rapprochant des points restants.
 *
 * @param map         La carte du jeu (tableau 2D de caractères).
 * @param weight_map  Matrice des poids des cases à collecter.
 * @param xmax        Largeur de la carte (xsize).
 * @param ymax        Hauteur de la carte (ysize).
 * @return Matrice 2D dist_dot[y][x] des distances aux cibles, ou NULL si échec.
 */
static int **compute_dot_distances(char **map, int **weight_map, int xmax, int ymax)
{
  if (map == NULL || weight_map == NULL)
  {
    return NULL;
  }

  int **dist_dot = create_int_grid(xmax, ymax, INT_MAX);
  if (dist_dot == NULL)
  {
    return NULL;
  }

  point *queue = malloc((size_t)xmax * (size_t)ymax * sizeof(point));
  if (queue == NULL)
  {
    free_int_grid(dist_dot, ymax);
    return NULL;
  }

  // Insertion simultanée de toutes les cases contenant un point ou une énergie
  int head = 0;
  int tail = 0;
  for (int y = 0; y < ymax; y++)
  {
    for (int x = 0; x < xmax; x++)
    {
      if (weight_map[y][x] > 0)
      {
        dist_dot[y][x] = 0;
        queue[tail].x = x;
        queue[tail].y = y;
        tail++;
      }
    }
  }

  // Propagation en largeur sur les cases franchissables par Pacman
  while (head < tail)
  {
    point cur = queue[head++];
    for (int dir = 0; dir < 4; dir++)
    {
      int nx = 0;
      int ny = 0;
      get_next_position(cur.x, cur.y, xmax, ymax, (direction)dir, &nx, &ny);
      if (is_walkable(map, nx, ny) && dist_dot[ny][nx] == INT_MAX)
      {
        dist_dot[ny][nx] = dist_dot[cur.y][cur.x] + 1;
        queue[tail].x = nx;
        queue[tail].y = ny;
        tail++;
      }
    }
  }

  free(queue);
  return dist_dot;
}

/**
 * @brief Exécute un parcours en largeur (BFS) depuis la position de Pacman.
 *
 * @details Stratégie de résolution :
 * Calcule en une passe les distances minimales D_P(y, x) et la première direction
 * prise depuis (px, py) sur le graphe de Pacman G_P (sans WALL ni DOOR).
 * Si dist_ghost est fourni (non NULL) avec safety_margin >= 0, n'explore que les
 * cases respectant D_P + safety_margin <= D_F (zone connexe sûre de Voronoï).
 *
 * @param map            Carte ASCII (ou NULL pour tester la praticabilité via weight_map).
 * @param weight_map     Matrice des poids (utilisée si map vaut NULL).
 * @param xmax           Largeur de la carte (xsize).
 * @param ymax           Hauteur de la carte (ysize).
 * @param px             Abscisse actuelle de Pacman.
 * @param py             Ordonnée actuelle de Pacman.
 * @param dist_ghost     Matrice D_F[y][x] (ou NULL pour un BFS sans contrainte fantôme).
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
    int safety_margin)
{
  bfs_map res = {.dist = NULL, .first_dir = NULL, .valid = false};

  bool start_ok = (px >= 0 && px < xmax && py >= 0 && py < ymax) &&
                  ((map != NULL) ? is_walkable(map, px, py)
                                 : (weight_map != NULL && weight_map[py][px] != -1));

  if (start_ok)
  {
    int **dist_pac = create_int_grid(xmax, ymax, INT_MAX);
    int **first_dir = create_int_grid(xmax, ymax, -1);
    point *queue = malloc((size_t)xmax * (size_t)ymax * sizeof(point));

    if (dist_pac != NULL && first_dir != NULL && queue != NULL)
    {
      int head = 0;
      int tail = 0;

      // Initialisation à 1 source : la position actuelle de Pacman
      dist_pac[py][px] = 0;
      queue[tail].x = px;
      queue[tail].y = py;
      tail++;

      while (head < tail)
      {
        point curr = queue[head];
        head++;

        for (int dir = 0; dir < 4; dir++)
        {
          int nx = 0;
          int ny = 0;
          get_next_position(curr.x, curr.y, xmax, ymax, (direction)dir, &nx, &ny);

          bool walkable = (map != NULL) ? is_walkable(map, nx, ny)
                                        : (weight_map != NULL && weight_map[ny][nx] != -1);

          if (walkable && dist_pac[ny][nx] == INT_MAX)
          {
            int next_dist = dist_pac[curr.y][curr.x] + 1;

            // Filtre optionnel de sécurité face aux fantômes
            if (dist_ghost == NULL || next_dist + safety_margin <= dist_ghost[ny][nx])
            {
              dist_pac[ny][nx] = next_dist;

              // Propagation de la première direction prise depuis (px, py)
              if (curr.x == px && curr.y == py)
              {
                first_dir[ny][nx] = dir;
              }
              else
              {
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
    }
    else
    {
      free(queue);
      free_int_grid(first_dir, ymax);
      free_int_grid(dist_pac, ymax);
    }
  }

  return res;
}

/**
 * @brief Détermine la meilleure direction de fuite par BFS contraint (Diagramme de Voronoï).
 *
 * @details Stratégie de résolution :
 * Lance deux parcours en largeur depuis (px, py) sur le graphe G_P : l'un avec la
 * contrainte D_P + safety_margin <= D_F (marge 1) et l'autre avec une marge confortable
 * de 2 cases (D_P + 2 <= D_F). Agrège les statistiques par direction initiale (NORTH,
 * EAST, SOUTH, WEST) : accès au 2-core (cycles), nombre de cases sûres à marge 2,
 * carrefours, dégagement immédiat, progression vers la sortie d'une impasse et distance
 * aux cibles restantes (dist_dot). Priorise une énergie 'O' sûre en cas de danger
 * immédiat (D_F <= 4 ou peu de sorties) ou à faible distance (<= 4), tout en évitant
 * les oscillations via une pénalité adaptative sur le demi-tour (lastdirection).
 *
 * @param map            La carte du jeu (tableau 2D de caractères).
 * @param xmax           Largeur de la carte (xsize).
 * @param ymax           Hauteur de la carte (ysize).
 * @param px             Abscisse actuelle de Pacman.
 * @param py             Ordonnée actuelle de Pacman.
 * @param dist_ghost     Matrice des distances minimales aux fantômes D_F[y][x].
 * @param weight_map     Matrice des poids de la carte ('.', 'O', murs = -1).
 * @param dist_dot       Matrice des distances à la cible la plus proche.
 * @param dead_ends      Analyse topologique des impasses (2-core) et de leur sortie.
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
    int safety_margin)
{
  direction best_dir = NORTH;
  bool has_walkable = false;
  int fallback_best_score = INT_MIN;

  if (map == NULL || px < 0 || px >= xmax || py < 0 || py >= ymax)
  {
    return best_dir;
  }

  bool in_danger = (dist_ghost != NULL && dist_ghost[py][px] <= danger_radius);

  // Plan B immédiat : si aucune case ne respecte la marge de sécurité, s'éloigne au mieux
  for (int dir = 0; dir < 4; dir++)
  {
    int nx = 0;
    int ny = 0;
    get_next_position(px, py, xmax, ymax, (direction)dir, &nx, &ny);

    if (is_walkable(map, nx, ny))
    {
      int gdist = (dist_ghost != NULL && dist_ghost[ny][nx] != INT_MAX)
                      ? dist_ghost[ny][nx]
                      : (xmax + ymax);
      int deg = count_walkable_neighbors(map, nx, ny, xmax, ymax);
      int in_2core = (dead_ends != NULL && dead_ends->valid && dead_ends->exit_dist[ny][nx] == 0) ? 1 : 0;
      int keep_dir = ((int)lastdirection == dir) ? 4 : 0;
      int rev_pen = is_opposite_direction((direction)dir, lastdirection) ? 5 : 0;
      int score = 100 * gdist + 20 * in_2core + 5 * deg + keep_dir - rev_pen;

      if (!has_walkable || score > fallback_best_score)
      {
        fallback_best_score = score;
        best_dir = (direction)dir;
        has_walkable = true;
      }
    }
  }

  // Construction des deux zones sûres de Voronoï (marge safety_margin et marge 2)
  bfs_map bfs = run_pacman_bfs(map, weight_map, xmax, ymax, px, py, dist_ghost, safety_margin);
  bfs_map bfs_m2 = run_pacman_bfs(map, weight_map, xmax, ymax, px, py, dist_ghost, 2);

  if (bfs.valid)
  {
    int safe_count[4] = {0, 0, 0, 0};
    int safe_m2_count[4] = {0, 0, 0, 0};
    int safe_2core[4] = {0, 0, 0, 0};
    int safe_junc[4] = {0, 0, 0, 0};
    int max_gdist[4] = {0, 0, 0, 0};
    int min_dot_dist[4] = {INT_MAX, INT_MAX, INT_MAX, INT_MAX};
    int energy_dist[4] = {INT_MAX, INT_MAX, INT_MAX, INT_MAX};

    // Agrégation des indicateurs de survie par première direction prise depuis (px, py)
    for (int cy = 0; cy < ymax; cy++)
    {
      for (int cx = 0; cx < xmax; cx++)
      {
        int d_pac = bfs.dist[cy][cx];
        int dir = bfs.first_dir[cy][cx];
        if (d_pac > 0 && d_pac != INT_MAX && dir >= 0 && dir < 4)
        {
          int gdist = (dist_ghost != NULL && dist_ghost[cy][cx] != INT_MAX)
                          ? dist_ghost[cy][cx]
                          : (xmax + ymax);
          bool is_2core = (dead_ends == NULL || !dead_ends->valid || dead_ends->exit_dist[cy][cx] == 0);
          bool de_exit_ok = true;

          // Dans une impasse, vérifie qu'on peut ressortir vers le 2-core avant le fantôme
          if (!is_2core && dist_ghost != NULL)
          {
            int mx = dead_ends->mouth_x[cy][cx];
            int my = dead_ends->mouth_y[cy][cx];
            if (mx >= 0 && my >= 0 && dist_ghost[my][mx] != INT_MAX &&
                d_pac + dead_ends->exit_dist[cy][cx] + 1 > dist_ghost[my][mx])
            {
              de_exit_ok = false;
            }
          }

          if (de_exit_ok)
          {
            safe_count[dir]++;
            if (gdist > max_gdist[dir])
            {
              max_gdist[dir] = gdist;
            }
          }
          if (is_2core)
          {
            safe_2core[dir]++;
            if (count_walkable_neighbors(map, cx, cy, xmax, ymax) >= 3)
            {
              safe_junc[dir]++;
            }
            if (dist_dot != NULL && dist_dot[cy][cx] < min_dot_dist[dir])
            {
              min_dot_dist[dir] = dist_dot[cy][cx];
            }
          }
        }

        if (bfs_m2.valid)
        {
          int d2 = bfs_m2.dist[cy][cx];
          int dir2 = bfs_m2.first_dir[cy][cx];
          if (d2 > 0 && d2 != INT_MAX && dir2 >= 0 && dir2 < 4)
          {
            bool is_2c2 = (dead_ends == NULL || !dead_ends->valid || dead_ends->exit_dist[cy][cx] == 0);
            if (is_2c2)
            {
              safe_m2_count[dir2]++;
            }
          }
        }
      }
    }

    // Repérage de la boule d'énergie 'O' sûre la plus proche dans chaque direction
    for (int i = 0; energies != NULL && i < nb_energies; i++)
    {
      if (energies[i].present)
      {
        int ex = energies[i].x;
        int ey = energies[i].y;
        if (ex >= 0 && ex < xmax && ey >= 0 && ey < ymax && bfs.dist[ey][ex] != INT_MAX)
        {
          int dir = bfs.first_dir[ey][ex];
          if (dir >= 0 && dir < 4 && bfs.dist[ey][ex] < energy_dist[dir])
          {
            energy_dist[dir] = bfs.dist[ey][ex];
          }
        }
      }
    }

    // Priorité offensive : en cas de danger imminent (ou 'O' toute proche), fonce sur l'énergie sûre
    int best_energy_dir = -1;
    int best_energy_dist = INT_MAX;
    int total_safe_2core = safe_2core[0] + safe_2core[1] + safe_2core[2] + safe_2core[3];
    bool urgent_energy = (dist_ghost != NULL && dist_ghost[py][px] <= 4) || (total_safe_2core <= 6);

    if (in_danger || total_safe_2core <= 4)
    {
      for (int dir = 0; dir < 4; dir++)
      {
        if (energy_dist[dir] < best_energy_dist && (urgent_energy || energy_dist[dir] <= 4))
        {
          best_energy_dist = energy_dist[dir];
          best_energy_dir = dir;
        }
      }
    }

    if (best_energy_dir != -1)
    {
      best_dir = (direction)best_energy_dir;
    }
    else
    {
      bool found_safe = false;
      int best_dir_score = INT_MIN;

      // Évaluation globale des 4 directions candidates pour éviter les oscillations locales
      for (int dir = 0; dir < 4; dir++)
      {
        int nx = 0;
        int ny = 0;
        get_next_position(px, py, xmax, ymax, (direction)dir, &nx, &ny);
        if (!is_walkable(map, nx, ny))
        {
          continue;
        }

        int g_imm = (dist_ghost != NULL && dist_ghost[ny][nx] != INT_MAX)
                        ? dist_ghost[ny][nx]
                        : (xmax + ymax);
        if (safe_count[dir] == 0 && !(safe_2core[dir] > 0))
        {
          continue;
        }

        int has_2core = (safe_2core[dir] > 0) ? 1 : 0;
        int has_m2 = (safe_m2_count[dir] > 0) ? 1 : 0;
        int cap_m2 = (safe_m2_count[dir] > 60) ? 60 : safe_m2_count[dir];
        int cap_2core = (safe_2core[dir] > 60) ? 60 : safe_2core[dir];
        int cap_safe = (safe_count[dir] > 60) ? 60 : safe_count[dir];
        int cap_junc = (safe_junc[dir] > 10) ? 10 : safe_junc[dir];
        int cap_gimm = (g_imm > 8) ? 8 : g_imm;
        int cap_gmax = (max_gdist[dir] > 20) ? 20 : max_gdist[dir];

        int cur_exit = (dead_ends != NULL && dead_ends->valid) ? dead_ends->exit_dist[py][px] : 0;
        int next_exit = (dead_ends != NULL && dead_ends->valid) ? dead_ends->exit_dist[ny][nx] : 0;
        int exit_progress = (cur_exit > 0 && next_exit < cur_exit) ? 1 : 0;

        // Pénalité anti-demi-tour forte en fuite, modérée en repli pour pouvoir rejoindre les points
        int keep_bonus = ((int)lastdirection == dir) ? (in_danger ? 40 : 15) : 0;
        int rev_pen = is_opposite_direction((direction)dir, lastdirection) ? (in_danger ? 180 : 45) : 0;

        int dot_bonus = 0;
        if (has_2core && min_dot_dist[dir] < INT_MAX)
        {
          int cap_dot = (min_dot_dist[dir] > 40) ? 40 : min_dot_dist[dir];
          dot_bonus = (!in_danger) ? (-8 * cap_dot) : (g_imm >= 3 ? (-2 * cap_dot) : 0);
        }

        int score = 2500 * has_2core +
                    900 * has_m2 +
                    400 * exit_progress +
                    35 * cap_m2 +
                    25 * cap_2core +
                    15 * cap_safe +
                    35 * cap_junc +
                    45 * cap_gimm +
                    15 * cap_gmax +
                    dot_bonus +
                    keep_bonus -
                    rev_pen;

        if (!found_safe || score > best_dir_score)
        {
          best_dir_score = score;
          best_dir = (direction)dir;
          found_safe = true;
        }
      }
    }

    free_int_grid(bfs.first_dir, ymax);
    free_int_grid(bfs.dist, ymax);
  }

  if (bfs_m2.valid)
  {
    free_int_grid(bfs_m2.first_dir, ymax);
    free_int_grid(bfs_m2.dist, ymax);
  }

  return best_dir;
}

/**
 * @brief Recherche la direction pour chasser un fantôme en mode énergie par BFS.
 *
 * @details Stratégie de résolution :
 * Lorsque Pacman est en mode énergie, lance run_pacman_bfs depuis (px, py) sur G_P
 * pour calculer la distance réelle D_P vers chaque fantôme présent. Cible le fantôme
 * le plus proche atteignable avec une marge avant l'expiration de l'énergie (et dans
 * un rayon maximal de 6 cases afin de ne pas traverser toute la carte au risque de se
 * retrouver vulnérable près de l'enclos à la fin de l'effet). En cas d'égalité, évite
 * les demi-tours grâce à lastdirection.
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
    direction *out_dir)
{
  bool res = false;

  if (map != NULL && ghosts != NULL && out_dir != NULL && remaining_energy_rounds > 0)
  {
    // BFS sans contrainte fantôme car Pacman est temporairement invincible
    bfs_map bfs = run_pacman_bfs(map, NULL, xmax, ymax, px, py, NULL, 0);
    if (bfs.valid)
    {
      int best_ghost_dist = INT_MAX;
      bool best_is_rev = true;

      for (int i = 0; i < nb_ghosts; i++)
      {
        if (ghosts[i].present)
        {
          int gx = ghosts[i].x;
          int gy = ghosts[i].y;

          if (gx >= 0 && gx < xmax && gy >= 0 && gy < ymax)
          {
            int d_ghost = bfs.dist[gy][gx];
            // Les fantômes avancent à demi-vitesse en mode énergie : marge de sécurité avant expiration
            bool reachable_in_time = (d_ghost == 1 && remaining_energy_rounds >= 2) ||
                                     (d_ghost >= 2 && d_ghost <= 6 && d_ghost * 2 + 2 <= remaining_energy_rounds);

            if (d_ghost != INT_MAX && bfs.first_dir[gy][gx] != -1 && reachable_in_time)
            {
              direction cand = (direction)bfs.first_dir[gy][gx];
              bool cand_rev = is_opposite_direction(cand, lastdirection);

              // Préfère le fantôme le plus proche, puis celui qui évite un demi-tour
              if (d_ghost < best_ghost_dist || (d_ghost == best_ghost_dist && best_is_rev && !cand_rev))
              {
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
 * @brief Recherche la direction vers la case inexplorée la plus intéressante par BFS.
 *
 * @details Stratégie de résolution :
 * Parcourt le graphe G_P depuis (px, py) via run_pacman_bfs (avec contrainte
 * D_P + 1 <= D_F lorsque dist_ghost est fourni) pour trouver la cible (weight_map > 0)
 * de meilleur rapport poids / distance. Rejette les cibles situées dans une impasse
 * si Pacman n'a pas le temps d'y entrer et d'en ressortir avant l'arrivée d'un fantôme
 * à l'entrée du 2-core. Effectue deux passes : la passe 0 évite de pénétrer dans le
 * danger_radius, la passe 1 sert de repli si aucune cible n'en est hors de portée.
 *
 * @param map            La carte du jeu (tableau 2D de caractères).
 * @param xmax           Largeur de la carte (xsize).
 * @param ymax           Hauteur de la carte (ysize).
 * @param px             Abscisse actuelle de Pacman.
 * @param py             Ordonnée actuelle de Pacman.
 * @param weight_map     Matrice des poids de la carte ('.' -> VIRGIN_PATH_SCORE, murs = -1).
 * @param dist_ghost     Matrice D_F[y][x], ou NULL en mode énergie.
 * @param dead_ends      Analyse topologique des impasses (2-core) et de leur sortie.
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
    direction *out_dir)
{
  bool res = false;

  if (weight_map != NULL && out_dir != NULL)
  {
    int margin = (dist_ghost != NULL) ? 1 : 0;
    bfs_map bfs = run_pacman_bfs(map, weight_map, xmax, ymax, px, py, dist_ghost, margin);
    if (bfs.valid)
    {
      // Passe 0 : privilégie les cibles qui ne font pas entrer immédiatement dans danger_radius
      // Passe 1 : autorise toute cible sûre si la passe 0 n'en a trouvé aucune
      for (int pass = 0; pass < 2 && !res; pass++)
      {
        int best_weight = 0;
        int best_dist = 1;
        bool best_is_rev = true;
        int best_clearance = -1;

        for (int cy = 0; cy < ymax; cy++)
        {
          for (int cx = 0; cx < xmax; cx++)
          {
            int d_pac = bfs.dist[cy][cx];
            int dir = bfs.first_dir[cy][cx];

            if (d_pac > 0 && d_pac != INT_MAX && dir != -1 && weight_map[cy][cx] > 0)
            {
              // Vérification d'aller-retour dans les impasses : temps d'entrée + sortie <= D_F(entrée)
              if (dist_ghost != NULL && dead_ends != NULL && dead_ends->valid &&
                  dead_ends->exit_dist[cy][cx] > 0)
              {
                int mx = dead_ends->mouth_x[cy][cx];
                int my = dead_ends->mouth_y[cy][cx];
                if (mx >= 0 && my >= 0 && dist_ghost[my][mx] != INT_MAX &&
                    d_pac + dead_ends->exit_dist[cy][cx] + 1 > dist_ghost[my][mx])
                {
                  continue;
                }
              }

              // Évite en passe 0 de franchir volontairement la frontière danger_radius vers un fantôme
              if (pass == 0 && dist_ghost != NULL && map != NULL)
              {
                int nx = 0;
                int ny = 0;
                get_next_position(px, py, xmax, ymax, (direction)dir, &nx, &ny);
                if (dist_ghost[py][px] > danger_radius && dist_ghost[ny][nx] <= danger_radius)
                {
                  continue;
                }
              }

              direction cand = (direction)dir;
              bool cand_rev = is_opposite_direction(cand, lastdirection);
              int clearance = (dist_ghost != NULL) ? dist_ghost[cy][cx] : 0;

              // Comparaison exacte de weight / d_pac par produit en croix (sans flottants)
              long new_score = (long)weight_map[cy][cx] * (long)best_dist;
              long cur_score = (long)best_weight * (long)d_pac;

              bool better = !res || (new_score > cur_score);
              if (!better && new_score == cur_score)
              {
                // À ratio égal : distance la plus courte, puis continuité, puis plus grand dégagement
                if (d_pac < best_dist)
                {
                  better = true;
                }
                else if (d_pac == best_dist && best_is_rev && !cand_rev)
                {
                  better = true;
                }
                else if (d_pac == best_dist && best_is_rev == cand_rev && clearance > best_clearance)
                {
                  better = true;
                }
              }

              if (better)
              {
                best_weight = weight_map[cy][cx];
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

      free_int_grid(bfs.first_dir, ymax);
      free_int_grid(bfs.dist, ymax);
    }
  }

  return res;
}