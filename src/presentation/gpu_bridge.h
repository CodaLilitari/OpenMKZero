/* Included by the pinned SDL3 renderer in the external build. One context
 * owns the archive, movie textures and statistics. No global display state. */
#ifndef MKZ_GPU_BRIDGE_H
#define MKZ_GPU_BRIDGE_H
#include "../hooks.h"
extern int mkz_inflate(const uint8_t *, size_t, uint8_t *, size_t, uint32_t);
extern uint32_t mkz_disc_cursor(void);
extern int mkz_screen_clock(double *period, double *refresh);        /* pace.h */

static void mkz_open_tiles(psx_gpu_hw_ctx *ctx, const char *dir) {
    char *path=NULL;
    if (SDL_asprintf(&path,"%s/openmkzero.txp",dir)<0 || !path) return;
    FILE *file=fopen(path,"rb");
    SDL_free(path);
    if (!file) return;
    uint32_t count, index;
    uint8_t magic[8];
    uint32_t at=ctx->pack_count;
    int valid=fread(magic,1,8,file)==8 && !memcmp(magic,"MKZTEX01",8) &&
        fread(&index,4,1,file)==1 && fread(&count,4,1,file)==1 &&
        index>=16 && index<=2000000000u && count && count<=65536 &&
        !fseek(file,0,SEEK_END) && ftell(file)==(long)(index+count*24) &&
        !fseek(file,(long)index,SEEK_SET) &&
        grow_array((void **)&ctx->pack_entries,&ctx->pack_cap,at+count,sizeof(pack_entry));
    for (uint32_t i=0; valid && i<count; ++i) {
        pack_entry *e=&ctx->pack_entries[at+i];
        uint16_t w,h;
        memset(e,0,sizeof(*e));
        valid=fread(&e->hash,8,1,file)==1 && fread(&w,2,1,file)==1 &&
            fread(&h,2,1,file)==1 && fread(&e->offset,4,1,file)==1 &&
            fread(&e->size,4,1,file)==1 && fread(&e->checksum,4,1,file)==1 &&
            w>0 && w<=1024 && h>0 && h<=1024 && e->offset>=16 && e->offset<index &&
            e->size && e->size<=index-e->offset && e->size<=5*1024*1024 &&
            (!i || e->hash>ctx->pack_entries[at+i-1].hash);
        if (valid) { e->w=w; e->h=h; }
    }
    if (!valid) {
        fprintf(stderr,"OpenMKZero: invalid texture atlas, using original tiles\n");
        fclose(file);
        return;
    }
    ctx->atlas=file;
    ctx->pack_count+=count;
}

static int mkz_load_tile(psx_gpu_hw_ctx *ctx, pack_entry *e, uint8_t **rgba, uint32_t *w, uint32_t *h) {
    if (e->path) return psx_png_read_rgba(e->path,rgba,w,h);
    size_t bytes=(size_t)e->w*e->h*4;
    uint8_t *in=malloc(e->size), *out=malloc(bytes);
    int ok=in && out && !fseek(ctx->atlas,(long)e->offset,SEEK_SET) &&
        fread(in,1,e->size,ctx->atlas)==e->size && mkz_inflate(in,e->size,out,bytes,e->checksum);
    free(in);
    if (!ok) { free(out); ctx->failed_tiles++; return -1; }
    *rgba=out;
    *w=e->w;
    *h=e->h;
    return 0;
}

/* Fix the health strip and counter in the widened scene. Locate the HUD
 * by its actual page and CLUT. Do not squeeze any world or menu primitive. */
static int mkz_status_strip(hw_frame *f) {
    uint32_t first=0;
    for (uint32_t i=f->vtx_count; i>=3; i-=3) {
        hw_vertex *p=&f->verts[i-3];
        if (p->clut==0x7dc0 && (p->tpage & 0x1ff)==0xae && (p->flags & 1)) first=i-3;
    }
    if (!first) return 0;
    int changed=0;
    for (uint32_t i=first; i+2<f->vtx_count; i+=3) {
        hw_vertex *p=&f->verts[i];
        if ((p->flags&1) && p->clut!=0x7dc0 && p->clut!=0x7ec0) continue;
        int valid=1;
        for (int j=0; j<3; j++) {
            float y=p[j].y>=256 ? p[j].y-256 : p[j].y;
            if (y<8 || y>42 || p[j].x<0 || p[j].x>152) valid=0;
        }
        if (valid) {
            for (int j=0; j<3; j++) p[j].x=p[j].x*0.75f+1.0f;
            changed++;
        }
    }
    return changed;
}

/* The corners of the frame's triangles on their way to the graphics card. In the native player's pictures an edge can stand anywhere, now and then right on
 * the middle of a dot. There rounding would decide between the texel at the edge and whatever lies beside it in video memory, so the
 * corners take their texels from a little farther inside. */
static void mkz_copy_corners(hw_vertex *to, const hw_vertex *from, uint32_t count) {
    const float little=1.0f/256;
    if (!mkz_own_picture) { memcpy(to,from,(size_t)count*sizeof *to); return; }
    for (; count>=3; count-=3, from+=3, to+=3) {
        float u=SDL_min(from[0].u,SDL_min(from[1].u,from[2].u)), v=SDL_min(from[0].v,SDL_min(from[1].v,from[2].v));
        for (int i=0; i<3; i++) {
            hw_vertex c=from[i];
            c.u+=c.u>u ? -little : little;                /* all three can have the same one */
            c.v+=c.v>v ? -little : little;
            to[i]=c;
        }
    }
}

/* Pictures that come in step with the screen need no queue. In one, a late picture would hold up all that follow. */
static void mkz_show_the_newest(psx_gpu_hw_ctx *ctx) {
    const char *pace=psx_game_option("pace");
    if (!pace || strcmp(pace,"screen") || !SDL_WindowSupportsGPUPresentMode(ctx->dev,ctx->window,SDL_GPU_PRESENTMODE_MAILBOX)) return;
    SDL_SetGPUAllowedFramesInFlight(ctx->dev,3);          /* one on the screen, one that waits and one in work */
    SDL_SetGPUSwapchainParameters(ctx->dev,ctx->window,SDL_GPU_SWAPCHAINCOMPOSITION_SDR,SDL_GPU_PRESENTMODE_MAILBOX);
}

/* How evenly the pictures reach the window. The guest thread notes when it hands one over, the main thread when it has been
 * drawn. The first refresh of the screen after that is taken for the one that shows it. With OPENMKZERO_MEASURE a picture counts as
 * drawn when the graphics card has finished it, otherwise when it has got the orders. */
typedef struct { struct mkz_plan plan; Uint64 handed; } mkz_times;
static mkz_times mkz_handed[2];                           /* one for each of ctx->frames */
static struct {
    mkz_times of; Uint64 taken;                           /* the picture in work, and when the window's thread took it */
    Uint64 first, last, longest, longest_at;
    unsigned gaps; Uint32 gap[1<<16];                     /* microseconds */
    double seen; unsigned stays[8];                       /* for how many refreshes, 7 or more in the last */
    unsigned planned, in_time, why[6]; double by;         /* of the late ones, what held them up, and all their milliseconds */
    struct { double at, by, parts[6]; } late[64];
    unsigned drawn; double work, most;                    /* milliseconds */
} mkz_shown;
static void mkz_take_picture(int index) { mkz_shown.of=mkz_handed[index]; mkz_shown.taken=SDL_GetTicksNS(); }
static void mkz_note_picture(psx_gpu_hw_ctx *ctx, SDL_GPUFence *fence) {
    static int measure=-1;
    double period, refresh, seen=0;
    if (measure<0) measure=SDL_getenv("OPENMKZERO_MEASURE")!=NULL;
    Uint64 ordered=SDL_GetTicksNS();
    if (measure && fence) SDL_WaitForGPUFences(ctx->dev,true,&fence,1);
    Uint64 now=SDL_GetTicksNS();
    if (measure) {
        double work=(double)(now-mkz_shown.of.handed)/1e6;
        mkz_shown.drawn++;
        mkz_shown.work+=work;
        if (work>mkz_shown.most) mkz_shown.most=work;
    }
    if (!mkz_shown.last) mkz_shown.first=now;
    else {
        Uint64 gap=now-mkz_shown.last;
        if (gap>mkz_shown.longest) { mkz_shown.longest=gap; mkz_shown.longest_at=now; }
        if (mkz_shown.gaps<SDL_arraysize(mkz_shown.gap)) mkz_shown.gap[mkz_shown.gaps++]=(Uint32)(gap/1000);
    }
    if (mkz_screen_clock(&period,&refresh)) {
        seen=refresh+SDL_ceil(((double)now-refresh)/period)*period;
        if (mkz_shown.seen) {
            unsigned stays=(unsigned)SDL_floor((seen-mkz_shown.seen)/period+0.5);
            mkz_shown.stays[stays<7 ? stays : 7]++;
        }
        const struct mkz_plan *plan=&mkz_shown.of.plan;
        if (plan->when) {                                 /* less than a refresh before the one that should show it */
            mkz_shown.planned++;
            if (seen<plan->when+period) mkz_shown.in_time++;
            else {
                double parts[]={plan->behind,plan->overslept,plan->ready-plan->behind-plan->overslept,(double)(mkz_shown.taken-mkz_shown.of.handed),
                                (double)(ordered-mkz_shown.taken),(double)(now-ordered)};
                double by=(double)now-(refresh+SDL_ceil((plan->when-refresh)/period)*period);
                unsigned n=mkz_shown.planned-mkz_shown.in_time-1, most=0;
                for (unsigned i=1; i<SDL_arraysize(parts); i++) if (parts[i]>parts[most]) most=i;
                mkz_shown.why[most]++;
                mkz_shown.by+=by/1e6;
                if (n<SDL_arraysize(mkz_shown.late)) {
                    mkz_shown.late[n].at=(double)(now-mkz_shown.first)/1e9;
                    mkz_shown.late[n].by=by/1e6;
                    for (unsigned i=0; i<SDL_arraysize(parts); i++) mkz_shown.late[n].parts[i]=parts[i]/1e6;
                }
            }
        }
    }
    mkz_shown.seen=seen;
    mkz_shown.last=now;
}
static int SDLCALL mkz_shorter(const void *a, const void *b) {
    Uint32 x=*(const Uint32 *)a, y=*(const Uint32 *)b;
    return (x>y)-(x<y);
}
static void mkz_shown_report(FILE *out) {
    if (mkz_shown.gaps<2) return;
    SDL_qsort(mkz_shown.gap,mkz_shown.gaps,sizeof *mkz_shown.gap,mkz_shorter);
    Uint32 usual=mkz_shown.gap[mkz_shown.gaps/2];
    unsigned even=0, most=0;
    for (unsigned i=0; i<mkz_shown.gaps; i++) even+=mkz_shown.gap[i]+3000>=usual && mkz_shown.gap[i]<=usual+3000;
    fprintf(out,"Pictures: %u shown, %.2f ms apart, %.1f%% within 3 ms of that, longest %.1f ms after %.1f s\n",mkz_shown.gaps+1,
            usual/1000.0,100.0*even/mkz_shown.gaps,mkz_shown.longest/1e6,(mkz_shown.longest_at-mkz_shown.first)/1e9);
    if (mkz_shown.drawn) fprintf(out,"Drawn: %.1f ms after they were handed over, the longest %.1f ms\n",mkz_shown.work/mkz_shown.drawn,mkz_shown.most);
    for (unsigned i=0; i<8; i++) if (mkz_shown.stays[i]>mkz_shown.stays[most]) most=i;
    if (!mkz_shown.stays[most]) return;
    fprintf(out,"Refreshes: ");
    if (mkz_shown.planned) fprintf(out,"%u of %u pictures at the one they were made for, ",mkz_shown.in_time,mkz_shown.planned);
    fprintf(out,"most stayed for %u (",most);
    for (unsigned i=0; i<8; i++) fprintf(out,"%s%u",i ? " " : "",mkz_shown.stays[i]);
    fprintf(out," for 0, 1, 2 and so on)\n");
    unsigned late=mkz_shown.planned-mkz_shown.in_time;
    if (late) fprintf(out,"Late: by %.1f ms on average. The game was behind already for %u, overslept for %u and took long for %u, the window for %u, its orders for %u, the graphics card for %u\n",
                      mkz_shown.by/late,mkz_shown.why[0],mkz_shown.why[1],mkz_shown.why[2],mkz_shown.why[3],mkz_shown.why[4],mkz_shown.why[5]);
    for (unsigned i=0; i<late && i<SDL_arraysize(mkz_shown.late); i++) {
        const double *p=mkz_shown.late[i].parts;
        fprintf(out,"  late at %.3f s by %.2f: behind %.2f overslept %.2f game %.2f window %.2f orders %.2f card %.2f\n",mkz_shown.late[i].at,mkz_shown.late[i].by,p[0],p[1],p[2],p[3],p[4],p[5]);
    }
}
/* The window's thread rests here until there is something to draw, and looks after the window in between. */
void mkz_wait_for_picture(psx_gpu_hw_ctx *ctx) {
    SDL_LockMutex(ctx->mu);
    if (!ctx->has_pending) SDL_WaitConditionTimeout(ctx->cond,ctx->mu,2);
    SDL_UnlockMutex(ctx->mu);
}

/* The guest owns submitted[rec_idx] until handoff. The main thread uses the
 * other slot and never reaches into guest RAM. */
static void mkz_submit(psx_gpu_hw_ctx *ctx, psx_gpu_hw_display_info d, int world) {
    mkz_handed[ctx->rec_idx]=(mkz_times){mkz_plan,SDL_GetTicksNS()};
    mkz_view_is_wide = ctx->cfg.aspect == PSX_ASPECT_16_9_WIDE;
    if (world && !d.rgb24 && psx_gte_widescreen_enabled() && !mkz_own_picture)
        ctx->hud_frames += mkz_status_strip(&ctx->frames[ctx->rec_idx]) != 0;
    if (!ctx->cinema) return;
    mkz_frame *p=&ctx->cinema->submitted[ctx->rec_idx];
    p->width=p->height=0;
    if (d.rgb24 && !d.disabled && (d.w==256 || d.w==320) && d.h==240) {
        p->sector=mkz_film_sector ? mkz_film_sector : mkz_disc_cursor();
        psx_gpu_read_display(p->rgba,&p->width,&p->height);
    }
}

static void mkz_upload_movie(psx_gpu_hw_ctx *ctx, SDL_GPUCommandBuffer *cmd, int index) {
    mkz_film *m=ctx->cinema;
    if (!m) return;
    const mkz_frame *p=&m->submitted[index];
    if (!p->width) { ctx->movie_visible=0; m->previous.width=0; return; }
    if (ctx->movie_visible && mkz_repeat(m,p)) { m->repeats++; return; }
    ctx->movie_visible=0;
    uint32_t w=p->width*MKZ_SCALE, h=p->height*MKZ_SCALE;
    if (!ctx->movie) {
        SDL_GPUTextureCreateInfo ti={0};
        ti.type=SDL_GPU_TEXTURETYPE_2D;
        ti.format=SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
        ti.usage=SDL_GPU_TEXTUREUSAGE_SAMPLER;
        ti.width=MKZ_WIDTH*MKZ_SCALE;
        ti.height=MKZ_HEIGHT*MKZ_SCALE;
        ti.layer_count_or_depth=ti.num_levels=1;
        ctx->movie=SDL_CreateGPUTexture(ctx->dev,&ti);
    }
    if (!ctx->movie_buffer) {
        SDL_GPUTransferBufferCreateInfo info={0};
        info.usage=SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
        info.size=MKZ_AREA*4*MKZ_SCALE*MKZ_SCALE;
        ctx->movie_buffer=SDL_CreateGPUTransferBuffer(ctx->dev,&info);
    }
    if (!ctx->movie || !ctx->movie_buffer) return;
    uint8_t *dst=(uint8_t *)SDL_MapGPUTransferBuffer(ctx->dev,ctx->movie_buffer,true);
    if (!dst) return;
    mkz_reconstruct(m,p,dst);
    SDL_UnmapGPUTransferBuffer(ctx->dev,ctx->movie_buffer);
    SDL_GPUCopyPass *cp=SDL_BeginGPUCopyPass(cmd);
    if (!cp) return;
    SDL_GPUTextureTransferInfo source={ctx->movie_buffer,0,w,h};
    SDL_GPUTextureRegion target={ctx->movie,0,0,0,0,0,w,h,1};
    SDL_UploadToGPUTexture(cp,&source,&target,true);
    SDL_EndGPUCopyPass(cp);
    ctx->movie_visible=1;
}

static int mkz_blit_movie(psx_gpu_hw_ctx *ctx, SDL_GPUCommandBuffer *cmd,
                          SDL_GPUTexture *target, unsigned w, unsigned h, int aspect) {
    if (!ctx->movie_visible || !ctx->last_disp.rgb24 || ctx->last_disp.disabled) return 0;
    SDL_GPUBlitInfo b={0};
    b.load_op=SDL_GPU_LOADOP_CLEAR;
    b.clear_color.a=1;
    b.filter=SDL_GPU_FILTER_LINEAR;
    b.source.texture=ctx->movie;
    b.source.w=ctx->cinema->previous.width*MKZ_SCALE;
    b.source.h=ctx->cinema->previous.height*MKZ_SCALE;
    b.destination.texture=target;
    b.destination.w=w;
    b.destination.h=h;
    if (aspect) {
        if (w*3>h*4) { b.destination.w=h*4/3; b.destination.x=(w-b.destination.w)/2; }
        else { b.destination.h=w*3/4; b.destination.y=(h-b.destination.h)/2; }
    }
    SDL_BlitGPUTexture(cmd,&b);
    return 1;
}

void mkz_presentation_report(psx_gpu_hw_ctx *ctx, FILE *out) {
    unsigned resident=0, errors=0;
    for (uint32_t i=0; i<ctx->pack_count; ++i) {
        resident+=ctx->pack_entries[i].gpu_tex!=NULL;
        errors+=ctx->pack_entries[i].load_failed!=0;
    }
    fprintf(out,"OpenMKZero GPU: %u atlas uploads, %u failed, %u HUD frames, %s viewport\n",
            resident,errors,ctx->hud_frames,
            ctx->cfg.aspect==PSX_ASPECT_16_9_WIDE && !ctx->last_disp.rgb24 && ctx->frames_since_3d<6
            ? "wide" : "standard");
    if (mkz_triangles.all) fprintf(out,"Triangles: %llu of %llu with their exact corners\n",
                                   (unsigned long long)mkz_triangles.exact,(unsigned long long)mkz_triangles.all);
    if (SDL_getenv("OPENMKZERO_TRACE_TILES")) {
        for (uint32_t i=0; i<ctx->pack_count; ++i) {
            pack_entry *e=&ctx->pack_entries[i];
            if (!e->path && e->gpu_tex)
                fprintf(out,"atlas key: %016llx\n",(unsigned long long)e->hash);
        }
    }
    mkz_shown_report(out);
    if (ctx->edges_rgba) fprintf(out,"Edge filter: %u game draws\n",ctx->edges_draws);
    if (ctx->cinema) {
        mkz_film *m=ctx->cinema;
        fprintf(out,"Cinema: %u reconstructed, %u retained, %u cuts, %u profiled, %s\n",
                m->reconstructed,m->repeats,m->cuts,m->used_profiles,ctx->movie_visible ? "3x" : "standby");
    }
}
#endif
