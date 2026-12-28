// A level's own files: its geometry with the tables of where one can walk, and its pictures.
#include "mkz.h"
#include "level.h"

// ---- geometry ----------------------------------------------------------------------------------------------
struct geometry_file {
    u32 kind;                   // 0xaabbccdd, or ...de with shorter frames
    s32 mesh_count, quad_count, f0c, f10, f14;
    mesh meshes[1];
};

// The file has numbers where the game wants addresses. The second file has the tables, one after the
// other, each behind its length.
template <class T> static u32 take_table(u32 at, ptr<T> &where, s32 &count) {
    count = S32(at);
    where.at = at + 4;
    return where.at + count * sizeof(T);
}

NOT_TRIED(800204c0, its input is the geometry of a level)
PORT(800204c0) void take_geometry(geometry_file *file, u32 *tables, ptr<mesh> *where) {
    mesh *m = file->meshes;
    if (file->kind - 0xaabbccdd < 2) {
        s32 count = mesh_count = file->mesh_count, lit = 0, frames = 0, quads = 0, lights = 0;
        for (s32 i = 0; i < count; i++) if (!m[i].like) lit += m[i].count;
        u32 at = guest_of(m) + count * sizeof(mesh);
        s32 size = file->kind == 0xaabbccde ? 18 : 32;
        for (s32 i = 0; i < count; i++)
            if (m[i].frame_count > 0) { m[i].frames.at = at + frames * size; frames += m[i].frame_count; }
        u32 quad = at + frames * size, light = quad + file->quad_count * 36;
        U32(0x800d8174) = light + lit * 16;
        for (s32 i = 0; i < count; i++) {
            if (!m[i].count) continue;
            if (m[i].faces.at == 0xffffffff) { m[i].faces.at = quad + quads * 36; quads += m[i].count; }
            else m[i].faces = m[m[i].faces.at].faces;           // the same ones as another's
            if (!m[i].like) { m[i].colours.at = light + lights * 16; lights += m[i].count; }
        }
        guest<>(0x8009c6f8, 0);
    }
    for (s32 i = 0; i < file->mesh_count; i++) {
        if (!m[i].like) continue;
        if (m[m[i].like - 1].like) { give_up(0); m[i].colours = m[16].colours; }
        else m[i].colours = m[m[i].like - 1].colours;
    }
    *where = m;
    if (!tables) return;
    wall_count = 0;
    if (tables[0] == 0x112233) {
        u32 at = take_table(guest_of(tables) + 4, walls, wall_count);
        at = take_table(at, floors, floor_count);
        at = take_table(at, ropes, rope_count);
        at = take_table(at, places, place_count);
        at = take_table(at, markers, marker_count);
        take_table(at, paths, path_count);
    }
    free_cells();
}

PORT(80020b2c) void take_meshes(u32 *file) {
    U32(0x800d8164) = guest_of(file) + 4;
    U32(0x800d8210) = guest_of(file);
}

// ---- pictures ------------------------------------------------------------------------------------------------
GLOBAL(s32, packed_palettes, 0x800d75e0);
GLOBAL(s32, last_level_slot, 0x800d827c);
struct picture_entry {
    u32 where;                  // bit 31: 16 colours. Then the page, v and u, 10 bits each.
    u16 w, h;
    s16 slot, f0a;
};
struct picture_note { s16 slot, w; u16 h; s16 u, v, page, small; };

NOT_TRIED(80020b44, its input is the pictures of a level)
PORT(80020b44) void load_level_pictures(s32 *file) {
    packed_palettes = 1;
    last_level_slot = 0;
    S32(0x800d7d34) = 0;
    u32 at = guest_of(file) + 8;
    for (s32 i = 0; i < file[0]; i++) {
        const picture_entry e = *at_address<picture_entry>(at);
        u32 from = at + sizeof e;
        s32 u = e.where & 0x3ff, v = e.where >> 10 & 0x3ff, page = e.where >> 20 & 0xff, wide = e.w & 255 ? e.w & 255 : 256;
        if ((u32)e.slot - 0x200 < 0xbc) last_level_slot = e.slot;
        bool small = e.where >> 31;
        if (small) put_small_picture(from, e.w, e.h, e.slot, u, v, page);
        else put_picture(from, e.w, e.h, e.slot, u, v, page);
        s32 bytes = (small ? wide >> 1 : wide) * e.h;
        at = from + (bytes & ~1);
        if (bytes & (small ? 1 : 3)) at += 2;
        while (at & 3) at += 2;
    }
    if (at & 3) at += 2;
    for (s32 i = 0; i < file[1]; i++) {
        s16 count = S16(at), n = S16(at + 2);
        put_palette(at + 4, count, n);
        at += 4 + S16(at) * 2;
    }
    s32 notes = S32(at);                                        // pictures that will be loaded in these places later
    const picture_note *note = at_address<picture_note>(at + 4);
    for (s32 i = 0; i < notes; i++, note++) {
        if (note->small) note_small_picture(note->w, note->h, note->slot, note->u, note->v, note->page);
        else note_picture(note->w, note->h, note->slot, note->u, note->v, note->page);
    }
    guest<>(0x8009c6f8, 0);
    packed_palettes = 0;
}

// ---- odds and ends ----------------------------------------------------------------------------------------------
PORT(80020e68) s32 angle_to(s32 x, s32 z) {                      // from the origin, 0 along x
    if (!x) return !z ? 0 : z > 0 ? 0xc00 : 0x400;
    s32 a = catan(z * -0x1000 / x);
    return x < 0 ? a + 0x800 : a;
}

// Both screens black, as wide as a film needs them
PORT(8002165c) void blank_screens(s16 wide) {
    guest<>(0x800945e4, 0);
    guest<>(0x8009c65c, 0);
    clear_image(0, 0, wide, 240);
    clear_image(0, 256, wide, 240);
    guest<>(0x8009cfc4, 0x80118eb4);
    guest<>(0x8009c65c, 1);
    guest<>(0x8009c6f8, 0);
}
PORT(80021708) void nothing_here(void) {}
PORT(80021778) void nothing_there(void) { }

// Out of memory of some kind. The original writes what in the debugging font and stays there.
PORT(80021710) void show_trouble(s32) {
    for (;;) {
        guest<>(0x8009c6f8, 0);
        guest<>(0x800945e4, 0);
        guest<>(0x8009cd6c, guest_of(drawing));
        guest<>(0x8009cfc4, guest_of(drawing) + 0x5c);
    }
}
PORT(80020e48) void give_up(s32 code) { show_trouble(code); }
