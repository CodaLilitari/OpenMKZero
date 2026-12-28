/* Offline functions used by tools/packs.py. No renderer, audio device or model needed. */
#include <stdint.h>
#include <math.h>
#include <stddef.h>
#include <stdlib.h>

#ifdef _WIN32
#define API __declspec(dllexport)
#else
#define API
#endif

static int limit(int x, int n) { return x < 0 ? 0 : x >= n ? n - 1 : x; }
static float cap(float f, float a, float b) { return f < a ? a : f > b ? b : f; }

API uint64_t mkz_key(const uint8_t *bytes, size_t n) {
    uint64_t h = UINT64_C(14695981039346656037);
    for (size_t i = 0; i < n; i++) h = (h ^ bytes[i]) * UINT64_C(1099511628211);
    return h;
}

typedef struct { float c[4]; } pixel;

static void spline(float f, float a[4]) {
    float g = 1 - f;
    a[0] = -0.5f*f*g*g;
    a[1] = 1 - f*f*(2.5f - 1.5f*f);
    a[2] = 1 - g*g*(2.5f - 1.5f*g);
    a[3] = -0.5f*g*f*f;
}

static float distance(const pixel *a, const pixel *b) {
    return fabsf(a->c[0] - b->c[0]) + fabsf(a->c[2] - b->c[2]) +
           2 * fabsf(a->c[1] - b->c[1]) + 2 * fabsf(a->c[3] - b->c[3]);
}

/* A tile is built in its own coordinate system. Filtering across the outer
 * border would mix unrelated sprites that share a texture page. */
API int mkz_scale(const uint8_t *indices, const uint8_t *clut, int w, int h, int s, uint8_t *out) {
    if (w < 1 || h < 1 || w > 256 || h > 256 || (s != 2 && s != 4)) return 0;
    pixel *src = (pixel *)malloc((size_t)w * h * sizeof(pixel));
    if (!src) return 0;
    for (int i = 0; i < w * h; ++i) {
        int j = indices[i] * 2;
        int rgb = clut[j] | (clut[j+1] << 8);
        for (int c = 0; c < 3; ++c) {
            int v = (rgb >> (5*c)) & 31;
            src[i].c[c] = (float)((v << 3) | (v >> 2));
        }
        src[i].c[3] = rgb ? 255 : 0;
    }
    float weights[4][4];
    for (int i = 0; i < s; i++) spline((i + 0.5f) / s, weights[i]);
    for (int y = 0; y < s*h; ++y) {
        int ry = y + s/2, y0 = ry / s - 1;
        float fy = (ry % s + 0.5f) / s, *wy = weights[ry % s];
        int row[4];
        for (int j = 0; j < 4; ++j) row[j] = limit(y0+j-1, h)*w;
        for (int x = 0; x < s*w; ++x) {
            int rx = x + s/2, x0 = rx / s - 1;
            float fx = (rx % s + 0.5f) / s, *wx = weights[rx % s];
            int col[4];
            for (int j = 0; j < 4; ++j) col[j] = limit(x0+j-1, w);
            pixel *a = &src[row[1]+col[1]], *b = &src[row[1]+col[2]];
            pixel *c = &src[row[2]+col[1]], *d = &src[row[2]+col[2]];
            uint8_t *dst = out + (y*s*w+x)*4;
            float k[4] = {(1-fx)*(1-fy),fx*(1-fy),(1-fx)*fy,fx*fy};
            pixel *near[4] = {a,b,c,d};
            float area = 0;
            for (int n = 0; n < 4; n++) area += k[n] * near[n]->c[3];
            dst[3] = area >= 127.5f ? 255 : 0;
            if (area < 255) {
                /* Remove transparent black from the color interpolation.
                 * Keep edge colors in masked texels for bilinear sampling. */
                for (int j = 0; j < 3; ++j) {
                    float sum=0;
                    for (int n=0; n<4; n++) sum += k[n]*near[n]->c[3]*near[n]->c[j];
                    dst[j] = area > 0 ? (uint8_t)(sum / area + 0.5f) : 0;
                }
                continue;
            }
            float diag = distance(a,d), anti = distance(b,c);
            float strength = cap((fabsf(diag-anti) - 24) / (diag + anti + 36),0,0.76f);
            float blend = strength * (1-fabsf(diag<anti ? fx-fy : 1-fx-fy));
            float sum[4]={0};
            for (int j=0; j<4; j++) for (int i=0; i<4; i++) {
                const pixel *p = &src[row[j]+col[i]];
                float wt = wy[j]*wx[i];
                if (p->c[3] > 0)
                    for (int ch=0; ch<4; ch++) sum[ch] += wt*p->c[ch];
            }
            for (int ch=0; ch<3; ch++) {
                float lo=a->c[ch], hi=lo;
                for (int n=1; n<4; n++) {
                    float v=near[n]->c[ch];
                    if (v < lo) lo=v;
                    if (v > hi) hi=v;
                }
                float v=cap(255*sum[ch]/sum[3],lo,hi);
                float along=diag<anti ? (k[0]*a->c[ch]+k[3]*d->c[ch])/(k[0]+k[3])
                                      : (k[1]*b->c[ch]+k[2]*c->c[ch])/(k[1]+k[2]);
                dst[ch]=(uint8_t)(v+blend*(along-v)+0.5f);
            }
        }
    }
    free(src);
    return 1;
}

/* Preserve source samples at phase zero. At fractional positions use a
 * normalized Blackman-windowed sine kernel. Pad with silence outside the cue. */
API int mkz_sound(const uint8_t *vag, int bytes, int16_t *out, double *gain) {
    static const int predictor[5][2]={{0,0},{60,0},{115,-52},{98,-55},{122,-60}};
    enum { PHASES=4, TAPS=160 };
    const double pi = 3.14159265358979323846;
    if (bytes < 16 || (bytes & 15) || bytes > 512 * 1024) return 0;
    int count=bytes/16*28;
    float *raw=(float *)calloc((size_t)count+TAPS, sizeof(float));
    float *mix=(float *)malloc((size_t)count*PHASES*sizeof(float));
    if (!raw || !mix) { free(raw); free(mix); return 0; }
    float *samples=raw+TAPS/2-1;
    int old=0, older=0, n=0;
    for (int i=0; i<bytes; i+=16) {
        int f=vag[i]>>4, shift=vag[i]&15;
        if (f>4 || shift>12) { free(raw); free(mix); return 0; }
        for (int j=0; j<28; j++) {
            int x=(vag[i+2+j/2]>>(4*(j&1)))&15;
            if (x>=8) x-=16;
            int v=((4096*x)>>shift)+((old*predictor[f][0]+older*predictor[f][1]+32)>>6);
            older=old;
            old=limit(v+32768,65536)-32768;
            samples[n++]=(float)old;
        }
    }
    float kernel[PHASES][TAPS];
    for (int ph=1; ph<PHASES; ++ph) {
        double s=0;
        for (int j=0; j<TAPS; j++) {
            double x = pi*(j-(TAPS/2-1)-(double)ph/PHASES);
            double z = x/(TAPS/2);
            double w = sin(x)/x*(0.42+0.5*cos(z)+0.08*cos(2*z));
            kernel[ph][j]=(float)w;
            s += w;
        }
        for (int j=0; j<TAPS; j++) kernel[ph][j] /= (float)s;
    }
    float peak=0;
    for (int i=0; i<count; ++i) {
        mix[i*4]=samples[i];
        for (int ph=1; ph<PHASES; ++ph) {
            float block[4]={0};
            for (int j=0; j<TAPS; j+=4)
                for (int k=0; k<4; ++k) block[k]+=raw[i+j+k]*kernel[ph][j+k];
            mix[i*4+ph]=(block[0]+block[1])+(block[2]+block[3]);
        }
        for (int ph=0; ph<PHASES; ++ph) {
            float v=fabsf(mix[i*4+ph]);
            if (v>peak) peak=v;
        }
    }
    *gain=peak>32767 ? 32767.0/peak : 1.0;
    for (int i=0; i<count*4; ++i) {
        double f=mix[i]*(*gain);
        out[i]=(int16_t)(f+(f<0 ? -0.5 : 0.5));
    }
    free(raw);
    free(mix);
    return count*4;
}

/* Sample an independently decoded cartridge voice on the four-phase SPU
 * timeline. The high-pass signal is used only to qualify the candidate.
 * Rates are a ratio to one decoded disc sample, never the game's pitch. */
API int mkz_dense(const int16_t *wave, int frames, int num, int den,
                  float *aligned, float *high, int capacity) {
    enum { BINS=1024, TAPS=160, HALF=TAPS/2 };
    const double pi=3.14159265358979323846;
    if (!wave || !aligned || !high || frames<2*HALF || frames>131072 ||
        den<1 || den>65536 || num<=den || num>3*den || capacity<1 || capacity>524288) return 0;
    int n=(int)((int64_t)frames*4*den/num);
    if (n>capacity) n=capacity;
    float (*kernel)[TAPS]=malloc(BINS*sizeof(*kernel));
    if (!kernel) return 0;
    for (int k=0; k<BINS; k++) {
        double sum=0;
        for (int j=0; j<TAPS; j++) {
            double x=pi*(j-HALF+1-(double)k/BINS), t=x/HALF;
            double w=(x==0 ? 1 : sin(x)/x)*(0.42+0.5*cos(t)+0.08*cos(2*t));
            kernel[k][j]=(float)w;
            sum+=w;
        }
        for (int j=0; j<TAPS; j++) kernel[k][j]/=(float)sum;
    }
    for (int i=0; i<n; i++) {
        int64_t index=((int64_t)i*num*BINS+2*den)/(4*den);
        int first=(int)(index/BINS)-HALF+1;
        const float *weights=kernel[index%BINS];
        double total=0;
        for (int j=first<0 ? -first : 0; j<TAPS && first+j<frames; j++)
            total+=wave[first+j]*weights[j];
        aligned[i]=(float)total;
    }
    free(kernel);
    /* The old Nyquist frequency is 1/8 cycle per sample here. Place the
     * analysis filter 8% above it to reduce leakage from the shared band. */
    double lp[TAPS+1], norm=0;
    for (int j=-HALF; j<=HALF; j++) {
        double x=j*pi, t=x/HALF;
        lp[j+HALF]=(j ? sin(0.27*x)/x : 0.27)*(0.42+0.5*cos(t)+0.08*cos(2*t));
        norm+=lp[j+HALF];
    }
    for (int i=0; i<n; i++) {
        double sum=0;
        for (int j=i<HALF ? -i : -HALF; j<=HALF && i+j<n; j++)
            sum+=aligned[i+j]*lp[j+HALF];
        high[i]=aligned[i]-(float)(sum/norm);
    }
    return n;
}
