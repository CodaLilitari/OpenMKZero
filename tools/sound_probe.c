/* Exercise the player's own dry voice, envelope, sample lookup and ENDX.
 * The scheduler and IRQ line are the only device seams in this fixture.
 * Each request on stdin contains byte count, pitch, then original VAG.
 * Reply on stdout with interleaved hardware and presentation samples. */
#include <stdio.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
#include "spu.c"

void psx_schedule(psx_event_id id, uint64_t when) { (void)id; (void)when; }
void psx_irq_raise(unsigned bit) { (void)bit; }

static int play(uint32_t size, uint32_t pitch, int packed) {
    uint8_t raw[65536];
    int16_t frames[1024][2];
    if (!size || size > sizeof raw || size % 16 || pitch < 512 || pitch > 4096) return 2;
    if (fread(raw, 1, size, stdin) != size) return 3;
    psx_spu_reset();
    psx_spu_direct_write_ram(0x2000, raw, size);
    psx_spu_note_write_done(0x2000, size);
    psx_spu_direct_write_reg(0x1aa, 0xc000);
    psx_spu_direct_write_reg(0, 0x3fff);
    psx_spu_direct_write_reg(2, 0x3fff);
    psx_spu_direct_write_reg(4, (uint16_t)pitch);
    psx_spu_direct_write_reg(6, 0x2000 / 8);
    psx_spu_direct_write_reg(8, 0x000f);
    psx_spu_direct_write_reg(0x188, 1);
    voice_state *v = &voices[0];
    uint32_t source = size / 16 * 28;
    if (!v->started || packed != !!v->pcm_wav || v->pcm_loop) return 4;
    if (packed && (v->pcm_wav->frames != source * 4 || v->pcm_wav->channels != 1 ||
                   v->pcm_wav->nominal_rate != 44100 || v->pcm_wav->sample_rate != 176400)) return 5;

    uint32_t count = (source * 4096 + pitch - 1) / pitch;
    for (uint32_t i = 0; i < count; ++i) {
        int32_t sample = voice_tick(v, 0, 0);
        int last = i + 1 == count;
        if (sample < -32768 || sample > 32767 || v->outx < -32768 || v->outx > 32767) return 6;
        if ((psx_spu_direct_read_reg(0x19c) & 1) != last ||
            (v->env.phase == ENV_OFF) != last || (packed && (v->pcm_env.phase == ENV_OFF) != last)) return 7;
        frames[i % 1024][0] = (int16_t)v->outx;
        frames[i % 1024][1] = (int16_t)sample;
        size_t n = i % 1024 + 1;
        if ((last || n == 1024) && fwrite(frames, sizeof frames[0], n, stdout) != n) return 8;
    }
    return 0;
}

int main(int argc, char **argv) {
#ifdef _WIN32
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    int packed = argc == 2;
    if (packed && (psx_audio_pack_load(argv[1]) || !psx_audio_pack_vag_count() ||
                   psx_audio_pack_xa_count())) return 1;
    uint32_t request[2], id = 0;
    for (;;) {
        size_t n = fread(request, 1, sizeof request, stdin);
        if (!n && feof(stdin)) break;
        if (n != sizeof request) return 9;
        int result = play(request[0], request[1], packed);
        if (result) {
            fprintf(stderr, "SPU probe request %u failed check %d\n", id, result);
            return result;
        }
        ++id;
    }
    return !id || (packed && psx_audio_pack_vag_hits() != id) || fflush(stdout);
}
