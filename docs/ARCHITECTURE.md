# Architecture

`so_long` is split into map validation, game logic and rendering. Game logic never draws, so movement rules can be tested without opening a window.

## Repository layout

```text
so_long/
├── assets/         # Sprite sheets and sample maps
├── include/        # Public headers
├── src/
│   ├── main.c      # Entry point and command-line handling
│   ├── parser/     # Map loading and validation
│   ├── game/       # Movement, collisions, enemies, win condition
│   └── render/     # Autotiling, sprites, animation
└── test/           # Map fixtures and test scripts
```

## Execution flow

```mermaid
flowchart TD
    A[Map file] --> B[Load and validate]
    B -->|Invalid| C[Report error and exit]
    B -->|Valid| D[Open window, load assets, build lookup tables]
    D --> E[Read input]
    E --> F[Move player, then enemies]
    F --> G[Render frame]
    G -->|Running| E
    G -->|Won or closed| H[Release resources]
```

## Command line

| Invocation | Behavior | Exit status |
| :--- | :--- | :--- |
| `so_long <map.ber>` | Validates the map and runs the game | `0` on win or quit, `1` on invalid map |
| `so_long --test` | Runs the logic tests without a window | `0` on success, non-zero on failed assertion |
| `TEST_MAP_ONLY=1 so_long <map.ber>` | Validates the map only | `0` if valid, `1` otherwise |
| Wrong argument count | Prints usage | `1` |

Errors are written to `stderr`.

## Map validation

Checks run in order and stop at the first failure, before any graphics are initialized:

1. **File:** `.ber` extension, readable.
2. **Shape:** non-empty rows of equal width.
3. **Boundary:** the perimeter is all walls.
4. **Contents:** known symbols only, exactly one player and one exit.
5. **Reachability:** a flood fill from the player reaches the exit and every collectible. Enemies are not treated as obstacles.

Entity positions are stored separately, leaving only walls, floor and collectibles in the grid.

## Game logic

The game is turn-based: each successful player step triggers one enemy turn. Walls and enemies block the player. Collected items become floor, and reaching the exit with none left wins.

### Enemies

- **Detection:** a Bresenham line of sight, blocked by walls.
- **Memory:** a chasing enemy remembers where it last saw the player and gives up on arriving there.
- **Pathfinding:** a breadth-first search yields the shortest route, ignoring other entities. If the next tile is occupied, the enemy waits.
- **Tie-breaking:** between equally short steps, the enemy avoids the axis the player just moved on, so it closes in rather than running alongside.

## Rendering

### Autotiling

Each tile's eight neighbors form a bitmask, with a bit set when the neighbor is open (not a wall):

| Bit | 7 | 6 | 5 | 4 | 3 | 2 | 1 | 0 |
| :--- | :-: | :-: | :-: | :-: | :-: | :-: | :-: | :-: |
| Neighbor | NW | SW | SE | NE | W | S | E | N |

The mask indexes a 256-entry table, one for walls and one for floors, built at startup. Each table is described by rules made of required bits, optional bits and a sprite, so a few rules cover all combinations with constant-time lookup.

### Variants and themes

A hash of the tile position and map size selects decorative variants, so they are stable across frames without being stored. One of three visual themes is chosen at random on each launch.

### Frame composition

1. Tiles: floors, walls, theme overlay and animated collectibles.
2. Exit.
3. Player and enemies, interpolated between grid positions, with directional idle and run animations.

## Testing and CI

GitHub Actions (`.github/workflows/ci.yml`) runs both suites on pushes and pull requests to `main`:

- **Logic tests** (`so_long --test`): movement, item collection and win condition.
- **Map tests** (`test/test_maps.sh`): exit status for valid and invalid maps.
