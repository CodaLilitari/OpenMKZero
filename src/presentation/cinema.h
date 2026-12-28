/* Frame-preserving restoration of decoded 24-bit STR pictures. This stage reads
 * the visible framebuffer only. It cannot feed back into MDEC, XA or the game. */
#ifndef MKZ_CINEMA_H
#define MKZ_CINEMA_H
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

enum { MKZ_WIDTH = 320, MKZ_HEIGHT = 240, MKZ_AREA = MKZ_WIDTH * MKZ_HEIGHT, MKZ_SCALE = 3 };

typedef struct {
    uint32_t begin, end;
    uint16_t width, height;
    uint32_t gate;
} mkz_clip;

typedef struct {
    uint32_t rgba[MKZ_AREA];
    unsigned width, height, sector;
} mkz_frame;

typedef struct {
    mkz_clip clips[28];
    mkz_frame submitted[2], previous;
    uint8_t smooth[MKZ_AREA*4], rows[MKZ_AREA*12];
    unsigned reconstructed, repeats, cuts, used_profiles, last_id;
} mkz_film;

static mkz_film *mkz_open_profile(const char *path) {
    if (!path || !*path) return NULL;
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    mkz_film *m = (mkz_film *)calloc(1, sizeof(*m));
    uint8_t header[12];
    int ok = m && sizeof(mkz_clip)==16 &&
             fread(header,1,12,f)==12 && !memcmp(header,"MKZFMV01\x1c\0\0\0",12) &&
             fread(m->clips,16,28,f)==28 && fgetc(f)==EOF;
    fclose(f);
    if (ok) for (unsigned i=0; i<28; ++i) {
        const mkz_clip *c=&m->clips[i];
        if (c->end <= c->begin || (i && c->begin < m->clips[i-1].end) ||
            (c->width != 256 && c->width != 320) || c->height != 240 || c->gate < 6 || c->gate > 24)
            ok=0;
    }
    if (!ok) { free(m); return NULL; }
    return m;
}

static int mkz_clip8(int x) { return x < 0 ? 0 : x > 255 ? 255 : x; }

/* Three phases of a separable Catmull-Rom interpolator. Clamp overshoot
 * against the central pair with two levels of headroom for very fine lines. */
static uint8_t mkz_cubic(int a, int b, int c, int d) {
    int v = (-2*a + 21*b + 9*c - d + 13)/27;
    int lo = (b<c ? b : c)-2, hi = (b>c ? b : c)+2;
    return (uint8_t)mkz_clip8(v < lo ? lo : v > hi ? hi : v);
}

static void mkz_triplet(const uint8_t *s, uint8_t *d, int size, int step, int jump) {
    for (int i=0; i<size; ++i) {
        const uint8_t *a=s-(i>=2 ? 2 : i)*step, *b=i ? s-step : s;
        const uint8_t *e=s+(i+2<size ? 2 : size-1-i)*step, *c=i+1<size ? s+step : s;
        for (int j=0; j<3; ++j) {
            d[j]=mkz_cubic(c[j],s[j],b[j],a[j]);
            d[j+jump]=s[j];
            d[j+2*jump]=mkz_cubic(b[j],s[j],c[j],e[j]);
        }
        d[3]=d[3+jump]=d[3+2*jump]=255;
        if (i+1<size) { s+=step; d+=3*jump; }
    }
}

static int mkz_diff(const uint8_t *a, const uint8_t *b) {
    return abs((int)a[0]-b[0]) + 2*abs((int)a[1]-b[1]) + abs((int)a[2]-b[2]);
}

static unsigned mkz_clip_for(const mkz_film *m, const mkz_frame *p) {
    for (unsigned i=0; i<28; i++)
        if (p->sector >= m->clips[i].begin && p->sector < m->clips[i].end &&
            p->width == m->clips[i].width) return i+1;
    return 0;
}

static int mkz_repeat(const mkz_film *m, const mkz_frame *p) {
    const mkz_frame *prev=&m->previous;
    return p->width == prev->width && p->height == prev->height &&
        !memcmp(p->rgba, prev->rgba, p->width*p->height*4u);
}

static void mkz_reconstruct(mkz_film *m, const mkz_frame *p, uint8_t *pixels) {
    int w=(int)p->width, h=(int)p->height;
    const uint8_t *raw=(const uint8_t *)p->rgba, *past=(const uint8_t *)m->previous.rgba;
    unsigned id=mkz_clip_for(m,p);
    int gate = id ? (int)m->clips[id-1].gate : 10;
    if (id) m->used_profiles++;
    int temporal = m->previous.width==p->width && m->previous.height==p->height && id==m->last_id;
    if (temporal) {
        int distance=0;
        for (int i=0; i<w*h; i+=8) distance+=mkz_diff(raw+i*4,past+i*4);
        if (distance > w*h/8*4*16) { temporal=0; m->cuts++; }
    }
    /* Smooth small chroma steps preferentially at 8- and 16-pixel seams.
     * Luma edges, high-contrast lettering and moving objects retain the
     * current sample. Only accept a previous pixel when it agrees locally. */
    for (int y=0; y<h; y++) for (int x=0; x<w; x++) {
        int i=(y*w+x)*4;
        const uint8_t *mid=raw+i;
        int delta[3]={0}, weight=0;
        int offsets[4]={x ? -4 : 0, x+1<w ? 4 : 0, y ? -w*4 : 0, y+1<h ? w*4 : 0};
        for (int j=0; j<4; ++j) {
            const uint8_t *other=mid+offsets[j];
            int seam=((j<2 ? x : y)+(j&1)) % 8 == 0;
            int d=mkz_diff(mid,other), threshold=(seam ? 8 : 5)*gate;
            if (d>=threshold) continue;
            int k=(threshold-d)*(seam ? 4 : 1);
            for (int ch=0; ch<3; ch++) delta[ch]+=k*((int)other[ch]-mid[ch]);
            weight+=k;
        }
        int dy=(delta[0]+2*delta[1]+delta[2])/4;
        int agree=temporal ? gate*2-mkz_diff(mid,past+i) : 0;
        for (int ch=0; ch<3; ++ch) {
            int v=mid[ch]+(delta[ch]-dy/2)/(weight+gate*24);
            if (agree>0) v+=((int)past[i+ch]-v)*agree/(gate*9);
            m->smooth[i+ch]=(uint8_t)mkz_clip8(v);
        }
        m->smooth[i+3]=255;
    }
    for (int y=0; y<h; y++) mkz_triplet(m->smooth+y*w*4,m->rows+y*w*12,w,4,4);
    for (int x=0; x<3*w; x++) mkz_triplet(m->rows+4*x,pixels+4*x,h,w*12,w*12);
    m->previous=*p;
    m->last_id=id;
    m->reconstructed++;
}
#endif
