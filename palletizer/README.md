# Palletizer

2D bin packing in C with SDL2: place rectangular boxes in a rectangular bin without overlap. The program is a game to solve instances by hand, with four automatic solvers, two instance generators and a benchmark.

Project of the CMI OPTIM, University of Bordeaux, 2025-2026, by Lucas Diaz, Houda Moustaoui and Maximilien Petitprez-Richard, with Paul Clemenceau.

![Game](docs/screenshots/play.png)

## Build

Dependencies on Debian or Ubuntu:

```bash
sudo apt install build-essential cmake pkg-config \
                 libsdl2-dev libsdl2-ttf-dev libsdl2-image-dev libcjson-dev
```

```bash
cmake -S . -B build
cmake --build build
./build/palletizer
```

The game finds the root of the project by itself. Run the benchmark from the root, because it reads `instances/`.

## Game

- **Play**: choose the size of the bin, the difficulty and the generator, then press PLAY again.
- **Custom**: write one box per line (`width height`), then press SAVE. Boxes that cannot fit in the bin are ignored.
- **Load**: open an instance or a saved game. Bins up to 760 x 760 cells can be displayed.
- **Solvers**: fill the bin automatically. A level completed by a solver does not count as a win, take every box back to the list to play it yourself.
- **Achievements**: win a game, create a custom level, and greet the character of the main menu.

| Input | Action |
|---|---|
| Drag and drop | Place a box, or take it back to the list |
| R | Rotate the selected box, also while dragging it |
| H | Switch the box style |
| Mouse wheel | Scroll the lists |
| ESC | Go back |

| Menu | Generator |
|---|---|
| ![Menu](docs/screenshots/menu.png) | ![Generator](docs/screenshots/generator.png) |

## Solvers

| Button | Name | Method |
|---|---|---|
| AUTO | `first_fit` | Boxes in file order, first free position. Always solves the instances of the cutting generator |
| LUCAS | `search` | Up to 25 boxes: backtracking. Above: guillotine packing with random restarts. Limited to 150 ms |
| MAX | `guillotine` | Boxes by decreasing height, in the free rectangle with the least waste |
| HOUDA | `shelf` | Boxes by decreasing area, on horizontal shelves, skipping the boxes that do not fit |

The last three finish with a first-fit pass for the boxes left out.

## Benchmark

```bash
./build/benchmark
```

Results on the 21 reference instances, 16 to 197 boxes (`results/stats_summary.csv`):

| Solver | Mean time | Mean coverage | Boxes placed |
|---|---|---|---|
| `search` | 44.4 ms | 95.0 % | 90.7 % |
| `guillotine` | 0.2 ms | 92.3 % | 87.8 % |
| `shelf` | 0.6 ms | 89.9 % | 86.3 % |
| `first_fit` | 0.4 ms | 85.2 % | 92.1 % |

`--all` adds the generated instances. Every packing is checked for overlaps before it is counted.

The project report ([docs/report.pdf](docs/report.pdf), in French) describes the methods and discusses these results.

## Tests

```bash
ctest --test-dir build --output-on-failure
```

- `test_packing`: generators, solvers and file formats.
- `test_app`: plays the game with simulated mouse and keyboard events, without opening a window. It covers the menus, dragging, rotation, solvers, saving, loading, the custom editor and the achievements.

## Files

| Path | Content |
|---|---|
| `src/instance.c` | Boxes, instances, loading and saving, validity checks |
| `src/generator.c` | Cutting and random generators |
| `src/solvers.c` | The four solvers |
| `src/ui.c`, `src/main.c` | Drawing and game screens |
| `src/achievements.c` | Achievements, stored in `achievements.json` |
| `src/benchmark.c` | Benchmark |
| `tests/` | Automatic tests |

## File formats

Instance (`instances/*.dat`): number of boxes, width and height of the bin, then `id width height` for each box.

```
3 20 20
0 5 8
1 4 3
2 5 8
```

Saved game (`save/*.sol`): instance name and rotation flag, `max_nb` and the number of boxes placed, then `id x y rotation` for each box.

```
bp2d_3_20_20 0
max_nb 1
0 4 2 0
```
