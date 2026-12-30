/* OpenMKZero US cartridge bring-up. No cartridge or firmware data is included. */
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "n64.h"
#include "rsp.h"
#include "display.h"
#ifdef MKZ_FRONTEND
#include "r43_sdl.h"
#include "keymap.h"
static r43_sdl *video;
static int live, quit, verified_output;
static void close_window(void) { r43_sdl_close(video); }
#else
static const int verified_output = 0;
#endif

static n64 board;
static n64_rsp rsp;
static uint8_t ram[4u << 20], cart[16u << 20];
static uint32_t tail[16];
static uint32_t seen;
static FILE *logfile;
static n64_display display;
static unsigned target_frames = 1;
static int silent;
static struct {
    uint32_t tasks, buffers, rate, first_field, peak, submitted;
    uint64_t samples, active, hash;
} audio;
static uint64_t limit, idle;
typedef struct { unsigned first, stop, buttons; } press;
static press input[256];
static unsigned nkeys;

static int script(const char *path) {
    char line[160];
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    int good = 1;
    while (fgets(line, sizeof line, f)) {
        if (*line == '#' || *line == '\n' || *line == '\r') continue;
        char extra;
        press key;
        if (nkeys >= 256 || sscanf(line, "%u %u %x %c",
                &key.first, &key.stop, &key.buttons, &extra) != 3 ||
                key.first >= key.stop || key.buttons > 0xffffu) { good = 0; break; }
        input[nkeys++] = key;
    }
    if (ferror(f)) good = 0;
    return !fclose(f) && good;
}

static void buttons(n64 *s) {
    s->joypad = 0;
    for (unsigned i = 0; i < nkeys; ++i)
        if (display.frames >= input[i].first && display.frames < input[i].stop)
            s->joypad |= input[i].buttons << 16;
}
typedef struct {
    uint32_t slot, offset, length;
    const r43_program *program;
} bank;
#include "banks.h"
static uint32_t bank_slot;

/* This idle thread is an unconditional two-instruction loop. Only coalesce
 * complete iterations strictly before the next interrupt or run boundary. */
static void wait_idle(r43 *c) {
    uint64_t next = limit;
    const uint64_t events[] = {board.vi_deadline, board.ai_end, board.pi_end, board.si_end};
    for (unsigned i = 0; i < sizeof events / sizeof *events; ++i)
        if (events[i] && events[i] < next) next = events[i];
    uint32_t until_timer = c->cp0[R43_COMPARE] - c->cp0[R43_COUNT];
    if (!until_timer || next <= c->steps + 4) return;
    uint64_t pairs = (next - c->steps - 2) / 2;
    if (pairs >= until_timer) pairs = until_timer - 1u;
    c->cp0[R43_COUNT] += (uint32_t)pairs;
    c->steps += pairs * 2;
    idle += pairs * 2;
}

/* Only aggregate evidence is reported. The player never writes a soundtrack. */
static void pcm(n64 *s, const uint8_t *data, uint32_t bytes, uint32_t hz) {
    ++audio.buffers;
    audio.rate = hz;
    audio.samples += bytes / 4;
#ifdef MKZ_FRONTEND
    if (live) r43_sdl_pace(video, s->fields, 60);
    static int failed;
    if (!failed && !r43_sdl_audio(video, data, bytes, hz)) {
        fprintf(stderr, "SDL audio unavailable: %s\n", r43_sdl_error());
        failed = 1;
        if (!live) r43_fail(&s->cpu, R43_HOST, 0);
    }
    if (!failed && !r43_sdl_fast_forward(video)) ++audio.submitted;
    if (live) return;
#endif
    for (uint32_t i = 0; i < bytes; i += 4) {
        int active = 0;
        for (uint32_t j = i; j < i + 4; j += 2) {
            unsigned value = data[j] << 8 | data[j + 1];
            unsigned level = value & 0x8000 ? 65536 - value : value;
            if (level) active = 1;
            if (level > audio.peak) audio.peak = level;
            audio.hash = (audio.hash ^ data[j]) * UINT64_C(1099511628211);
            audio.hash = (audio.hash ^ data[j + 1]) * UINT64_C(1099511628211);
        }
        if (active) {
            if (!audio.active) audio.first_field = s->fields;
            ++audio.active;
        }
    }
}

static int task(n64 *s) {
    int drew = n64_draw(s, &display);
    if (!drew) {
        if (display.task != 2) return 0;
        if (!silent) {
            rsp_result result = n64_rsp_run(s, &rsp, 3000000);
            if (result != RSP_BREAK || !(s->sp[4] & 0x200)) {
                fprintf(stderr, "Audio task %u failed (result %d, pc %04x, word %08x, status %08x)\n",
                        audio.tasks, result, rsp.pc, rsp.word, s->sp[4]);
                return 0;
            }
            ++audio.tasks;
            return 1; /* The program set SIG2 and executed BREAK. */
        }
        ++display.audio_ignored;
    }
    if (drew) {
        buttons(s);
#ifdef MKZ_FRONTEND
        int verify = !live && display.frames == target_frames;
        if (!r43_sdl_present(video, s, &display, verify)) {
            fprintf(stderr, "SDL presentation error: %s\n", r43_sdl_error());
            return 0;
        }
        if (verify) verified_output = 1;
        quit = !r43_sdl_poll(video);
        if (live) {
            s->joypad |= r43_sdl_buttons(video);
            r43_sdl_pace(video, s->fields, 60);
        }
        if (quit) r43_fail(&s->cpu, R43_HOST, display.frames);
#endif
    }
    if (drew && display.frames == target_frames) {
        r43_fail(&s->cpu, R43_HOST, display.frames);
    }
    s->sp[4] |= 0x203; /* HALT, BROKE, task done */
    if (s->sp[4] & 0x40) s->mi[2] |= 1;
    if (drew) s->mi[2] |= 32;
    return 1;
}

static void dma(n64 *s, uint32_t offset, uint32_t dest, uint32_t len) {
    if (logfile) fprintf(logfile, "%u\t%08x\t%08x\t%u\n", s->fields, offset, dest, len);
    r43 *c = &s->cpu;
    uint32_t base = BANK_BASE & 0x1fffffffu;
    if (c->overlay && dest < base + (c->overlay_end - BANK_BASE) && dest + len > base) {
        c->overlay = NULL;
        bank_slot = 0;
    }
    for (size_t i = 0; i < sizeof banks / sizeof *banks; ++i) {
        const bank *b = &banks[i];
        if (offset < b->offset || offset >= b->offset + b->length ||
            dest != base + offset - b->offset || offset + len != b->offset + b->length) continue;
        if (base + (uint64_t)b->length > c->ram_size ||
            memcmp(c->ram + base, s->rom + b->offset, b->length)) continue;
        c->overlay = b->program;
        c->overlay_base = BANK_BASE;
        c->overlay_end = BANK_BASE + b->length;
        bank_slot = b->slot;
    }
}

static void observe(r43 *c) {
    n64_events(c);
    if (c->pc == 0x80000574u) wait_idle(c);
    tail[c->blocks & 15] = c->pc;
    switch (c->pc) {
    case 0x80000450: seen |= 1; break;
    case 0x800004ac: seen |= 2; break;
    case 0x8008aa28: seen |= 4; break;
    case 0x80000590: seen |= 8; break;
    case 0x800016f0: seen |= 16; break;
    case 0x80000a70: seen |= 32; break;
    case 0x80000b20: seen |= 64; break;
    case 0x8008dc30: seen |= 128; break;
    }
}

static int bootstrap(r43 *c) {
    /* BSS is cleared in units of eight. Verify every byte and a guard beyond the end. */
    memset(ram + 0xb43c0, 0xa5, 0x238a71);
    r43_run(c, &r43_compiled, 4 + 6 * (0x238a70 / 8) + 5);
    if (c->stop != R43_LIMIT || c->steps != 1746909 || c->pc != 0x80000450 ||
        c->g[29] != r43_word(0x802e83c0) || c->g[8] != r43_word(0x802ece30) ||
        c->g[9] || ram[0x2ece30] != 0xa5) return 0;
    for (unsigned i = 0xb43c0; i < 0x2ece30; ++i) if (ram[i]) return 0;
    ram[0x2ece30] = 0;
    return 1;
}

int main(int argc, char **argv) {
    if (argc < 2 || argc > 9) {
        fprintf(stderr, "usage: bringup US.Z64 [--silent | steps [dma.tsv [ram.bin|- [frame.ppm [target [--audio|--silent [input]]]]]]]\n");
        return 2;
    }
    FILE *f = fopen(argv[1], "rb");
    if (!f || fread(cart, 1, sizeof cart, f) != sizeof cart || getc(f) != EOF) return 2;
    fclose(f);
    if (memcmp(cart + 0x3b, "NMYE", 4) ||
        !n64_start(&board, ram, sizeof ram, cart, sizeof cart, 0x80000400)) return 2;
    board.vector = 0x80095dd0;
    board.dma = dma;
    board.task = task;
    if (argc == 3 && !strcmp(argv[2], "--silent")) {
        silent = 1;
        argc = 2;
    }
    if (argc >= 7) target_frames = (unsigned)strtoul(argv[6], NULL, 0);
    if (argc >= 8) {
        if (!strcmp(argv[7], "--silent")) silent = 1;
        else if (strcmp(argv[7], "--audio")) return 2;
    }
    if (argc >= 9 && !script(argv[8])) return 2;
    audio.hash = UINT64_C(14695981039346656037);
    if (!silent) board.audio = pcm;
#ifdef MKZ_FRONTEND
    if (argc == 2) {
        target_frames = 0;
        fprintf(stderr, "N64 preview (%s). Press Start, Tab speeds up and mutes, Esc exits.\n",
                silent ? "audio tasks skipped" : "cartridge audio");
    }
    live = argc == 2;
    video = r43_sdl_open(silent ? "OpenMKZero | N64 preview | silent" : "OpenMKZero | N64 preview",
                         live ? 960 : 320, live ? 720 : 240, !live);
    if (!video) {
        fprintf(stderr, "SDL startup error: %s\n", r43_sdl_error());
        return 2;
    }
    atexit(close_window);
    if (live && !mkz_keymap(SDL_getenv("OPENMKZERO_KEYS"))) {
        fprintf(stderr, "Invalid keyboard bindings\n");
        return 2;
    }
#endif
    buttons(&board);
    r43 *c = &board.cpu;
    c->event = observe;
    if (argc >= 4) {
        logfile = fopen(argv[3], "w");
        if (!logfile) return 2;
        fprintf(logfile, "vi\tcart_offset\tram_offset\tbytes\n");
    }
    int ok = bootstrap(c);
    if (ok && (argc >= 3 || !target_frames)) {
        uint64_t budget = argc >= 3 ? strtoull(argv[2], NULL, 0) : UINT64_MAX - c->steps;
        if (budget > UINT64_MAX - c->steps) return 2;
        limit = c->steps + budget;
        r43_run(c, &r43_compiled, budget);
    }
    if (logfile && fclose(logfile)) return 2;
    if (argc >= 5 && strcmp(argv[4], "-")) {
        FILE *out = fopen(argv[4], "wb");
        if (!out || fwrite(ram, 1, sizeof ram, out) != sizeof ram || fclose(out)) return 2;
    }
    int reached = ok && target_frames && display.frames == target_frames && c->stop == R43_HOST;
#ifdef MKZ_FRONTEND
    if (live && quit && c->stop == R43_HOST) return 0;
#endif
    if (argc >= 6 && reached && !n64_ppm(&board, &display, argv[5])) return 2;
    printf("{\"readback\":%s,\"slot\":%u,\"triangles\":%u,\"audio_skipped\":%u,\"idle_steps\":%" PRIu64 ",",
           verified_output ? "true" : "false", bank_slot, display.triangles, display.audio_ignored, idle);
    printf("\"audio_submitted\":%u,\"audio\":{\"tasks\":%u,\"buffers\":%u,\"pending\":%u,"
           "\"hz\":%u,\"frames\":%" PRIu64 ",\"active\":%" PRIu64 ",\"first_field\":%u,"
           "\"peak\":%u,\"fnv1a64\":\"%016" PRIx64 "\"},",
           audio.submitted, audio.tasks, audio.buffers, !!board.ai_bytes, audio.rate, audio.samples,
           audio.active, audio.first_field, audio.peak, audio.hash);
    printf("\"frames\":%u,\"rectangles\":%u,\"task\":%u,\"last_dl\":\"%08x\","
           "\"dl_word\":\"%08x\",\"framebuffer\":\"%08x\",",
           display.frames, display.rects, display.task, display.last_pc, display.bad_word, display.address);
    printf("\"bootstrap\":%s,\"stop\":\"%s\",\"pc\":\"%08x\",\"detail\":\"%08x\","
           "\"steps\":%" PRIu64 ",\"blocks\":%" PRIu64 ",\"sp\":\"%08x\",\"ra\":\"%08x\","
           "\"status\":\"%08x\",\"cause\":\"%08x\",\"epc\":\"%08x\",\"entries\":%u,"
           "\"fields\":%u,\"vi_updates\":%u,\"origin\":\"%08x\",\"irqs\":%u,"
           "\"mi\":%u,\"mask\":%u,\"pi\":%u,\"cart_bytes\":%" PRIu64 ","
           "\"si\":%u,\"rsp\":%u,\"cache\":%" PRIu64 ",\"tail\":[",
           ok ? "true" : "false", reached ? "frame" : r43_reason_name(c->stop), c->pc, c->bad, c->steps, c->blocks,
           (uint32_t)c->g[29], (uint32_t)c->g[31], c->cp0[12], c->cp0[13], c->cp0[14], seen,
           board.fields, board.vi_updates, board.vi[1], board.irq, board.mi[2], board.mi[3],
           board.pi_count, board.pi_bytes, board.si_count, board.sp_count, c->cache_ops);
    for (int i = 1; i <= 16; ++i)
        printf("%s\"%08x\"", i == 1 ? "" : ",", tail[(c->blocks + i) & 15]);
    printf("]}\n");
    return !ok ? 3 : reached || c->stop == R43_LIMIT ? 0 : 4;
}
