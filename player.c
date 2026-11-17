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

// put the prototypes of your additional functions/procedures below
static void directionprinter(direction d);

static void get_next_position(int x, int y, int xsize, int ysize, direction d, int *nx, int *ny);

static bool is_walkable(char **map, int x, int y);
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