#include "render.h"
#include <stdlib.h>

static void load_texture(Texture2D *texture, const char *path) {
	*texture = LoadTexture(path);
	SetTextureFilter(*texture, TEXTURE_FILTER_POINT);
}

Assets *load_assets(void) {
	Assets *assets = malloc(sizeof(*assets));
	if (!assets)
		return NULL;
	load_texture(&assets->floors, "assets/SGQ_Dungeon/grounds_and_walls/grounds.png");
	load_texture(&assets->surround, "assets/SGQ_Dungeon/grounds_and_walls/surground.png");
	load_texture(&assets->walls, "assets/SGQ_Dungeon/grounds_and_walls/walls.png");
	load_texture(&assets->player, "assets/SGQ_Dungeon/characters/main/elf.png");
	load_texture(&assets->skeleton, "assets/SGQ_Enemies/normal/16x16/skeleton.png");
	load_texture(&assets->items, "assets/SGQ_Dungeon/props/pickup_items_animated.png");
	init_tile_luts();
	return assets;
}

void unload_assets(Assets *assets) {
	UnloadTexture(assets->floors);
	UnloadTexture(assets->surround);
	UnloadTexture(assets->walls);
	UnloadTexture(assets->player);
	UnloadTexture(assets->skeleton);
	UnloadTexture(assets->items);
	free(assets);
}

static size_t get_anim_frame(const SpriteRef *sprite, double time) {
	return (size_t)(time * 5.0) % sprite->frame_count;
}

static void draw_sprite(SpriteRef sprite, float x, float y, size_t frame) {
	Rectangle source = {
		.x = (sprite.sprite.x + frame) * SPRITE_SIZE,
		.y = sprite.sprite.y * SPRITE_SIZE,
		.width = SPRITE_SIZE,
		.height = SPRITE_SIZE,
	};
	Rectangle destination = {
		.x = x * TILE_SIZE,
		.y = y * TILE_SIZE,
		.width = TILE_SIZE,
		.height = TILE_SIZE,
	};

	DrawTexturePro(*sprite.texture, source, destination,
		(Vector2){0.0f, 0.0f}, 0.0f, WHITE);
}

static void draw_entity(Entity *ent, const Texture2D *texture, double time) {
	if (ent->moved) {
		ent->start_pos = ent->visual_pos;
		ent->move_start = time;
		ent->moved = false;
	}

	double elapsed = time - ent->move_start;
	SpriteRef sprite;
	size_t frame;
	if (ent->move_start > 0.0 && elapsed < STEP_DURATION) {
		float t = (float)(elapsed / STEP_DURATION);
		ent->visual_pos.x = ent->start_pos.x + ((float)ent->pos.x - ent->start_pos.x) * t;
		ent->visual_pos.y = ent->start_pos.y + ((float)ent->pos.y - ent->start_pos.y) * t;

		Coords row = ent->facing_left ? ANIM_RUN_LEFT : ANIM_RUN_RIGHT;
		sprite = (SpriteRef){texture, row, 4};
		frame = (size_t)(t * sprite.frame_count);
	} else {
		ent->visual_pos = (Vector2){(float)ent->pos.x, (float)ent->pos.y};

		Coords row = ent->facing_left ? ANIM_IDLE_LEFT : ANIM_IDLE_RIGHT;
		sprite = (SpriteRef){texture, row, 3};
		double idle = elapsed - STEP_DURATION;
		frame = get_anim_frame(&sprite, idle > 0.0 ? idle : 0.0);
	}

	draw_sprite(sprite, ent->visual_pos.x, ent->visual_pos.y, frame);
}

static void draw_tile(const Game *game, size_t x, size_t y, LevelType type, double time) {
	char tile = game->map[y][x];
	float fx = (float)x;
	float fy = (float)y;

	if (tile == '1') {
		draw_sprite((SpriteRef){&game->assets->floors, FLOOR_DEFAULT, 1}, fx, fy, 0);
		draw_sprite(lookup_wall_sprite(game, x, y, type), fx, fy, 0);
		return;
	}

	draw_sprite(lookup_floor_sprite(game, x, y, type), fx, fy, 0);
	if (type == TYPE_1)
		draw_sprite(lookup_surround_sprite(game, x, y), fx, fy, 0);
	if (tile == 'C') {
		SpriteRef item = {&game->assets->items, COLLECTIBLE_SPRITE, 4};
		draw_sprite(item, fx, fy, get_anim_frame(&item, time));
	}
}

void draw_game(Game *game, LevelType type) {
	double time = GetTime();

	for (size_t y = 0; y < game->size.y; y++) {
		for (size_t x = 0; x < game->size.x; x++)
			draw_tile(game, x, y, type, time);
	}

	SpriteRef exit_sprite = {&game->assets->walls, EXIT_SPRITE, 1};
	draw_sprite(exit_sprite, (float)game->exit.x, (float)game->exit.y, 0);

	draw_entity(&game->player, &game->assets->player, time);
	for (size_t i = 0; i < game->enemy_count; i++)
		draw_entity(&game->enemies[i], &game->assets->skeleton, time);
}
