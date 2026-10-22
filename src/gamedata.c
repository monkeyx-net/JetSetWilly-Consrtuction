#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "common.h"
#include "game.h"
#include "json.h"
#include "gamedata.h"

// levels.json is checked as it is read: every field must be present and in range, and the
// rooms and NPCs lists must have one entry per room. The first problem found stops the
// load, and game_data_error() says where it is.

static char     data_error[200];

const char *game_data_error(void) {
    return data_error;
}

static int fail(const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    vsnprintf(data_error, sizeof data_error, fmt, args);
    va_end(args);
    return 0;
}

// Reads the integer node at what, which must lie in lo..hi.
static int get_int(JSON *node, int lo, int hi, int *out, const char *what) {
    if (!json_is_int(node)) {
        return fail("%s is missing or not a number", what);
    }
    *out = json_int(node);
    if (*out < lo || *out > hi) {
        return fail("%s is %d, must be %d to %d", what, *out, lo, hi);
    }
    return 1;
}

// Reads a field of an object; see get_int.
static int get_field(JSON *obj, const char *key, int lo, int hi, int *out, const char *where) {
    char what[96];
    snprintf(what, sizeof what, "%s.%s", where, key);
    return get_int(json_get(obj, key), lo, hi, out, what);
}

// Checks that node at what is an array of exactly len entries.
static int check_array(JSON *node, int len, const char *what) {
    if (!json_is_array(node) || json_length(node) != len) {
        return fail("%s must be a list of %d entries", what, len);
    }
    return 1;
}

// Reads an array of len integers in lo..hi.
static int get_ints(JSON *arr, int len, int lo, int hi, int *out, const char *where) {
    char what[96];
    int  i;

    if (!check_array(arr, len, where)) return 0;
    for (i = 0; i < len; i++) {
        snprintf(what, sizeof what, "%s[%d]", where, i);
        if (!get_int(json_index(arr, i), lo, hi, &out[i], what)) return 0;
    }
    return 1;
}

// Reads a 16×16 sprite bitmap: 16 rows of 16 bits.
static int get_bitmap(JSON *arr, u16 bitmap[16], const char *where) {
    int rows[16], i;

    if (!get_ints(arr, 16, 0, 0xffff, rows, where)) return 0;
    for (i = 0; i < 16; i++) bitmap[i] = (u16)rows[i];
    return 1;
}

// Reads an array of len 16×16 sprite frames.
static int get_frames(JSON *arr, int len, u16 frames[][16], const char *where) {
    char what[64];
    int  i;

    if (!check_array(arr, len, where)) return 0;
    for (i = 0; i < len; i++) {
        snprintf(what, sizeof what, "%s[%d]", where, i);
        if (!get_bitmap(json_index(arr, i), frames[i], what)) return 0;
    }
    return 1;
}

static int load_room(JSON *entry, int i) {
    char    where[48], what[96];
    int     map[4], data[512], item[12], row[8], type[10];
    u8      gfx[10][8];
    u16     attr[10];
    int     j, k, items, value, x, ink;
    JSON    *name, *sub;

    snprintf(where, sizeof where, "rooms[%d]", i);

    name = json_get(entry, "name");
    if (json_string(name)[0] == '\0') {
        return fail("%s.name is missing", where);
    }
    if (strlen(json_string(name)) > ROOM_NAME_MAX) {
        return fail("%s.name is longer than %d characters", where, ROOM_NAME_MAX);
    }

    snprintf(what, sizeof what, "%s.map", where);
    if (!get_ints(json_get(entry, "map"), 4, 0, ROOMS - 1, map, what)) return 0;

    snprintf(what, sizeof what, "%s.data", where);
    if (!get_ints(json_get(entry, "data"), 512, 0, 9, data, what)) return 0;

    sub = json_get(entry, "gfx");
    snprintf(what, sizeof what, "%s.gfx", where);
    if (!check_array(sub, 10, what)) return 0;
    for (j = 0; j < 10; j++) {
        snprintf(what, sizeof what, "%s.gfx[%d]", where, j);
        if (!get_ints(json_index(sub, j), 8, 0, 255, row, what)) return 0;
        for (k = 0; k < 8; k++) gfx[j][k] = (u8)row[k];
    }

    // attr is paper << 4 | ink, plus 0x100 for a flashing tile
    sub = json_get(entry, "info");
    snprintf(what, sizeof what, "%s.info", where);
    if (!check_array(sub, 10, what)) return 0;
    for (j = 0; j < 10; j++) {
        snprintf(what, sizeof what, "%s.info[%d]", where, j);
        if (!get_field(json_index(sub, j), "attr", 0, 0x1ff, &value, what)) return 0;
        attr[j] = (u16)value;
        if (!get_field(json_index(sub, j), "type", T_ITEM, T_HARM, &type[j], what)) return 0;
    }

    sub = json_get(entry, "items");
    items = json_length(sub);
    snprintf(what, sizeof what, "%s.items", where);
    if (!json_is_array(sub) || items > 12) {
        return fail("%s must be a list of 0 to 12 cells", what);
    }
    if (!get_ints(sub, items, 0, 511, item, what)) return 0;

    level_set_entry(i, json_string(name), map, data, (const u8 (*)[8])gfx, attr, type, item, items);

    if (!get_field(entry, "border", 0, 15, &value, where)) return 0;
    game_set_border(i, value);

    // rope: null, or the column it hangs from and its ink. Its 32 swinging segments each
    // step up to 3 pixels sideways (rope_swing), so it can reach 96 pixels either side.
    sub = json_get(entry, "rope");
    snprintf(what, sizeof what, "%s.rope", where);
    if (json_is_null(sub)) {
        rope_set_room(i, 0, 0, 0);
    } else {
        if (!json_is_object(sub)) return fail("%s must be null or an object", what);
        if (!get_field(sub, "x", 12, 19, &x, what) ||
            !get_field(sub, "ink", 0, 15, &ink, what)) return 0;
        rope_set_room(i, 1, x, (u8)ink);
    }
    return 1;
}

// A room's NPCs: 8 slots, each either null (empty) or a full NPC definition.
static int load_npcs(JSON *entry, int room, int sprites) {
    static const char *keys[] = {"move", "draw", "x", "y", "speed", "sprite", "ink", "update", "frame", "mask"};
    const int lo[] = {MOVE_LEFT,  DRAW_NPC,    0,   0,   0,  -1,          0,  0, 0, 0};
    const int hi[] = {MOVE_MARIA, DRAW_TOILET, 255, 112, 16, sprites - 1, 15, 3, 7, 7};
    char    where[48], what[64];
    int     v[10], min[2], max[2], slot, k;
    JSON    *r;

    snprintf(where, sizeof where, "npcs[%d]", room);
    if (!check_array(entry, 8, where)) return 0;

    npcs_clear_room(room);
    for (slot = 0; slot < 8; slot++) {
        r = json_index(entry, slot);
        snprintf(where, sizeof where, "npcs[%d][%d]", room, slot);
        if (json_is_null(r)) continue;
        for (k = 0; k < 10; k++) {
            if (!get_field(r, keys[k], lo[k], hi[k], &v[k], where)) return 0;
        }
        snprintf(what, sizeof what, "%s.min", where);
        if (!get_ints(json_get(r, "min"), 2, 0, 127, min, what)) return 0;
        snprintf(what, sizeof what, "%s.max", where);
        if (!get_ints(json_get(r, "max"), 2, 0, 127, max, what)) return 0;

        if (v[0] == MOVE_ARROW_LEFT || v[0] == MOVE_ARROW_RIGHT) {
            // an arrow's x is its position counter, 0 to 255; it has no sprite
            if (v[1] != DRAW_ARROW) return fail("%s.draw must be %d for an arrow", where, DRAW_ARROW);
        } else {
            if (v[2] > 30) return fail("%s.x is %d, must be 0 to 30", where, v[2]);
            if (min[0] > 31 || max[0] > 31) return fail("%s.min/max column must be 0 to 31", where);
            if (v[1] == DRAW_ARROW) return fail("%s.draw is the arrow, but move is not", where);
            if (v[5] < 0) return fail("%s.sprite is missing", where);
        }
        npcs_set_start(room, slot, v[0], v[1], v[2], v[3], min, max, v[4], v[5], (u8)v[6], v[7], v[8], v[9]);
    }
    return 1;
}

// Parses the entire levels.json file and populates the rooms, NPC sprites and start
// positions, Willy's sprite and start position, and the rope.
// Returns 0 if the file cannot be read or any of it is missing or out of range.
int game_data_load(const char *path) {
    JSON    *root, *section, *entry;
    char    where[48];
    int     i, sprites, v[3], x[86], y[86];
    u16     frames[16][16];
    int     ok = 0;

    root = json_parse_file(path);
    if (!root) {
        if (json_error_line())
            fail("%s is not valid JSON (line %d)", path, json_error_line());
        else
            fail("%s cannot be read", path);
        return 0;
    }

    // The special rooms (game.h) are found by number, so the map has a fixed size.
    section = json_get(root, "rooms");
    if (!check_array(section, ROOMS, "rooms")) goto done;
    for (i = 0; i < ROOMS; i++) {
        if (!load_room(json_index(section, i), i)) goto done;
    }

    section = json_get(root, "sprites");
    sprites = json_length(section);
    if (!json_is_array(section) || sprites < 1 || sprites > NPC_SPRITES) {
        fail("sprites must be a list of 1 to %d sprites", NPC_SPRITES);
        goto done;
    }
    for (i = 0; i < sprites; i++) {
        snprintf(where, sizeof where, "sprites[%d]", i);
        if (!get_frames(json_index(section, i), 8, frames, where)) goto done;
        npcs_set_sprite(i, (const u16 (*)[16])frames);
    }

    section = json_get(root, "npcs");
    if (!check_array(section, ROOMS, "npcs (one entry per room)")) goto done;
    for (i = 0; i < ROOMS; i++) {
        if (!load_npcs(json_index(section, i), i, sprites)) goto done;
    }

    // frames 0-7 are Willy, 8-15 the pig he becomes in the Nightmare Room
    if (!get_frames(json_get(root, "willy_sprite"), 16, frames, "willy_sprite")) goto done;
    miner_set_sprite((const u16 (*)[16])frames);

    entry = json_get(root, "willy");
    if (!get_field(entry, "room", 0, ROOMS - 1, &v[0], "willy") ||
        !get_field(entry, "x", 0, 30, &v[1], "willy") ||
        !get_field(entry, "y", 0, 13, &v[2], "willy")) goto done;
    miner_set_start(v[0], v[1], v[2]);

    entry = json_get(root, "rope_swing");
    if (!get_ints(json_get(entry, "x"), 86, 0, 3, x, "rope_swing.x") ||
        !get_ints(json_get(entry, "y"), 86, 0, 3, y, "rope_swing.y")) goto done;
    rope_set_swing(x, y);

    ok = 1;

done:
    json_free(root);
    return ok;
}
