/* A stock step adds per-visit velocity/size but ages in milliseconds.
 * Estimate the duration of one original visit from the last completed
 * frame. Coefficients are a local fit to original replay frame times.
 * Units: ms, pixels, indexed vertices and active producers. Never enlarge a delayed step. */
static int integrated_profile,discrete_profile;
static unsigned submitted_fragments;
/* Estimate the remaining cost in busy views. The stock renderer spends
 * more time issuing small batches, while the integrated adapter also
 * pays for overlapping pixels. The sampled area counts repeated work,
 * not distinct visible pixels. Restrict the fit to measured profiles.
 * Use the result only for movement, never for impacts or pool release. */
static float movement_fraction=1.f,cannon_fraction=1.f;
static int measured_viewport(int width,int height) {
    return (width==2560 && height==1440) ||
           (width==1920 && height==1080) || (width==1280 && height==960);
}
/* Three additional modes measured on the integrated Radeon for
 * artillery only. Keep the movement profiles independent. */
static int cannon_viewport(int width,int height) {
    return measured_viewport(width,height) ||
           (width==1280 && height==1024) || (width==1680 && height==1050) ||
           (width==1920 && height==1200);
}
static float hidden_cost(unsigned hidden) {
    return (integrated_profile?.00014f:.00009f)*(hidden<25000 ? hidden : 25000);
}
static float movement_period(float ref,int width,int height,unsigned vertices,unsigned producers) {
    if (!measured_viewport(width,height) || !vertices || !submitted_calls ||
        producers<=7000 || producers>8000 || submitted_fragments) return ref;
    float weight,adjustment;
    if (integrated_profile && submitted_area>0.f) {
        weight=((float)vertices-20000.f)/8000.f;
        float pixels=(float)width*height;
        float scale=2560.f*1440.f/pixels;
        float fill=(submitted_area*scale-800000.f)/800000.f;
        if (weight<fill) weight=fill;
        /* Estimate the complete original frame cost in ms. Fit the
         * constant, vertex, per-draw and projected pixel work together. */
        float raster=.0000045f*submitted_area;
        float estimate=9.15f+.000390f*vertices+.0053f*(submitted_calls+submitted_plain)+raster;
        /* Preserve the original Radeon screen cost per pixel. The area
         * term already uses the actual projected coordinates. */
        estimate+=.000001031f*(pixels-2560.f*1440.f);
        adjustment=estimate-ref;
        if (adjustment>12.f) adjustment=12.f;
        if (adjustment< -8.f) adjustment=-8.f;
    } else if (discrete_profile) {
        float batches=.008f*submitted_calls;
        /* At reduced resolutions a culled army can still require
         * many draws. Discount only the hidden work above their
         * estimated cost. The overlap ends at 16k visible vertices,
         * below the minimum pool estimate of 24k in this branch. */
        if (width!=2560 && vertices<16000) {
            unsigned hidden=16*(producers-5500)-vertices;
            float excess=hidden_cost(hidden)-batches;
            if (excess<=0.f) return ref;
            float fade=(16000.f-vertices)/16000.f;
            return ref-excess*fade*(.001f*(producers-7000));
        }
        weight=((float)vertices-22000.f)/18000.f;
        adjustment=batches-1.75f-.000027f*vertices;
        /* On the two smaller modes, views across a marching army
         * have few indexed calls but can still be expensive. Allow
         * at most 1 ms of savings, fading to zero at 500 total calls
         * (4 ms at the measured batch cost). */
        if (width!=2560 && adjustment<0.f) {
            float bound=batches+.008f*submitted_plain-4.f;
            if (!submitted_plain || bound>=0.f) return ref;
            if (adjustment<bound) adjustment=bound;
            if (adjustment< -1.f) adjustment=-1.f;
        }
        if (adjustment>2.f) adjustment=2.f;
        if (adjustment< -2.f) adjustment=-2.f;
    } else return ref;
    /* Busy calibration views above 40k vertices have fewer than 1.5
     * non-indexed calls per indexed call. As that ratio rises to two,
     * stop treating fewer indexed calls as evidence of a cheaper frame. */
    if (2*submitted_plain>3*submitted_calls) {
        float mix=2.f*submitted_plain/submitted_calls-3.f;
        if (mix>1.f) mix=1.f;
        if (adjustment<0.f && (integrated_profile || width==2560)) adjustment*=1.f-mix;
        /* Dense Radeon views need more time at 1440p and less at 960p.
         * Keep the measured 1080p period. Taper the screen adjustment
         * out below the heaviest draws. */
        if (integrated_profile && vertices>40000 &&
            ((width==2560 && height==1440) || (width==1280 && height==960))) {
            float span=(float)(vertices-40000)/(65536.f-40000.f);
            float centre=.5f*(2560.f*1440.f+1280.f*960.f);
            if (span>1.f) span=1.f;
            adjustment+=.000001031f*((float)width*height-centre)*mix*span;
            if (adjustment>12.f) adjustment=12.f;
            if (adjustment< -8.f) adjustment=-8.f;
        }
    }
    if (weight<=0.f) return ref;
    if (weight>1.f) weight=1.f;
    return ref+adjustment*weight*(.001f*(producers-7000));
}
static float visit_fraction(unsigned ms,int width,int height,unsigned vertices,unsigned producers) {
    float ref=1000.f/90.f,cannon_adjustment=0.f;
    if (vertices && width>0 && height>0)
        ref=2.426f+0.000001291f*width*height+0.0003878f*vertices;
    /* Extra particle work is not all reflected in the indexed stream. */
    if (vertices && producers<65536) ref+=.00013f*producers;
    /* The original software vertex path costs more per vertex in dense
     * views. Measured from stock visit durations, in milliseconds. */
    if (vertices>9000 && width>0 && height>0)
        ref+=.000052f*(vertices-9000);
    /* Near the 8,000 producer limit the simulation still visits the
     * pool even if culling shrinks the draw list. Only charge the portion
     * missing from the vertex estimate. Bound the contribution when very
     * little geometry is visible or the counter is out of range. */
    unsigned hidden=0;
    if (vertices && width>0 && height>0 && producers>5500 && producers<=8000) {
        unsigned work=16*(producers-5500);
        /* Two 16-pose stock sweeps found a small residual on culled
         * geometry. Large charges here made looking away from a crowd
         * slow down the remaining visible particles. */
        if (work>vertices) {
            hidden=work-vertices;
            ref+=hidden_cost(hidden);
        }
    }
    /* Additional original render time measured on the integrated Radeon
     * in hybrid mode. Avoid feedback from a capped or stalled frame, and
     * do not extrapolate that driver cost to unmeasured AMD adapters. */
    const float hybrid_base=1.65f,hybrid_pixel=.00000026f;
    if (integrated_profile && vertices && width>0 && height>0) {
        float extra=hybrid_base+.000087f*vertices-hybrid_pixel*width*height;
        /* The difference was greater for geometry-heavy submissions
         * with few producers. This term is bounded to the observed gap. */
        const float saturation=16500.f, cost=.000145f;
        float excess=vertices-9.f*producers;
        if (excess>0) extra+=cost*(excess<saturation ? excess : saturation);
        if (extra>0) ref+=extra;
        /* In the rear and elevated firing views the full geometry
         * surcharge overestimates the stock visit for cannon smoke.
         * Taper out that term from 1 to 1.5 times saturation, covering
         * the measured oblique and rear views. The correction
         * is bounded by the original surcharge and disappears when
         * producer work dominates or the viewport is unmeasured. */
        if (excess>saturation && cannon_viewport(width,height)) {
            float over=2.f*(excess-saturation);
            cannon_adjustment=cost*(over<saturation ? over : saturation);
        }
    }
    /* The measured GeForce needs less time than the linear estimate
     * at intermediate loads. Interpolate between the sparse and dense
     * controls. Above the pool threshold, count a quad per extra producer
     * towards the dense end. Do not subtract more than 0.96 ms. */
    if (discrete_profile && width>0 && height>0 && vertices>14000 &&
        vertices<34000 && producers>1000 && producers<=8000) {
        unsigned limit=34000;
        if (producers>5500) limit-=4*(producers-5500);
        /* With a nearly fixed draw list the original slows as the pool
         * fills. Delay the discount by up to 2,000 vertices (0.32 ms)
         * until the hidden work is charged. Keep debris timing intact. */
        unsigned low=!submitted_fragments && hidden<4000 ? 16000-hidden/2 : 14000;
        if (vertices>low && vertices<limit) {
            unsigned weight=(producers-1000)*3;
            if (weight>12000) weight=12000;
            if (weight>2*(vertices-low)) weight=2*(vertices-low);
            if (weight>2*(limit-vertices)) weight=2*(limit-vertices);
            ref-=.00008f*weight;
        }
    }
    /* At capacity the hidden work in the stock update overlaps the
     * visible draw cost. On the measured GPUs the difference peaks
     * around 18,000 vertices and vanishes by half the peak pool work.
     * Taper on both sides and by occupancy. The largest adjustments
     * are 0.52 ms on GeForce and 1.56 ms on the integrated Radeon. */
    if ((discrete_profile || integrated_profile) && width>0 && height>0 &&
        producers>7000 && producers<=8000 && !submitted_fragments &&
        vertices>16000 && vertices<20000) {
        unsigned overlap=4*(producers-7000);
        if (overlap>2*(vertices-16000)) overlap=2*(vertices-16000);
        if (overlap>2*(20000-vertices)) overlap=2*(20000-vertices);
        ref-=(integrated_profile ? .00039f : .00013f)*overlap;
    }
    /* Non-indexed debris is absent from the vertex count above. The
     * extra stock processing is transient even if the smoke persists.
     * Count every draw, including held and non-emitting fragments. */
    ref+=.0013f*submitted_fragments;
    /* In the original artillery views, the vertex and producer
     * estimates together overstate the visit time as the volley ages.
     * Bound the correction to 1.6 ms around 32k vertices and
     * 2k producers. Fade back to the existing estimate for sparse,
     * offscreen and crowded views. Only cannon smoke uses this step. */
    if (vertices>16000 && vertices<48000 && producers<4000 &&
        ((integrated_profile && cannon_viewport(width,height)) ||
         (discrete_profile && measured_viewport(width,height)))) {
        unsigned overlap=vertices<32000 ? vertices-16000 : 48000-vertices;
        unsigned work=8*(producers<2000 ? producers : 4000-producers);
        cannon_adjustment+=.0001f*(work<overlap ? work : overlap);
    }
    if (integrated_profile || discrete_profile) {
        float cannon=ref-cannon_adjustment;
        /* In the measured 1280 x 960 Radeon mode the fixed part
         * of the hybrid cost overstates stock artillery visit time.
         * Discount only that part, tapering off for sparse views and
         * crowded pools. Movement and impact timing are separate. */
        if (integrated_profile && width==1280 && height==960 &&
            vertices && cannon>12.f && producers<4000) {
            float weight=cannon<16.f ? (cannon-12.f)*.25f : 1.f;
            if (producers>2000) weight*=(4000-producers)*.0005f;
            cannon-=(hybrid_base-hybrid_pixel*width*height)*weight;
        }
        cannon_fraction=ms>=cannon ? 1.f : ms/cannon;
    }
    float movement=movement_period(ref,width,height,vertices,producers);
    movement_fraction=ms>=movement ? 1.f : ms/movement;
    return ms>=ref ? 1.f : ms/ref;
}

/* Type 8 can outlive the brief load of non-indexed impact draws.
 * Original light impacts keep expanding slightly faster at intermediate
 * occupancy. Limit the change to 2.5% of a visit and taper at low pixel
 * counts. No change to birth, fade, lifetimes or movement. */
static float impact_step(float fraction,int width,int height,unsigned vertices,unsigned producers) {
    if (!discrete_profile || !vertices || width<=0 || height<=0 || fraction>=1.f ||
        producers<=2800 || producers>=4800) return fraction;
    unsigned load=producers<3800 ? producers-2800 : 4800-producers;
    float area=.000001f*width*height-1.f;
    if (area<=0) return fraction;
    if (area>1) area=1;
    if (load>650) load=650;
    float step=fraction*(1.f+(.025f/650.f)*load*area);
    return step<1.f ? step : 1.f;
}

/* A fractional update of a large world coordinate can be smaller than
 * one float ULP. Keep the discarded displacement, not a particle pointer
 * that might later be dereferenced. Recycled slots start with a full step. */
typedef struct {
    uintptr_t address;
    DWORD birth,frame;
    union {
        float residual[3];
        struct { float phase,x,z; } plume;
        struct { float phase; int started; } fragment;
    };
} Motion;
static Motion motions[32768];
/* Collision chains can contain holes. Track the furthest insertion,
 * so a reused table never needs to scan 128 entries just to prove
 * absence when no address was ever placed that far away. */
static unsigned motion_peak;
static Motion *motion_for(uintptr_t p,DWORD birth,DWORD frame,int *fresh) {
    unsigned hash=(p*2654435761u)>>17;
    Motion *free_slot=NULL;
    /* Triangular probing also escapes long contiguous clusters. */
    for (unsigned i=0;i<128;hash+=++i) {
        Motion *m=motions+(hash&32767);
        if (m->address==p) {
            /* A tagged address has only one live birth. */
            if (m->birth!=birth || frame-m->frame>1) {
                free_slot=m;
                break;
            }
            *fresh=0;
            m->frame=frame;
            return m;
        }
        if (!free_slot) {
            if (m->address && frame-m->frame<=1) continue;
            free_slot=m;
            if (i>motion_peak) motion_peak=i;
        }
        if (!m->address || i>=motion_peak) break;
    }
    *fresh=free_slot!=NULL;
    if (free_slot) *free_slot=(Motion){p,birth,frame,{{0,0,0}}};
    return free_slot;
}
static float displaced(float origin,float delta,float *carry) {
    float step=delta+*carry;
    volatile float placed=origin+step;
    *carry=step-(placed-origin);
    return placed;
}
