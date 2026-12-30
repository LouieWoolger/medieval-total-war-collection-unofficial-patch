/* Video Options displays dimensions and SetDisplayMode consumes dimensions.
 * The index in Medieval.Cfg, however, is an ordinal in the ORIGINAL per-row
 * vector. Keep both vectors and every mode record intact. */
#ifndef MTW_RESOLUTION_STEPS_H
#define MTW_RESOLUTION_STEPS_H
#include "resolution_filter_core.h"
#include <string.h>

/* One entry per usable size on this D3D output. The adapter MAY
 * advertise scaled sizes beyond the preferred physical dimensions.
 * A zero count means enumeration was unavailable (use game modes). */
typedef struct { uint32_t width,height,hz; } ModeSize;
typedef struct {
    uint32_t width,height,count;
    ModeSize sizes[MTW_RESOLUTION_FILTER_CAPACITY];
} ModeList;
#define NO_STEP UINT32_MAX

static void panel_limit(ModeList *p,uint32_t w,uint32_t h,int rotated) {
    if (!w || !h || w>65535 || h>65535) return;
    if (rotated) { uint32_t tmp=w;w=h;h=tmp; }
    /* Mirrored paths must fit every active target. */
    if (!p->width || w<p->width) p->width=w;
    if (!p->height || h<p->height) p->height=h;
}

static void add_mode(ModeList *p,uint32_t w,uint32_t h,uint32_t hz) {
    for (uint32_t i=0;i<p->count;i++) {
        ModeSize *m=p->sizes+i;
        if (m->width==w && m->height==h) {
            if (hz>m->hz) m->hz=hz;
            return;
        }
    }
    if (w && h && p->count<MTW_RESOLUTION_FILTER_CAPACITY)
        p->sizes[p->count++]=(ModeSize){w,h,hz};
}

static const ModeSize *supported_mode(const ModeList *p,uint32_t w,uint32_t h) {
    if (p->width && (w>p->width || h>p->height)) return NULL;
    for (uint32_t i=0;i<p->count;i++)
        if (p->sizes[i].width==w && p->sizes[i].height==h) return p->sizes+i;
    return NULL;
}

enum { SLIDER_TRAVEL=82 };
typedef struct {
    uint32_t stop;      /* ordinal -> visible position */
    uint32_t preferred; /* visible position -> ordinal */
} ResolutionStep;

static uint32_t resolution_steps(ResolutionStep *map, const mtw_resolution_record *modes,
        uint32_t modes_size, const uint32_t *vector, uint32_t size, unsigned eligibility,
        const ModeList *panel) {
    uint32_t stops=0;
    if (!map || !modes || !vector || (eligibility!=1 && eligibility!=3)) return 0;
    for (uint32_t i=0;i<size;i++) {
        map[i].stop=NO_STEP;
        if (vector[i]>=modes_size) return 0;
        const mtw_resolution_record *r=modes+vector[i];
        if (!r->flags[eligibility] || !r->width || !r->height) return 0;
        if (panel && ((panel->width && (r->width>panel->width || r->height>panel->height)) ||
            (panel->count && !supported_mode(panel,r->width,r->height)))) continue;
        uint32_t s;
        for (s=0;s<stops;s++) {
            const mtw_resolution_record *old=modes+vector[map[s].preferred];
            if (old->width==r->width && old->height==r->height) {
                /* The game's picker ends on the last equal match. Only
                 * substitute indistinguishable records automatically. */
                if (!memcmp(old,r,sizeof *r)) map[s].preferred=i;
                break;
            }
        }
        if (s==stops) map[stops++].preferred=i;
        map[i].stop=s;
    }
    return stops;
}

static int thumb_pixel(uint32_t stop,uint32_t stops) {
    if (stops<=1 || !stop) return 0;
    if (stop>=stops-1) return SLIDER_TRAVEL;
    int pixel=(int)((stop*SLIDER_TRAVEL+(stops-1)/2)/(stops-1));
    /* Allow a single step even on a list denser than the track. */
    return pixel<1 ? 1 : pixel>=SLIDER_TRAVEL ? SLIDER_TRAVEL-1 : pixel;
}

static uint32_t thumb_stop(uint32_t stop,uint32_t stops,int pixel,int dragging) {
    if (stops<=1) return 0;
    if (dragging) {
        if (pixel<=0) return 0;
        if (pixel>=SLIDER_TRAVEL) return stops-1;
        return ((uint32_t)pixel*(stops-1)+SLIDER_TRAVEL/2)/SLIDER_TRAVEL;
    }
    /* The game rounds the arrow delta UP. Converting that rounded delta
     * back to a stop can skip a neighbour. Use just its direction. */
    int before=thumb_pixel(stop,stops);
    if (pixel<before && stop) return stop-1;
    if (pixel>before && stop+1<stops) return stop+1;
    return stop;
}

/* Locate an exact size after re-enumeration. Failing that, prefer the
 * Collection's 800x600 default if present, then a valid row entry. */
static uint32_t restore_ordinal(const mtw_resolution_record *modes,uint32_t count,
        const uint32_t *vector,uint32_t length,uint32_t saved,
        uint32_t width,uint32_t height,int *missing,const ResolutionStep *map) {
    uint32_t match=length,standard=length,first=length;
    *missing=0;
    for (uint32_t i=0;i<length;i++) {
        if (vector[i]>=count || (map && map[i].stop==NO_STEP)) continue;
        if (first==length) first=i;
        const mtw_resolution_record *r=modes+vector[i];
        if (r->width==width && r->height==height) {
            if (i==saved) return saved;
            match=i;
        }
        if (r->width==800 && r->height==600) standard=i;
    }
    if (match<length) return match;
    *missing=1;
    if (standard<length) return standard;
    return first; /* length is an explicit empty result. */
}
#endif
