# Pacman AI — C99 Maze Solver & DevSecOps CI Pipeline

Autonomous **C99** Pacman decision engine implemented in [`player.c`](player.c) (`pacman()`), combining multi-source **Breadth-First Search (BFS)**, **topological dead-end pruning**, and a 4-stage **DevSecOps CI/CD pipeline** ([`.gitlab-ci.yml`](.gitlab-ci.yml)).

## Overview

At every game turn, the AI evaluates the toroidal ASCII grid (`malloc`/`calloc`/`free` without memory leaks) to prioritize chasing vulnerable ghosts, escaping imminent threats, and safely exploring remaining dots without getting cornered in dead-end corridors.

> **Attribution & Scope:** The precompiled game engine (`pacman.o`), interface headers (`player.h`, `pacman_dec.h`, `pacman_def.h`), and test maps (`levels/`) are provided by the **ENSSAT teaching team** so the project compiles and runs out of the box. My personal work covers the full player AI ([`player.c`](player.c)) and the DevSecOps CI/CD pipeline ([`.gitlab-ci.yml`](.gitlab-ci.yml)).

## Key Features

- **Toroidal Grid Navigation (`get_next_position`)**: modular coordinate wrapping across edge tunnels.
- **Multi-Source Ghost Distance Map (`compute_ghost_distances`)**: simultaneous BFS seeded from all 4 ghosts (`GHOST1`..`GHOST4`), accounting for ghost-only pen doors (`DOOR`).
- **Topological Dead-End & Loop Detection (`create_dead_end_map`)**: iterative degree-1 pruning isolates safe maze loops and computes exact escape paths (`exit_dist`, `exit_x`, `exit_y`), verifying `d_pac + exit_dist + 1 <= dist_ghost[exit_y][exit_x]` before entering corridors.
- **Energy Conservation & Chase Mode (`create_weight_map`, `find_chase_direction`)**: weights regular dots (`10`) above power pellets (`1`) to preserve energizers, and bounds ghost pursuit (`2 * d_ghost + 2 <= remainingenergymoderounds`).
- **Multi-Criteria Escape & Anti-Oscillation (`find_escape_direction`)**: dual-margin BFS (`1` and `2` steps) per starting direction, scoring loop access, intersections (`deg >= 3`), ghost clearance, remaining dot proximity (`compute_dot_distances`), and reverse-turn penalties (`lastdirection`).
- **4-Stage DevSecOps Pipeline (`.gitlab-ci.yml`)**:
  - `build`: strict C99 (`-std=c99 -Wall -Werror`), **UBSan** (`-fsanitize=undefined -g`), hardened release (`-fstack-protector-strong`), ELF inspection (`readelf`), and `SHA256SUMS.txt`.
  - `security`: GCC Static Analyzer (`-fanalyzer`), `cppcheck`, `Clang Static Analyzer`, `flawfinder` (HTML/SARIF, CWE gate), `gitleaks` secret scanning, and `trivy` CycloneDX SBOM generation.
  - `test` & `release`: dynamic link checks (`ldd`), binary/UBSan smoke tests, and automated release publishing.

## Structure

```text
pacman-c-ai/
├── player.c            # C99 player AI implementation (personal work)
├── player.h            # Required pacman() prototype (ENSSAT teaching team)
├── pacman_dec.h        # Map ASCII symbols & debug flags (ENSSAT teaching team)
├── pacman_def.h        # Compass direction enum (ENSSAT teaching team)
├── pacman.o            # Precompiled x86_64 Linux game engine (ENSSAT teaching team)
├── levels/             # Test maps: level1.map, level2.map, level3.map
├── Makefile            # Direct Linux/WSL build target
├── CMakeLists.txt      # CMake C99 build configuration
├── .gitlab-ci.yml      # 4-stage DevSecOps CI pipeline (personal work)
├── Doxyfile            # Doxygen call-graph & source-browser config
├── LICENSE
└── .gitignore
```

## Build & Run

*(The precompiled `pacman.o` engine targets **Linux x86_64** / WSL.)*

### Using `make`

```bash
make
./pacman levels/level1.map
./pacman -debug on -delay 1 levels/level1.map
```

### Using `cmake`

```bash
cmake -B build && cmake --build build
./build/pacman levels/level1.map
```

*(Always pass `-delay >= 1` to avoid a division-by-zero exception inside the precompiled `pacman.o` engine.)*

### Generate Doxygen Documentation

```bash
doxygen Doxyfile
```

**Author:** Tao Battarel

## License

The [MIT](LICENSE) License covers my personal code ([`player.c`](player.c)) and the CI/CD pipeline ([`.gitlab-ci.yml`](.gitlab-ci.yml)). The precompiled game engine binary (`pacman.o`) and associated headers/maps remain the pedagogical property of ENSSAT.
