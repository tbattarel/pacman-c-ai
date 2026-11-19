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
#include <stdlib.h>  // rand
#include <stdio.h>   // printf

// look at the file below for the definition of the direction type
// .h must not be modified!
#include "pacman_dec.h"
#include "pacman_def.h"

// put the student names below (mandatory)
const char *student_name = "BATTAREL Tao";

#define MAX_ENERGIES 32

typedef struct object
{
  int x;
  int y;
  bool present;
} object;

// put the prototypes of your additional functions/procedures below
// Using static functions because they are only used within this file
static void directionprinter(direction d);

static void get_next_position(int x, int y, int xsize, int ysize, direction d, int *nx, int *ny);

static bool is_walkable(char **map, int x, int y);

static void object_coordinates(char **map, char caract, int xmax, int ymax, object *entity);

static int **create_weight_map(char **map, int xmax, int ymax);

static void free_weight_map(int **weight_map, int ymax);

// change the pacman function below to build your own player
// your new pacman function can use as many additional functions/procedures as needed; put the code of these functions/procedures *AFTER* the pacman function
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
  direction d;        // the direction to return
  bool north = false; // indicate whether pacman can go north; no by default
  bool east = false;  // indicate whether pacman can go east; no by default
  bool south = false; // indicate whether pacman can go south; no by default
  bool west = false;  // indicate whether pacman can go west; no by default
  bool ok = false;    // turn true when a valid direction is randomly chosen

  // Recherche des entités uniques via object_coordinates (structures sur la pile)
  object blinky, inky, pynky, clyde;
  object pacman_pos = {.x = x, .y = y, .present = true};
  object door;
  object energies[MAX_ENERGIES];
  int nb_energies = 0;

  object_coordinates(map, GHOST1, xsize, ysize, &blinky);
  object_coordinates(map, GHOST2, xsize, ysize, &inky);
  object_coordinates(map, GHOST3, xsize, ysize, &pynky);
  object_coordinates(map, GHOST4, xsize, ysize, &clyde);
  object_coordinates(map, DOOR, xsize, ysize, &door);

  // Remplissage du tableau des énergies ('O') depuis pacman()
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

  // Création de la carte de poids pour le BFS (cases '.' inexplorées, 'O' énergies, murs...)
  int **weight_map = create_weight_map(map, xsize, ysize);

  int nx, ny;
  // Peut-on aller au Nord ?
  get_next_position(x, y, xsize, ysize, NORTH, &nx, &ny);
  north = is_walkable(map, nx, ny);

  // Peut-on aller à l'Est ?
  get_next_position(x, y, xsize, ysize, EAST, &nx, &ny);
  east = is_walkable(map, nx, ny);

  // Peut-on aller au Sud ?
  get_next_position(x, y, xsize, ysize, SOUTH, &nx, &ny);
  south = is_walkable(map, nx, ny);

  // Peut-on aller à l'Ouest ?
  get_next_position(x, y, xsize, ysize, WEST, &nx, &ny);
  west = is_walkable(map, nx, ny);

  // debug
  if (DEBUG)
  {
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
  }

  if (DEBUG)
  {
    printf("PACMAN: '%c' (%d, %d) | WALL: '%c' | PATH: '%c' | DOOR: '%c' | VIRGIN_PATH: '%c'\n"
           "ENERGY: '%c' | GHOSTS: ['%c', '%c', '%c', '%c']\n"
           "SCORES -> Dot: %d pts | Energizer: %d pts\n",
           PACMAN, pacman_pos.x, pacman_pos.y, WALL, PATH, DOOR, VIRGIN_PATH,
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
  }

  // guess a direction among the allowed four, until a valid choice is made
  do
  {
    d = rand() % 4; // direction = enum compass that C maps NORTH to 0, EAST to 1,...
    if ((d == NORTH && north) || (d == EAST && east) || (d == SOUTH && south) || (d == WEST && west))
      ok = true;
  } while (!ok);

  // debug
  if (DEBUG)
  {
    printf("Next direction: ");
    directionprinter(d);
    printf("\n");
  }



  // Libération de la carte des poids avant de renvoyer la direction
  free_weight_map(weight_map, ysize);

  // answer to the game engine
  return d;
}

// the code of your additional functions/procedures must be put below
static void directionprinter(direction d)
{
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
 * @brief Retourne la position d'un objet.
 *
 * @details Stratégie de résolution :
 * Parcours le tableau a deux dimensions à la recherche de l'objet.
 * Et passe par adresse ses coordonnées dans le struct.
 *
 * @param map   La carte du jeu (tableau 2D de caractères).
 * @param caract     Caractère de l'objet à trouver.
 * @param xmax     Abscisse maximale de la carte.
 * @param ymax     Ordonnée maximale de la carte.
 * @param entity     Pointeur vers le struct object.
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
 * @brief Construit une matrice 2D des poids de la carte pour le futur BFS / Dijkstra.
 *
 * @details Stratégie de résolution :
 * Alloue dynamiquement un tableau 2D de même dimension que map (ysize x xmax)
 * afin de traduire chaque caractère ASCII en poids exploitable pour la recherche de chemin :
 * - Les murs (WALL) et la porte des fantômes (DOOR) valent -1 (infranchissables).
 * - Les cases inexplorées (VIRGIN_PATH, '.') reçoivent un poids positif (VIRGIN_PATH_SCORE).
 * - Les boules d'énergie (ENERGY, 'O') reçoivent le poids ENERGY_SCORE.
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

  // Allocation du tableau de pointeurs de lignes
  int **weights = malloc((size_t)ymax * sizeof(int *));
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
      // Nettoyage complet en cas d'échec d'allocation en cours de route
      for (int k = 0; k < cy; k++)
      {
        free(weights[k]);
      }
      free(weights);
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
        weights[cy][cx] = ENERGY_SCORE; // Poids pour les énergies 'O'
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
