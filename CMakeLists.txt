cmake_minimum_required(VERSION 3.10)
project(Pacman C)

# Équivalent de -std=c99
set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)

# Équivalent de -Wall
add_compile_options(-Wall)

# Équivalent de -o pacman player.c pacman.o
# On indique que l'exécutable final "pacman" a besoin de player.c et pacman.o
add_executable(pacman "Fichiers pour linux-windows-intel-amd/linux-windows-intel-amd/player.c" "Fichiers pour linux-windows-intel-amd/linux-windows-intel-amd/pacman.o")