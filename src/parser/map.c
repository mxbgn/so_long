#include "so_long.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define INITIAL_MAP_CAPACITY 64

// Flood fills from the player and checks that every collectible and the exit
// were reached. Expects validate_contents to have run.
static int validate_paths(const Game *level) {
	size_t w = level->size.x;
	size_t total = w * level->size.y;
	bool *visited = calloc(total, sizeof(*visited));
	Coords *queue = malloc(total * sizeof(*queue));
	if (!visited || !queue) {
		free(visited);
		free(queue);
		return ERR_MEMORY;
	}

	static const int offsets[4][2] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}};

	size_t front = 0;
	size_t rear = 0;
	queue[rear++] = level->player.pos;
	visited[level->player.pos.y * w + level->player.pos.x] = true;
	while (front < rear) {
		Coords current = queue[front++];
		for (size_t d = 0; d < 4; d++) {
			// The map is walled in, so neighbors of a floor tile are in bounds.
			size_t x = current.x + (size_t)offsets[d][0];
			size_t y = current.y + (size_t)offsets[d][1];
			if (level->map[y][x] == '1' || visited[y * w + x])
				continue;
			visited[y * w + x] = true;
			queue[rear++] = (Coords){x, y};
		}
	}

	int result = visited[level->exit.y * w + level->exit.x] ? MAP_OK : ERR_PATH;
	for (size_t y = 0; y < level->size.y; y++) {
		for (size_t x = 0; x < w; x++) {
			if (level->map[y][x] == 'C' && !visited[y * w + x])
				result = ERR_PATH;
		}
	}

	free(visited);
	free(queue);
	return result;
}

static int read_map_lines(FILE *file, Game *level) {
	size_t capacity = INITIAL_MAP_CAPACITY;
	level->map = malloc(capacity * sizeof(*level->map));
	if (!level->map)
		return ERR_MEMORY;

	for (;;) {
		char *line = NULL;
		size_t line_capacity = 0;
		ssize_t length = getline(&line, &line_capacity, file);
		if (length < 0) {
			free(line);
			break;
		}

		if (length > 0 && line[length - 1] == '\n')
			line[--length] = '\0';
		if (length > 0 && line[length - 1] == '\r')
			line[--length] = '\0';
		if (level->size.y == 0)
			level->size.x = (size_t)length;
		if (length == 0 || (size_t)length != level->size.x) {
			free(line);
			return ERR_SHAPE;
		}

		if (level->size.y == capacity) {
			char **larger_map = realloc(level->map, capacity * 2 * sizeof(*larger_map));
			if (!larger_map) {
				free(line);
				return ERR_MEMORY;
			}
			level->map = larger_map;
			capacity *= 2;
		}
		level->map[level->size.y++] = line;
	}

	if (ferror(file))
		return ERR_READ;
	if (level->size.y == 0)
		return ERR_SHAPE;

	return MAP_OK;
}

static int validate_walls(const Game *level) {
	for (size_t x = 0; x < level->size.x; x++) {
		if (level->map[0][x] != '1' || level->map[level->size.y - 1][x] != '1')
			return ERR_WALLS;
	}

	for (size_t y = 0; y < level->size.y; y++) {
		if (level->map[y][0] != '1' || level->map[y][level->size.x - 1] != '1')
			return ERR_WALLS;
	}

	return MAP_OK;
}

static int add_enemy(Game *level, Coords pos) {
	Entity *grown = realloc(level->enemies,
		(level->enemy_count + 1) * sizeof(*grown));
	if (!grown)
		return ERR_MEMORY;
	level->enemies = grown;
	level->enemies[level->enemy_count++] = (Entity){.pos = pos, .last_seen = pos};
	return MAP_OK;
}

// Counts and records what is inside the walls. Player, exit and enemy markers
// become floor, so afterwards the map only holds '0', '1' and 'C'.
static int validate_contents(Game *level) {
	size_t players = 0;
	size_t exits = 0;

	for (size_t y = 1; y + 1 < level->size.y; y++) {
		for (size_t x = 1; x + 1 < level->size.x; x++) {
			char *tile = &level->map[y][x];
			switch (*tile) {
			case '0':
			case '1':
				continue;
			case 'C':
				level->collectibles++;
				continue;
			case 'P':
				players++;
				level->player.pos = (Coords){x, y};
				break;
			case 'E':
				exits++;
				level->exit = (Coords){x, y};
				break;
			case 'M':
				if (add_enemy(level, (Coords){x, y}) != MAP_OK)
					return ERR_MEMORY;
				break;
			default:
				return ERR_TILES;
			}
			*tile = '0';
		}
	}

	if (players != 1 || exits != 1)
		return ERR_PLAYER_EXIT;

	return MAP_OK;
}

// level must be zero-initialized. On failure nothing is left allocated.
int validate_map(Game *level, char *path) {
	size_t path_length = strlen(path);
	if (path_length < 4 || strcmp(path + path_length - 4, ".ber") != 0)
		return ERR_EXTENSION;
	FILE *file = fopen(path, "r");
	if (!file)
		return ERR_FILE;

	int status = read_map_lines(file, level);
	fclose(file);
	if (status == MAP_OK)
		status = validate_walls(level);
	if (status == MAP_OK)
		status = validate_contents(level);
	if (status == MAP_OK)
		status = validate_paths(level);
	if (status != MAP_OK)
		free_map(level);
	return status;
}

void free_map(Game *level) {
	free(level->enemies);
	level->enemies = NULL;
	level->enemy_count = 0;

	if (!level->map)
		return;
	for (size_t y = 0; y < level->size.y; y++)
		free(level->map[y]);
	free(level->map);
	level->map = NULL;
}
