// Where one can walk, hang and fall: floors, walls, ropes and the curved walkways of the levels that turn.
#include "play.h"
#include "mkz.h"
#include "level.h"


enum { KEEP = 13, NO_FLOOR = 0x7fbc00 };
enum kind : u32 {                                               // platform::kind, wall::kind and so on
    LANDING = 0x300, DEEP = 0x100, WIDE = 0x200, POST = 0x300, // how it draws one who falls towards it
    HAS_EDGE = 0x800, HAS_CAMERA = 0x4000, NO_CEILING = 0x8000,
    WALL_PUSHES = 0x8000, WALL_HAS_CEILING = 0x4000, WALL_CEILING_HOLDS = 0x2000,
    ROPE_NEEDS_A_JUMP = 0x8000, PATH_CLOSED = 0x4000, PATH_IS_STEEP = 0x8000
};
GLOBAL(s32, highest_floor, 0x800d7f1c);
GLOBAL(s16, path_pause, 0x800d782c);                            // turns without looking for a walkway

static void straighten(obj *o) {                                // the way it goes is to the right again
    o->dirx = 4096;
    o->fae = o->dirz = 0;
}
static void come_to_rest(obj *o) { o->gravity = o->fall = 0; }

// ---- curves -------------------------------------------------------------------------------------------------
// Three kinds of curve through or along four points, as weights for t3, t2, t and 1. Only the last is used,
// which goes through its points (Catmull and Rom's). It is twice as large as it should be.
typedef s32 weights[16];
static const weights bezier = {-256, 768, -768, 256, 768, -1536, 768, 0, -768, 768, 0, 0, 256, 0, 0, 0},
    b_spline = {-8192, 24576, -24576, 8192, 24576, -49152, 24576, 0, -24576, 0, 24576, 0, 8192, 32768, 8192, 0},
    through = {-8192, 24576, -24576, 8192, 16384, -40960, 32768, -8192, -8192, 0, 8192, 0, 0, 16384, 0, 0};
PORT(80036934) void bezier_weights(s32 *out) { memcpy(out, bezier, sizeof bezier); }
PORT(8003698c) void b_spline_weights(s32 *out) { memcpy(out, b_spline, sizeof b_spline); }
PORT(800369ec) void curve_weights(s32 *out) { memcpy(out, through, sizeof through); }

PORT(80037cc4) s32 on_line(const s32 *from, const s32 *slope, s32 at) { return ((at - from[1]) * *slope >> 12) + from[0]; }
PORT(80036a50) void row_by_matrix(const s32 *row, const s32 *m, s32 *out) {
    for (int column = 0; column < 4; column++) {
        s32 sum = 0;
        for (int i = 0; i < 4; i++) sum += row[i] * m[4 * i + column] >> 13;
        out[column] = sum;
    }
}
PORT(80036ab4) void row_by_column(const s32 *row, const s32 *column, s32 *out) {
    s32 sum = 0;
    for (int i = 0; i < 4; i++) sum += row[i] * column[i] >> 13;
    *out = sum;
}

static vec mixed(const svec *p, const s32 *powers) {            // of four points
    TABLE(s32, m, 0x800d8c50, 16);
    s32 w[4];
    curve_weights(m);
    row_by_matrix(powers, m, w);
    for (s32 &v : w) v /= 2;
    vec out = {};
    for (int i = 0; i < 4; i++) {
        out.x += w[i] * p[i].x >> 13;
        out.y += w[i] * p[i].y >> 13;
        out.z += w[i] * p[i].z >> 13;
    }
    return out;
}
static vec point_on(const walkway *w, s32 piece, s32 t) {       // t: 8192 for a whole piece
    s32 square = t * t >> 13;
    const s32 powers[4] = {square * t >> 13, square, t, 8192};
    vec p = mixed(&w->points[piece], powers);
    p.x += w->x;
    p.y += w->y;
    p.z += w->z;
    return p;
}
static vec point_at(const walkway *w, u32 along) { return point_on(w, (s32)along >> 16, (along & 0xffff) >> 3); }

static s32 flat_distance(s32 x, s32 z) { return SquareRoot0(x * x + z * z); }

static bool tidy_path(void) {                                   // for the trials: a level of an ordinary size
    walkway *w = at_address<walkway>(argument(cpu, 0));
    w->count = 1 + (w->count & 31);
    w->x %= 4096; w->y %= 4096; w->z %= 4096;
    for (svec &p : w->points) { p.x %= 4096; p.y %= 4096; p.z %= 4096; }
    return true;
}

// The place on a walkway that is nearest to an object, by halves
TRY_WHEN(nearest_on_path, tidy_path())
PORT(80037148) s32 nearest_on_path(walkway *w, obj *o) {
    s32 low = 0, high = (w->count - 1) << 16 | 0xffff;
    for (int i = 0; i < 17; i++) {
        vec a = point_at(w, low), b = point_at(w, high);
        s32 x = o->x >> 8, z = o->z >> 8, middle = (high + low) >> 1;
        if (flat_distance(x - a.x, z - a.z) < flat_distance(x - b.x, z - b.z)) high = middle;
        else low = middle;
    }
    o->along = o->was_along = high;
    return 1;
}

// An object goes on along a walkway: where that is, and which way it runs there. 0 at its end, 2 where it is steep
TRY_WHEN(walk_path, (s32)argument(cpu, 0) < path_count)
PORT(800376a0) s32 walk_path(s32 n, s32 along, s32 speed, s32 *new_along, s32 *x, s32 *y, s32 *z, obj *o, svec *direction) {
    walkway *w = &paths[n];
    if (!w->there) return 0;
    if (along < w->start) { o->path = 0; return 0; }
    s32 piece = ((along - 0x10000) >> 16) + 1, result = 1;
    s32 t = (along & 0xffff) + ((speed >> 2 >> 4) * w->pace[piece] >> 12);
    if (t > 0xffff) {
        if (piece + 1 >= w->count) { o->path = 0; result = 0; }
        else { piece++; t = 0; }
    } else if (t < 0) {
        if (piece < 1) { piece = t = result = 0; path_pause = 2; o->path = 0; }
        else { piece--; t += 0x10000; }
    }
    t >>= 3;
    s32 square = t * t >> 13;
    vec p = point_on(w, piece, t);
    const s32 slope[4] = {3 * square, 2 * t, 8192, 0};
    vec way = mixed(&w->points[piece], slope);
    if (direction) { direction->x = way.x; direction->y = way.y; direction->z = way.z; }
    o->dirx = way.x;
    o->fae = angle_to(way.z, way.x) + 1024;
    o->dirz = way.z;
    *new_along = (piece << 16) + t * 8;
    *x = p.x << 8;
    *y = p.y << 8;
    *z = p.z << 8;
    if (w->kind & PATH_IS_STEEP && result > 0) result++;
    return result;
}

TRY_WHEN(meet_path, tidy_path())
PORT(80036af4) s32 meet_path(walkway *w, obj *o, proc *p, s32 n) {
    (void)p;
    if (!w->there || w->kind & PATH_CLOSED) return 0;
    if (path_pause > 0) { path_pause--; return 0; }
    path_pause = 0;
    if (o->path - 1 == n) return 1;
    vec a = point_on(w, 0, 0), b = point_on(w, w->count - 1, 8192);
    s32 next = (o->x + (o->speed >> 6)) >> 8, x = o->x >> 8, was = o->was_x >> 8;
    if (!(a.x < next && next < b.x) && !(x >= a.x && b.x >= x) && !(a.x >= was && x >= a.x) && !(was >= b.x && b.x >= x)) return 0;
    nearest_on_path(w, o);
    if (o->along < w->start || b.y + 64 < o->y >> 8) return 0;
    o->path = n + 1;
    return 1;
}

// ---- floors --------------------------------------------------------------------------------------------------------
static s32 first_x(const platform *g) { return g->x + g->points[0].x; }
static s32 last_x(const platform *g) { return g->x + g->points[g->count - 1].x; }
static s32 next_point(const platform *g, s32 x) {               // the first one to the right of x
    s32 i = 0;
    while (i < g->count && x >= g->x + g->points[i].x) i++;
    return i;
}

PORT(80037b8c) void find_floor_below(obj *o) {
    s32 best = 16000, x = o->x >> 8, y = o->y >> 8;
    o->floor_y = 0x7d0000;
    for (s32 n = 0; n < floor_count; n++) {
        const platform *g = &floors[n];
        s32 i = next_point(g, x);
        if (g->x + g->points[i].x < x || !i) continue;
        s32 floor = g->y + g->points[i].y;
        if (floor < y || floor - y >= best) continue;
        best = floor - y;
        o->floor_y = floor << 8;
    }
}

// The highest floor under a stretch of the level, or -1
PORT(800742a0) s16 floor_under(s32 width, s32 x, s32 y) {
    s32 best = -1, half = width >> 1;
    for (s32 n = 0; n < floor_count; n++) {
        const platform *g = &floors[n];
        if (floor_there[n] && x - half >= first_x(g) && last_x(g) >= x + half && g->y >= y && (best == -1 || g->y < floors[best].y)) best = n;
    }
    return best;
}

// One who falls is drawn towards the middle of a floor that is behind or before him.
static void draw_in(const platform *g, obj *o, s32 x, s32 y, s32 z) {
    if (o->fall <= 0) return;
    s32 dx = x - g->x, dz = z - g->z;
    vec to = {0, 0, g->z - z, 0}, way;
    u32 how = g->kind & LANDING;
    if (how == POST) {
        s32 away = flat_distance(dx, dz);
        if (away >= 96) return;
        to.x = g->x - x;
        VectorNormal(&to, &way);
        o->x = (x + (way.x * (away >> 1) >> 12)) << 8;
        o->z = (z + (way.z * (away >> 1) >> 12)) << 8;
    } else if (how == WIDE ? flat_distance(dx, dz) < 200 : how == DEEP && flat_distance(dx, 0) < 256) {
        s32 away = SquareRoot0(dz * dz) >> 2;
        VectorNormal(&to, &way);
        if (how == WIDE) o->y = (y + (way.y * away >> 12)) << 8;
        o->z = (z + (way.z * away >> 12)) << 8;
    }
}

static void off_the_rope(proc *p, s32 ground) {                 // his feet have come to a floor
    if (!p->on_rope || p->held->f368 < p->held->f36c) return;
    p->ground = ground;
    p->held->f39c = 0x100;
}

static void hang_from_edge(const platform *g, obj *o, proc *p, s32 n, s32 edge, s32 floor) {
    o->x = o->was_x = edge << 8;
    o->path = 0;
    o->grip = ~n;
    come_to_rest(o);
    straighten(o);
    o->z = o->was_z = g->z << 8;
    o->y = o->was_y = p->ground = (floor + o->height * 2) << 8;
}

PORT(80035bc0) void begin_hanging(void) {
    self->f3dc = 1;
    become(hero_control);
}

LIMITS(80035c4c, 3: 0..60)
TRY_WITH(meet_floor, 0, guest_of(&floors[any(floor_count)]))
PORT(80035c4c) s32 meet_floor(platform *g, obj *o, proc *p, s32 n) {
    if (o->fall < 0 || (p->on_rope && level)) {
        p->ground = 0x7d0000;
        o->grip = 0;
        return 1;
    }
    // The low byte marks a moving floor. Its edge and ceiling flags can still be set.
    s32 slack = (g->kind & 0xff) == 0x77 ? g->slack : 0, left = first_x(g), right = last_x(g);
    s32 x = o->x >> 8, y = o->y >> 8, z = o->z >> 8, was_y = o->was_y >> 8, height = o->height * 2;
    if (!o->grip) {
        draw_in(g, o, x, y, z);
        if (absolute(z - g->z) > 128) return 0;
        bool jumps = p->action == 0x308, mirrored = o->flags & MIRRORED, edge = g->kind & HAS_EDGE;
        if (x < left - (edge && (jumps || !mirrored) ? 32 : 0)) return 0;
        if (right + (edge && (jumps || mirrored) ? 32 : 0) < x) return 0;
    } else if (o->grip != n && ~o->grip != n) return 0;

    s32 floor = g->y + g->points[next_point(g, x)].y;
    if (!o->grip) {
        if (!(g->kind & NO_CEILING) && floor < y && floor < was_y && floor < y - height && floor < was_y - height) return 0;
        if (floor < highest_floor) highest_floor = floor;
    }
    if (o->grip < 0) {
        hang_from_edge(g, o, p, n, absolute(x - left) < absolute(x - right) ? left : right, floor);
        return 1;
    }
    if (!o->gravity && !p->in_air) {                            // on his feet
        if (x < left || right < x) return 0;
        if (absolute(slack) + 16 < absolute(floor - y) && !o->grip) return 0;
        off_the_rope(p, floor << 8);
        p->ground = floor << 8;
        o->path = 0;
        if (o->grip && o == hero_obj) { o->x = g->x << 8; o->y = g->y << 8; o->z = g->z << 8; }
        else { o->y = o->was_y = floor << 8; o->z = o->was_z = g->z << 8; }
        come_to_rest(o);
        if ((g->kind & LANDING) == POST && o != hero_obj) o->grip = n;
        straighten(o);
        p->f3d2 = n;
        if (g->kind & HAS_CAMERA && p == hero) {
            S32(0x800d7f5c) = g->camera_y << 8;
            if (!g->f98) S32(0x800f9008) = g->camera_y << 8;
        }
        return 1;
    }
    s32 now_y = o->y >> 8;
    if (o->y - o->was_y < 256) return 0;                        // he does not come down
    if (floor - slack >= was_y && now_y >= floor) {             // his feet pass it
        if (x < left || right < x) return 0;
        o->path = 0;
        o->y = o->was_y = floor << 8;
        come_to_rest(o);
        o->z = o->was_z = g->z << 8;
        off_the_rope(p, floor << 8);
        p->ground = floor << 8;
        p->in_air = 0;
        straighten(o);
        if ((g->kind & LANDING) == POST) { o->grip = n; o->x = g->x << 8; o->y = g->y << 8; o->z = g->z << 8; }
        return 1;
    }
    if (!(g->kind & HAS_EDGE)) return 0;
    if (x >= left && right >= x && floor >= was_y - height && now_y - height >= floor)      // from below, through it
        o->x = (o->speed <= 0 ? right + 1 : left - 1) << 8;
    if (o != hero_obj || p->action == 0x50a || floor - slack < was_y - height || now_y - height < floor) return 0;
    bool to_left = absolute(x - left) < absolute(x - right);    // his hands pass it
    if (to_left) o->flags &= ~MIRRORED;
    else o->flags |= MIRRORED;
    hang_from_edge(g, o, p, n, to_left ? left : right, floor);
    p->in_air = 0;
    proc *was = self;
    self = p;
    play_sound(19, 0, my_side());
    self = was;
    send(p, AT(begin_hanging));
    return 1;
}

// ---- walls ------------------------------------------------------------------------------------------------------------
TRY_WITH(meet_wall, 0, guest_of(&walls[any(wall_count)]))
PORT(800351b4) s32 meet_wall(wall *w, obj *o, proc *p) {
    GLOBAL(s32, tall, 0x800d7ff0);
    s32 half = w->w >> 1, left = w->x - half, right = w->x + half, top = w->y - w->h, x = o->x >> 8, y = o->y >> 8, z = o->z >> 8;
    tall = absolute(top_edge(o) - o->y - (o->height << 9));
    if (x < left || right < x || y < top) return 0;
    if (w->y < y && w->y < y - (p->on_rope ? o->height * 2 : tall >> 8)) return 0;
    if (z < w->z - half || w->z + half < z) return 0;
    s32 was_x = o->was_x, was_y = o->was_y, foot = w->y << 8;
    if (w->kind & WALL_PUSHES && left << 8 < was_x && was_x < right << 8 && top << 8 < was_y && was_y < foot) {
        o->x += o->x < w->x << 8 ? -0x1000 : 0x1000;
        return 1;
    }
    bool below = was_x >= left << 8 && right << 8 >= was_x;
    if (p->on_rope && o->y - was_y <= 0 && foot >= o->y - (o->height << 9) && below) {      // up a rope, against it
        o->fall = 0;
        o->was_y = o->y;
        o->y = ((w->y + 1) << 8) + (o->height << 9);
        hero->held->f36c = hero->held->f368;
        hero->held->f368 += (hero_obj->y - hero_obj->was_y) >> 8;
        return 1;
    }
    if ((was_y >= foot || was_y - tall >= foot) && below && w->kind & WALL_HAS_CEILING) {
        o->y = o->was_y = ((w->y + 1) << 8) + tall;
        if (!(w->kind & WALL_CEILING_HOLDS)) o->fall = 1;
        return 1;
    }
    bool from_right = absolute(right - x) < absolute(left - x);
    if (from_right ? o->x >= right << 8 : left << 8 >= o->x) return 0;
    if (p->action == 0x504) { o->x = was_x; return 1; }
    s32 edge = from_right ? right + 1 : left - 1;
    p->f3ae = 1;
    o->x = o->was_x = edge << 8;
    if (p->on_rope) {
        proc *rope = p->held;
        if (from_right ? rope->f35c < 0 : rope->f35c > 0) rope->f35c = 0;
        p->held->f360 = edge;
    }
    if (p->in_air) slow_down(o, 0x10000);
    return 1;
}

TRY_WHEN(wall_between, wall_count <= 200)                      // the size of wall_there, as in room_beside
PORT(80035074) s32 wall_between(obj *a, obj *b) {
    for (s32 n = 0; n < wall_count; n++) {
        if (!wall_there[n]) continue;
        const wall *w = &walls[n];
        s32 half = w->w >> 1, left = w->x - half, right = w->x + half, top = w->y - w->h, ya = a->y >> 8, yb = b->y >> 8;
        if (ya < top || w->y < ya || yb < top || w->y < yb) continue;
        s32 xa = a->was_x >> 8, xb = b->was_x >> 8;
        if ((left >= xa && xb >= right) || (left >= xb && xa >= right)) return 1;
    }
    return 0;
}

// ---- ropes ----------------------------------------------------------------------------------------------------------------
TRY_WITH(catch_rope, 0, guest_of(&ropes[any(rope_count)]))
TRY_WHEN(catch_rope, find_process(argument(cpu, 2) + 0x180, 0xffff))
PORT(80035634) s32 catch_rope(rope *r, obj *o, s32 n, proc *p) {
    if (!r->there) return 0;
    s32 x = o->x >> 8, y = o->y >> 8, was_x = o->was_x >> 8;
    if (y < r->y + r->points[0].y || r->y + r->points[r->count - 1].y + 96 < y) return p->on_rope != 0;
    if (p->on_rope) { p->ground = NO_FLOOR; return 1; }
    if (p->action - 0x200u < 0x100 && p->action != 0x202) return 0;
    if (p->action != 0x30a && r->kind & ROPE_NEEDS_A_JUMP) return 0;
    s32 way = (o->x - o->was_x) >> 8, here;
    const rope &drawn = drawn_ropes[n];
    if (drawn.y + drawn.points[1].y < y) here = drawn.x + drawn.points[1].x;
    else here = ((y - drawn.y) * find_process(n + 0x180, 0xffff)->f370 >> 17) + drawn.x;
    bool near_it = absolute(x - here) < 32, passes = !(r->kind & ROPE_NEEDS_A_JUMP);
    if (!(way >= 0 && (near_it || (passes && here >= was_x && x >= here))) &&
        !(way <= 0 && (near_it || (passes && was_x >= here && here >= x)))) return 0;
    proc *it = find_process(n + 0x180, 0xffff);
    if (it->held) it->held->held = nullptr;
    it->held = p;
    p->held = it;
    it->f39c = p->f39c = 0;
    s32 h = o->pic->h;
    it->f360 = here;
    it->f35c = o->speed >> 4;
    it->f364 = (o->y >> 8) - 24 - h;
    it->f374 = 4096;
    it->f370 = 0;
    it->f368 = it->f36c = it->f364 - (ropes[n].y + ropes[n].points[0].y) + 24 + h;
    o->x = o->was_x = here << 8;
    o->gravity = o->speed = o->fall = 0;
    o->fec = 0;
    p->on_rope = 1;
    p->ground = o->y;
    send(p, AT(begin_hanging));
    return 1;
}

// ---- all of it, for one fighter ----------------------------------------------------------------------------------------------------
PORT(80034f18) void lose_footing(void) {
    set_may(self->me, NOTHING);
    set_may(self->me, MAY_JUMPING);
    self->action = 0x30a;
    self->a6 = 0;
    own_colours();
    drop_load(self->me);
    drop_form(self->me);
    if (self->state & 0x10) jump(self->me, KEEP, KEEP, 0x7851, 4, 0);
    else {
        set_script(0, 22);
        self->script++;
        play(self->me);
        self->a6 = 0;
        jump(self->me, KEEP, KEEP, 0x7851, 4, -1);
        land();
    }
    end_move(self->me);
}
static void lose_ground(obj *o, proc *p) {
    if (!o->ff4) send(p, AT(lose_footing));
    p->ground = NO_FLOOR;
}

TRY_WHEN(meet_level, wall_count <= 100 && floor_count <= 100 && rope_count <= 30 && path_count <= 10)
PORT(80034850) void meet_level(obj *o) {
    proc *p = hero;
    if (o != hero_obj)
        for (u16 pid = 2; pid < 4; pid++) if ((p = find_process(pid, 0xffff)) && p->me == o) break;
    if (!p || p->action == 0x504) return;
    if (p->f3ec) p->f3ec--;
    s32 met = 0;
    if (p == hero && !(o->look & 0x4000) && p->health) {
        for (s32 n = 0; n < rope_count && !p->f3ec && !met; n++) met = catch_rope(&ropes[n], o, n, p);
        if (!met && p->on_rope) { p->on_rope = 0; lose_ground(o, p); return; }
    }
    if (!met || p->on_rope) {
        highest_floor = 0x7fff0000;
        S16(0x800d80b0) = 0;
        s32 n = 0;
        for (; n < floor_count; n++) if (floor_there[n] && (met = meet_floor(&floors[n], o, p, n))) break;
        if (met) S16(0x800d80b0) = (floors[n].kind & 0xf00) == WIDE;
        else {
            if (!p->on_rope) for (n = 0; n < path_count && !met; n++) met = meet_path(&paths[n], o, p, n);
            if (!met && !p->on_rope && !p->in_air) lose_ground(o, p);
        }
    }
    p->f3ae = 0;
    if (!(o->look & 0x8000))
        for (s32 n = 0; n < wall_count; n++) if (wall_there[n] && meet_wall(&walls[n], o, p)) break;
    find_floor_below(o);
    if (!p->on_rope) o->fall += o->flags & 0x800 ? o->gravity >> 1 : o->gravity * 2;
}

// ---- light ----------------------------------------------------------------------------------------------------------------------------------
// An object takes the light of the markers on its left and right, in the row that is nearest to its height.
TRY_WHEN(light_object, marker_count <= 200)
PORT(80034c64) void light_object(obj *o) {
    s32 x = o->x >> 8, y = o->y >> 8, row = (s32)0xc0000000, best = 0x40000000;
    for (s32 n = 0; n < marker_count; n++) {
        s32 away = absolute(y - markers[n].y);
        if (away < best) { best = away; row = markers[n].y; }
    }
    s32 left = -1, right = -1, best_left = 0x40000000, best_right = 0x40000000;
    for (s32 n = 0; n < marker_count; n++) {
        if (markers[n].y != row) continue;
        s32 away = absolute(markers[n].x - x);
        if (x >= markers[n].x) { if (away < best_left) { best_left = away; left = n; } }
        else if (away < best_right) { best_right = away; right = n; }
    }
    if (right == -1) right = left;
    if (left == -1) left = right;
    if (right == -1) { memset(o->r, 128, 12); return; }
    const marker &a = markers[left], &b = markers[right];
    s32 wide = b.x - a.x, part = ((x - a.x) << 8) / (wide ? wide : 1), rest = 256 - part;
    memset(o->r, (rest * a.r >> 8) + (part * b.r >> 8), 4);
    memset(o->g, (rest * a.g >> 8) + (part * b.g >> 8), 4);
    memset(o->b, (rest * a.b >> 8) + (part * b.b >> 8), 4);
}

// ---- what is near -------------------------------------------------------------------------------------------------
PORT(80047668) s32 is_within(const obj *o, const spot *s) {
    s32 x = o->x >> 8, y = o->y >> 8, half = s->w >> 1;
    return x >= s->x - half && x <= s->x + half && y <= s->y && y >= s->y - s->h;
}
PORT(8004770c) s32 is_as_high_as(s32 y, const spot *s) { y >>= 8; return y <= s->y && y >= s->y - s->h; }
TRY_WHEN(room_beside, wall_count <= 200)
PORT(800477a0) void room_beside(const obj *o, s32 *left, s32 *right) {      // to the nearest walls
    enum { FAR = 100000 };
    s32 to_left = FAR, to_right = FAR, x = o->x >> 8, y = o->y >> 8;
    for (s32 n = 0; n < wall_count; n++) {
        if (!wall_there[n]) continue;
        const wall &w = walls[n];
        if (y > w.y || y < w.y - w.h) continue;
        s32 off = w.x - x, half = w.w >> 1;
        if (off > 0) { if (off - half < to_right) to_right = off - half; }
        else if (absolute(off + half) < to_left) to_left = absolute(off + half);
    }
    *left = to_left;
    *right = to_right;
}
