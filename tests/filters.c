/* Original, synthetic fixtures only. Exercise the same code the player and builder use. */
#include <assert.h>
#include <string.h>
#include "../recipes/filters.c"
#include "../src/presentation/cinema.h"

static void texture(void) {
    const uint8_t pixels[2]={0,1}, palette[4]={0,0,31,0};
    uint8_t image[4*8*4];
    assert(mkz_key((const uint8_t *)"hello",5)==UINT64_C(0xa430d84680aabd0b));
    assert(!mkz_scale(pixels,palette,2,1,3,image));
    assert(mkz_scale(pixels,palette,2,1,4,image));
    for (int y=0;y<4;y++) for (int x=0;x<8;x++) {
        const uint8_t *p=&image[(y*8+x)*4];
        assert(p[3]==(x<4?0:255));
        if (x>=3) assert(p[0]==255 && p[1]==0 && p[2]==0);
    }
}

static void sample(void) {
    int16_t pcm[28*4];
    double gain;
    uint8_t vag[16]={0x04,1,0x21,0x8f};
    assert(mkz_sound(vag,16,pcm,&gain)==112);
    assert(gain==1.0 && pcm[0]==256 && pcm[4]==512 && pcm[8]==-256 && pcm[12]==-2048);
    assert(pcm[1]!=pcm[0] && pcm[1]!=pcm[4]);
    vag[0]=0xf0;
    assert(!mkz_sound(vag,16,pcm,&gain));
    assert(!mkz_sound(vag,15,pcm,&gain));
}

static void dense(void) {
    int16_t input[1024];
    float aligned[2048], high[2048];
    for (int i=0; i<1024; ++i) input[i]=400;
    assert(!mkz_dense(input,1024,1,1,aligned,high,2048));
    assert(!mkz_dense(input,1024,2,0,aligned,high,2048));
    assert(!mkz_dense(input,150,2,1,aligned,high,2048));
    assert(mkz_dense(input,1024,2,1,aligned,high,2048)==2048);
    for (int i=256; i<1792; ++i) {
        assert(fabsf(aligned[i]-400.0f)<0.01f);
        assert(fabsf(high[i])<0.01f);
    }
    /* Alternating groups of high frequency impulses survive analysis.
     * Whole phases on the denser grid must reproduce the source exactly. */
    for (int i=0; i<1024; ++i) input[i]=(i%3==0 ? 600 : -300);
    assert(mkz_dense(input,1024,2,1,aligned,high,2048)==2048);
    for (int i=150; i<850; ++i) {
        assert(fabsf(aligned[i*2]-input[i])<0.01f);
        assert(fabsf(high[i*2])>299.0f);
    }
    assert(mkz_dense(input,1024,11025,7795,aligned,high,2048)==2048);
    assert(mkz_dense(input,1024,11025,5512,aligned,high,2048)==2047);
}

static void movie(void) {
    assert(!mkz_open_profile(NULL));
    mkz_film *m=(mkz_film *)calloc(1,sizeof(*m));
    uint8_t *out=(uint8_t *)malloc(MKZ_AREA*36);
    assert(m && out);
    mkz_frame *a=&m->submitted[0], *b=&m->submitted[1];
    m->clips[0]=(mkz_clip){100,200,320,240,13};
    a->width=320; a->height=240; a->sector=100;
    memset(a->rgba,0x20,sizeof(a->rgba));
    assert(!mkz_repeat(m,a));
    mkz_reconstruct(m,a,out);
    assert(mkz_repeat(m,a) && m->used_profiles==1);
    assert(out[0]==32 && out[3]==255 && out[MKZ_AREA*36-2]==32);
    *b=*a;
    memset(b->rgba,0xc0,sizeof(b->rgba));
    mkz_reconstruct(m,b,out);
    assert(m->cuts==1 && out[0]==192 && out[MKZ_AREA*36-2]==192);
    a->width=256;
    mkz_reconstruct(m,a,out);
    assert(m->cuts==1 && m->reconstructed==3 && m->used_profiles==2);
    assert(out[0]==32 && out[256*240*36-2]==32);
    free(out);
    free(m);
}

int main(void) {
    texture();
    sample();
    dense();
    movie();
    return 0;
}
