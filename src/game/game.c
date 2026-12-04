#include "so_long.h"
#include "raylib.h"
#include <stdint.h>
#include <stdlib.h>

enum { UP, DOWN, LEFT, RIGHT, DIR_COUNT };

static const int DIRS[DIR_COUNT][2] = {
	[UP] = {0, -1},
	[DOWN] = {0, 1},
	[LEFT] = {-1, 0},
	[RIGHT] = {1, 0},
};

static bool same_pos(Coords a, Coords b) {
	return a.x == b.x && a.y == b.y;
}

// Stepping left of or above 0 wraps around, so it is caught by the size check.
static Coords offset(Coords pos, int dx, int dy) {
	return (Coords){pos.x + (size_t)dx, pos.y + (size_t)dy};
}

static bool is_wall(const Game *game, Coords pos) {
	return pos.x >= game->size.x || pos.y >= game->size.y
		|| game->map[pos.y][pos.x] == '1';
}

static bool is_blocked(const Game *game, const Entity *self, Coords pos) {
	if (is_wall(game, pos))
		return true;
	if (self != &game->player && same_pos(pos, game->player.pos))
		return true;
	for (size_t i = 0; i < game->enemy_count; i++) {
		if (&game->enemies[i] != self && same_pos(pos, game->enemies[i].pos))
			return true;
	}
	return false;
}

// Walks a Bresenham line from the enemy to the player, looking for walls.
static bool has_sight(const Game *game, const Entity *enemy) {
	int x = (int)enemy->pos.x;
	int y = (int)enemy->pos.y;
	int x1 = (int)game->player.pos.x;
	int y1 = (int)game->player.pos.y;
	int dx = abs(x1 - x);
	int dy = abs(y1 - y);
	int sx = (x < x1) ? 1 : -1;
	int sy = (y < y1) ? 1 : -1;
	int err = dx - dy;

	while (x != x1 || y != y1) {
		int e2 = 2 * err;
		if (e2 > -dy) {
			err -= dy;
			x += sx;
		}
		if (e2 < dx) {
			err += dx;
			y += sy;
		}
		if (is_wall(game, (Coords){(size_t)x, (size_t)y}))
			return false;
	}
	return true;
}

static bool step_entity(const Game *game, Entity *ent, int dx, int dy) {
	if (dx != 0)
		ent->facing_left = dx < 0;

	Coords next = offset(ent->pos, dx, dy);
	if (is_blocked(game, ent, next))
		return false;

	ent->pos = next;
	ent->moved = true;
	return true;
}

// Returns the walking distance from every tile to goal (SIZE_MAX if there is
// no route). The caller frees the result.
static size_t *distances_to(const Game *game, Coords goal) {
	size_t w = game->size.x;
	size_t total = w * game->size.y;
	size_t *dist = malloc(total * sizeof(*dist));
	Coords *queue = malloc(total * sizeof(*queue));
	if (!dist || !queue) {
		free(dist);
		free(queue);
		return NULL;
	}

	for (size_t i = 0; i < total; i++)
		dist[i] = SIZE_MAX;

	size_t head = 0;
	size_t tail = 0;
	dist[goal.y * w + goal.x] = 0;
	queue[tail++] = goal;

	while (head < tail) {
		Coords cur = queue[head++];
		for (int d = 0; d < DIR_COUNT; d++) {
			Coords next = offset(cur, DIRS[d][0], DIRS[d][1]);
			if (is_wall(game, next) || dist[next.y * w + next.x] != SIZE_MAX)
				continue;
			dist[next.y * w + next.x] = dist[cur.y * w + cur.x] + 1;
			queue[tail++] = next;
		}
	}

	free(queue);
	return dist;
}

// Takes one step along a shortest route to goal. When several steps are equally
// short, the enemy avoids copying the player's move, so it closes in instead of
// running alongside the player.
static void step_toward(const Game *game, Entity *enemy, Coords goal,
	bool player_moved_sideways) {
	static const int vertical_first[DIR_COUNT] = {UP, DOWN, LEFT, RIGHT};
	static const int horizontal_first[DIR_COUNT] = {LEFT, RIGHT, UP, DOWN};
	const int *order = player_moved_sideways ? vertical_first : horizontal_first;

	size_t *dist = distances_to(game, goal);
	if (!dist)
		return;

	size_t w = game->size.x;
	size_t here = dist[enemy->pos.y * w + enemy->pos.x];
	for (int i = 0; i < DIR_COUNT && here != 0 && here != SIZE_MAX; i++) {
		int dx = DIRS[order[i]][0];
		int dy = DIRS[order[i]][1];
		Coords next = offset(enemy->pos, dx, dy);
		if (is_wall(game, next) || dist[next.y * w + next.x] != here - 1)
			continue;
		if (!same_pos(next, game->player.pos))
			step_entity(game, enemy, dx, dy);
		break;
	}
	free(dist);
}

static void update_enemies(Game *game, bool player_moved_sideways) {
	for (size_t i = 0; i < game->enemy_count; i++) {
		Entity *enemy = &game->enemies[i];

		if (has_sight(game, enemy)) {
			enemy->chasing = true;
			enemy->last_seen = game->player.pos;
		}
		if (!enemy->chasing)
			continue;

		step_toward(game, enemy, enemy->last_seen, player_moved_sideways);
		if (same_pos(enemy->pos, enemy->last_seen))
			enemy->chasing = false;
	}
}

bool move_player(Game *game, int dx, int dy) {
	if (!step_entity(game, &game->player, dx, dy))
		return false;

	char *tile = &game->map[game->player.pos.y][game->player.pos.x];
	if (*tile == 'C') {
		*tile = '0';
		game->collectibles--;
	}
	if (same_pos(game->player.pos, game->exit) && game->collectibles == 0)
		game->won = true;

	update_enemies(game, dx != 0);
	return true;
}

void play_game(Game *game) {
	static double last_step = -STEP_DURATION;
	if (game->won || GetTime() - last_step < STEP_DURATION)
		return;

	int dx = 0;
	int dy = 0;
	if (IsKeyDown(KEY_W))
		dy = -1;
	else if (IsKeyDown(KEY_S))
		dy = 1;
	else if (IsKeyDown(KEY_A))
		dx = -1;
	else if (IsKeyDown(KEY_D))
		dx = 1;
	else
		return;

	if (move_player(game, dx, dy))
		last_step = GetTime();
}
