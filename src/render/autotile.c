#include "so_long.h"
#include "render.h"
#include <stdint.h>

// One bit per neighbor, set when that neighbor is not a wall.
typedef enum {
	N = 1 << 0,
	E = 1 << 1,
	S = 1 << 2,
	W = 1 << 3,
	NE = 1 << 4,
	SE = 1 << 5,
	SW = 1 << 6,
	NW = 1 << 7,
	CARDINALS = N | E | S | W,
	DIAGONALS = NE | SE | SW | NW,
} NeighborMask;

// Use sprite when the required bits are set. Optional bits may be either way,
// all other bits must be clear. Later rules override earlier ones.
typedef struct {
	uint8_t required;
	uint8_t optional;
	Coords sprite;
} TileRule;

static Coords g_wall_lut[256];
static Coords g_floor_lut[256];

static void build_lut(Coords lut[256], Coords fallback,
	const TileRule *rules, size_t rule_count) {
	for (int mask = 0; mask < 256; mask++) {
		lut[mask] = fallback;
		for (size_t i = 0; i < rule_count; i++) {
			if ((mask & ~rules[i].optional) == rules[i].required)
				lut[mask] = rules[i].sprite;
		}
	}
}

static void init_wall_lut(void) {
	const TileRule rules[] = {
		// No empty cardinal
		{0, 0, WALL_FULL},
		{NE, 0, WALL_NE},
		{SE, 0, WALL_SE},
		{SW, 0, WALL_SW},
		{NW, 0, WALL_NW},
		{NE | SE, 0, WALL_E},
		{SE | SW, 0, WALL_S},
		{SW | NW, 0, WALL_W},
		{NE | NW, 0, WALL_N},
		{NE | SW, 0, WALL_NE_SW},
		{SE | NW, 0, WALL_SE_NW},
		{NE | SE | SW, 0, WALL_S_E},
		{SE | SW | NW, 0, WALL_S_W},
		{NE | SW | NW, 0, WALL_N_W},
		{NE | SE | NW, 0, WALL_N_E},
		// 1 empty cardinal
		{N, NE | NW, WALL_N},
		{N | SE, NE | NW, WALL_N_E},
		{N | SW, NE | NW, WALL_N_W},
		{E, NE | SE, WALL_E},
		{E | SW, NE | SE, WALL_S_E},
		{E | NW, NE | SE, WALL_N_E},
		{S, SE | SW, WALL_S},
		{S | NE, SE | SW, WALL_S_E},
		{S | NW, SE | SW, WALL_S_W},
		{W, SW | NW, WALL_W},
		{W | NE, SW | NW, WALL_N_W},
		{W | SE, SW | NW, WALL_S_W},
		// 2 adjacent empty cardinals
		{N | E, NE | SE | NW, WALL_N_E},
		{E | S, NE | SE | SW, WALL_S_E},
		{S | W, SE | SW | NW, WALL_S_W},
		{N | W, NE | SW | NW, WALL_N_W},
	};

	// WALL_SOLO covers whatever is not listed
	build_lut(g_wall_lut, WALL_SOLO, rules, sizeof(rules) / sizeof(*rules));
}

static void init_floor_lut(void) {
	const TileRule rules[] = {
		{0, 0, FLOOR_SOLO},
		{N, 0, FLOOR_N},
		{E, 0, FLOOR_E},
		{S, 0, FLOOR_S},
		{W, 0, FLOOR_W},
		{N | E, DIAGONALS, FLOOR_N_E},
		{S | E, DIAGONALS, FLOOR_E_S},
		{S | W, DIAGONALS, FLOOR_S_W},
		{N | W, DIAGONALS, FLOOR_N_W},
		{N | S, DIAGONALS, FLOOR_N_S},
		{E | W, DIAGONALS, FLOOR_E_W},
		{N | E | NE, SE | SW | NW, FLOOR_N_E_NE},
		{E | S | SE, NE | SW | NW, FLOOR_E_S_SE},
		{S | W | SW, NE | SE | NW, FLOOR_S_W_SW},
		{N | W | NW, NE | SE | SW, FLOOR_N_W_NW},
		{N | E | S, SW | NW, FLOOR_N_E_S},
		{E | S | W, NE | NW, FLOOR_E_S_W},
		{N | S | W, NE | SE, FLOOR_N_S_W},
		{N | E | W, SE | SW, FLOOR_N_E_W},
		{N | E | S | NE, SW | NW, FLOOR_N_E_S_NE},
		{N | E | S | SE, SW | NW, FLOOR_N_E_S_SE},
		{E | S | W | SE, NE | NW, FLOOR_E_S_W_SE},
		{E | S | W | SW, NE | NW, FLOOR_E_S_W_SW},
		{N | S | W | SW, NE | SE, FLOOR_N_S_W_SW},
		{N | S | W | NW, NE | SE, FLOOR_N_S_W_NW},
		{N | E | W | NE, SE | SW, FLOOR_N_E_W_NE},
		{N | E | W | NW, SE | SW, FLOOR_N_E_W_NW},
		{N | E | S | NE | SE, SW | NW, FLOOR_N_E_S_NE_SE},
		{E | S | W | SE | SW, NE | NW, FLOOR_E_S_W_SE_SW},
		{N | S | W | SW | NW, NE | SE, FLOOR_N_S_W_SW_NW},
		{N | E | W | NE | NW, SE | SW, FLOOR_N_E_W_NE_NW},
		{N | E | S | W, 0, FLOOR_N_E_S_W},
		{N | E | S | W | NE, 0, FLOOR_N_E_S_W_NE},
		{N | E | S | W | SE, 0, FLOOR_N_E_S_W_SE},
		{N | E | S | W | SW, 0, FLOOR_N_E_S_W_SW},
		{N | E | S | W | NW, 0, FLOOR_N_E_S_W_NW},
		{N | E | S | W | NE | SE, 0, FLOOR_N_E_S_W_NE_SE},
		{N | E | S | W | SE | SW, 0, FLOOR_N_E_S_W_SE_SW},
		{N | E | S | W | SW | NW, 0, FLOOR_N_E_S_W_SW_NW},
		{N | E | S | W | NE | NW, 0, FLOOR_N_E_S_W_NE_NW},
		{N | E | S | W | NE | SW, 0, FLOOR_N_E_S_W_NE_SW},
		{N | E | S | W | SE | NW, 0, FLOOR_N_E_S_W_SE_NW},
		{N | E | S | W | NE | SE | SW, 0, FLOOR_N_E_S_W_NE_SE_SW},
		{N | E | S | W | SE | SW | NW, 0, FLOOR_N_E_S_W_SE_SW_NW},
		{N | E | S | W | NE | SW | NW, 0, FLOOR_N_E_S_W_NE_SW_NW},
		{N | E | S | W | NE | SE | NW, 0, FLOOR_N_E_S_W_NE_SE_NW},
		{N | E | S | W | NE | SE | SW | NW, 0, FLOOR_FULL},
	};

	build_lut(g_floor_lut, FLOOR_DEFAULT, rules, sizeof(rules) / sizeof(*rules));
}

void init_tile_luts(void) {
	init_wall_lut();
	init_floor_lut();
}

// Deterministic pseudo-random variant for a tile: 0 is the plain sprite,
// 1 to variants - 1 are picked chance_pct percent of the time.
static size_t tile_pick(const Game *game, size_t x, size_t y, size_t variants, size_t chance_pct) {
	unsigned int h = (unsigned int)((x + game->size.x) * 374761393u + (y - game->size.y) * 668265263u);
	h = (h ^ (h >> 13)) * 1274126177u;
	h = h ^ (h >> 17);
	if (h % 100 >= chance_pct)
		return 0;
	return 1 + (h / 100) % (variants - 1);
}

// Out of bounds counts as wall; x - 1 and y - 1 wrap around when they are 0.
static bool is_open(const Game *game, size_t x, size_t y) {
	return x < game->size.x && y < game->size.y && game->map[y][x] != '1';
}

static uint8_t get_neighbors(const Game *game, size_t x, size_t y) {
	uint8_t mask = 0;

	if (is_open(game, x, y - 1)) mask |= N;
	if (is_open(game, x + 1, y)) mask |= E;
	if (is_open(game, x, y + 1)) mask |= S;
	if (is_open(game, x - 1, y)) mask |= W;
	if (is_open(game, x + 1, y - 1)) mask |= NE;
	if (is_open(game, x + 1, y + 1)) mask |= SE;
	if (is_open(game, x - 1, y + 1)) mask |= SW;
	if (is_open(game, x - 1, y - 1)) mask |= NW;
	return mask;
}

static bool is_sprite(Coords a, Coords b) {
	return a.x == b.x && a.y == b.y;
}

SpriteRef lookup_floor_sprite(const Game *game, size_t x, size_t y, LevelType type) {
	uint8_t mask = get_neighbors(game, x, y);
	// Diagonals are ignored on tiles with 0 or 1 open cardinal
	uint8_t cardinals = mask & CARDINALS;
	if ((cardinals & (cardinals - 1)) == 0)
		mask = cardinals;

	Coords sprite = g_floor_lut[mask];
	if (type == TYPE_2) {
		if (tile_pick(game, x, y, 2, 40) && is_sprite(sprite, FLOOR_FULL)) {
			sprite.x += 3;
			sprite.y -= 2;
		}
		sprite.y += 12;
	}
	return (SpriteRef){&game->assets->floors, sprite, 1};
}

// Extra layer drawn over the floor on TYPE_1 levels.
SpriteRef lookup_surround_sprite(const Game *game, size_t x, size_t y) {
	SpriteRef ref = lookup_floor_sprite(game, x, y, TYPE_1);
	ref.texture = &game->assets->surround;

	if (get_neighbors(game, x, y) == (CARDINALS | DIAGONALS)) {
		size_t pick = tile_pick(game, x, y, 3, 40);
		if (pick == 1)
			ref.sprite = SURROUND_VAR_1;
		else if (pick == 2)
			ref.sprite = SURROUND_VAR_2;
	}
	return ref;
}

SpriteRef lookup_wall_sprite(const Game *game, size_t x, size_t y, LevelType type) {
	Coords sprite = g_wall_lut[get_neighbors(game, x, y)];
	size_t pick = tile_pick(game, x, y, type == TYPE_3 ? 4 : 5, 20);

	// Straight walls have decorated variants elsewhere in the sheet
	if (pick > 0) {
		if (is_sprite(sprite, WALL_N)) {
			sprite.x += pick + 3;
			sprite.y += 1;
		} else if (is_sprite(sprite, WALL_E)) {
			sprite.x += pick + 3;
			sprite.y += 2;
		} else if (is_sprite(sprite, WALL_S)) {
			sprite.x += pick + 1;
		} else if (is_sprite(sprite, WALL_W)) {
			sprite.x += pick + 1;
			sprite.y -= 1;
		}
	}

	// Each level type has its own block of rows, except for the solo wall
	if (!is_sprite(sprite, WALL_SOLO)) {
		if (type == TYPE_2)
			sprite.y += 5;
		else if (type == TYPE_3)
			sprite.y += 10;
	}
	return (SpriteRef){&game->assets->walls, sprite, 1};
}
