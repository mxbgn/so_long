# so_long

A 2D top-down, tile-based dungeon game written in C with raylib, inspired by the classic `so_long` project. Collect every item and reach the exit while skeletons give chase.

Features bitmask autotiling, animated sprites, enemy pathfinding and headless tests. See [ARCHITECTURE.md](docs/ARCHITECTURE.md) for the technical design.

## Building

Requirements:

- A C compiler (`gcc` or `clang`)
- CMake 3.16+ with `make` or `ninja`

```bash
cmake -B build
cmake --build build
```

## Usage

Run from the repository root, as assets are loaded from relative paths:

```bash
./build/so_long <path/to/map.ber>
```

## Gameplay

- Collect all items, then step on the exit to win.
- Enemies move one tile each time you move.
- An enemy that sees you gives chase, and heads to your last seen position if it loses sight of you.
- Enemies block your path but cannot harm you.

## Controls

| Key | Action |
| :--- | :--- |
| `W` | Move up |
| `A` | Move left |
| `S` | Move down |
| `D` | Move right |
| `Esc` | Quit |

## Map format

Maps are `.ber` text files.

| Symbol | Meaning | Count |
| :---: | :--- | :--- |
| `1` | Wall | Any |
| `0` | Floor | Any |
| `P` | Player start | Exactly one |
| `E` | Exit | Exactly one |
| `C` | Collectible | Any |
| `M` | Enemy | Any |

A valid map is rectangular, enclosed by walls, free of empty lines, and lets the player reach the exit and every collectible.

```text
1111111
1P0C0M1
1011101
1C000E1
1111111
```
