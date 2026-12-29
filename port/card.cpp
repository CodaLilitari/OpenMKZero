// The memory card itself: whether there is one, reading and writing the file, and what stands in front of it for the
// console's own menu.
#include "saves.h"

// ---- asking for it ------------------------------------------------------------------------------------------------------
// The library is asked for something and says later how that went.
enum { LOOKED = 1, ACCEPTED = 2 };                              // what it has done
enum { FINE, NOTHING_THERE, WENT_WRONG, ANOTHER_ONE, NO_FORMAT, NO_FILE, FILE_THERE, NO_ROOM };        // how
enum : u32 { FILE_NAME = 0x80015138 };
enum { TIMES = 7 };
struct outcome { s32 what, how; };
static s32 ask(s32 without_waiting, outcome *o) { return guest<s32>(0x800a12c8, without_waiting, &o->what, &o->how); }
static void accept_it(void) { guest<>(0x800a0258, 0); }
static s32 how_it_is(void) {                                    // after it has been looked at and accepted
    on_stack<outcome> it;
    for (;;) {
        s32 state = ask(1, it);
        if (state == -1) guest<>(0x8009fffc, 0);
        else if (state != 1) wait_for_event(0x8009057c);
        else if (it->what == ACCEPTED) return it->how;
        else if (it->what == LOOKED) {
            if (it->how != FINE && it->how != ANOTHER_ONE) return NOTHING_THERE;
            accept_it();
        }
    }
}
NOT_TRIED(8009052c, it starts the library)
PORT(8009052c) void start_cards(void) { guest<>(0x8009ff0c, 0); guest<>(0x8009ff5c); }
NOT_TRIED(8009057c, it waits for the card)
PORT(8009057c) s32 card_state(void) {
    for (;; accept_it()) {
        s32 how = how_it_is();
        if (how != ANOTHER_ONE) return how == FINE ? READY : how == NO_FORMAT ? NOT_FORMATTED : NO_CARD;
    }
}

// ---- the file ----------------------------------------------------------------------------------------------------------------
enum { SIZE = 0x900 };
TRY_WITH(sum_of, 0, 0x800d8cb0)
PORT(80090b94) u32 sum_of(card_file *f) {                       // of everything but itself
    u32 sum = 0;
    for (u32 n = 0; n < SIZE / 4; n++) sum ^= ((const u32 *)(const void *)f)[n];
    return sum ^ f->sum;
}
NOT_TRIED(80090690, it waits for the card)
PORT(80090690) s32 read_card(card_file *to) {
    for (s32 tries = 0;;) {
        s32 how = how_it_is();
        if (how == ANOTHER_ONE) { accept_it(); continue; }
        if (how != FINE) return how == NO_FORMAT ? NOT_FORMATTED : NO_CARD;
        on_stack<outcome> it;
        do {
            guest<>(0x800a0ac8, 0, FILE_NAME, to, 0, SIZE);
            ask(0, it);
        } while (it->how == NO_FORMAT || it->how > NO_FILE);
        if (it->how == FINE) return sum_of(to) != to->sum ? SPOILT : READY;
        if (it->how == NO_FILE) { new_card_file(to); return READY; }
        if (it->how == NOTHING_THERE || (it->how == WENT_WRONG && ++tries >= TIMES)) return NO_CARD;
    }
}
static s32 make_file(void) {                                    // READY: it is there now. Below 0: the card has gone
    for (s32 tries = 0;;) switch (guest<s32>(0x800a13b8, 0, FILE_NAME, 1)) {
    case FINE: case FILE_THERE: return READY;
    case NOTHING_THERE: return -1;
    case WENT_WRONG: case NO_ROOM: if (++tries >= TIMES) return FULL_CARD; break;
    case NO_FORMAT: if (++tries >= TIMES) return NOT_FORMATTED; break;
    }
}
static s32 fill_file(const card_file *from) {                   // READY: done. Below 0: there is no file
    on_stack<outcome> it;
    for (s32 tries = 0;;) {
        guest<>(0x800a0d84, 0, FILE_NAME, from, 0, SIZE);
        ask(0, it);
        if (it->how == FINE) return READY;
        if (it->how == NO_FILE) return -1;
        if (++tries >= TIMES) return it->how == NO_FORMAT ? NOT_FORMATTED : NO_CARD;
    }
}
NOT_TRIED(80090888, it waits for the card)
PORT(80090888) s32 write_card(const card_file *from) {
    for (s32 tries = 0;;) {
        s32 how = how_it_is();
        if (how == NO_FORMAT) { if (++tries >= TIMES) return NOT_FORMATTED; accept_it(); continue; }
        if (how != FINE && how != ANOTHER_ONE) return NO_CARD;
        tries = 0;
        s32 made = READY;
        do {
            made = make_file();
            if (made == READY) made = fill_file(from); else if (made > 0) return made; else break;
            if (made >= 0) return made;
        } while (true);
    }
}
NOT_TRIED(80090af8, it formats the card)
PORT(80090af8) s32 format_the_card(void) {                      // 0: it has worked
    for (s32 left = TIMES;;) {
        s32 how = guest<s32>(0x800a17c8, 0);
        if (how == FINE) return 0;
        if (how != WENT_WRONG || !--left) return 1;
    }
}

// ---- its head: a title in wide letters, and a picture ---------------------------------------------------------------------------
PORT(80090cdc) u16 wide_letter(u8 c) {                          // in Shift-JIS, the high byte first
    struct range { u16 wide, narrow; };
    TABLE(range, ranges, 0x800beaf4, 3);                        // digits, capitals, small letters
    TABLE(u16, others, 0x800beb00, 33);
    static const u8 gaps[][2] = {{0x20, 0x2f}, {0x3a, 0x40}, {0x5b, 0x60}, {0x7b, 0x7e}};
    s32 wide = 0, before = 0;
    if (c >= '0' && c <= '9') wide = ranges[0].wide + c - ranges[0].narrow;
    else if (c >= 'A' && c <= 'Z') wide = ranges[1].wide + c - ranges[1].narrow;
    else if (c >= 'a' && c <= 'z') wide = ranges[2].wide + c - ranges[2].narrow;
    else for (const u8 (&gap)[2] : gaps) {
        if (c >= gap[0] && c <= gap[1]) wide = others[before + c - gap[0]];
        before += gap[1] - gap[0] + 1;
    }
    return wide << 8 | (wide >> 8 & 0xff);
}
static bool some_text(void) { u8 *c = psx_ram + 0x1fd000; for (int n = 0; n < 20; n++) c[n] = 32 + any(95); c[20] = 0; return true; }
TRY_WHEN(widen, some_text())
TRY_WITH(widen, 1, 0x801fd000)
PORT(80090e0c) void widen(u16 *to, const u8 *text) { while (*text) *to++ = wide_letter(*text++); }
TRY_WITH(new_card_file, 0, 0x800d8cb0)
PORT(80090bcc) void new_card_file(card_file *f) {
    enum : u32 { TITLE = 0x8001514c, COLOURS = 0x800bead4, PICTURE = 0x800bea54 };
    memset((void *)f, 0, SIZE);
    static const u8 mark[] = {'S', 'C', 0x11, 1};               // one picture, one block
    memcpy(f->picture, mark, sizeof mark);
    widen((u16 *)(f->picture + 4), table<u8>(TITLE));
    memcpy(f->picture + 0x60, table<u8>(COLOURS), 0x20);
    memcpy(f->picture + 0x80, table<u8>(PICTURE), 0x80);
    f->next = 0;
    for (s32 &empty : f->empty) empty = 1;
    f->sum = sum_of(f);
}

// ---- leftovers: nothing is in them --------------------------------------------------------------------------------------------------
PORT(800644e4) void empty_1(void) {}
PORT(800644ec) void empty_2(void) {}
PORT(800644f4) void empty_3(void) {}
PORT(80090e68) void before_main(void) {}
