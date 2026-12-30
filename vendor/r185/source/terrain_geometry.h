/* Transformed vertices submitted by the battle renderer. A hit is valid
 * only at the current pixel of this draw list. Both list paths use XYZRHW
 * and local WORD indices. No asynchronous access to vertex buffers. */
typedef struct {
    float x,y,z,rhw;
    DWORD colour,specular;
    float u,v;
} TerrainVertex;

typedef struct {
    IDirect3DDevice9 *device;
    DWORD frame;
    int x,y;
    float depth;
    int seen,uncertain;
    DWORD sky;
    int partial;
    int zero_sky,near_depth;
    unsigned sky_sides;
} Ground;
static Ground ground;
static int geometry_ready;
static int clip_extreme_triangles;
static unsigned submitted_vertices;

/* Estimate raster work with a bounded sample of the game's own indexed
 * triangle lists. The coordinates are already transformed. No GPU calls. */
static unsigned submitted_calls;
static unsigned submitted_plain;
static int sample_footprint;
static float submitted_area;
static void footprint(const WORD *indices,const TerrainVertex *v,UINT count,UINT n) {
    for (UINT i=0;i<count;i+=32) {
        unsigned a=indices[3*i],b=indices[3*i+1],c=indices[3*i+2];
        if (a>=n || b>=n || c>=n) continue;
        float xy=(v[b].x-v[a].x)*(v[c].y-v[a].y)-(v[b].y-v[a].y)*(v[c].x-v[a].x);
        float area=xy<0 ? -.5f*xy : .5f*xy;
        if (area>0.f) submitted_area+=area>65535.f ? 65535.f : area;
    }
}

/* An edge tie still has a geometric candidate. Missing triangle data or
 * state can hide a nearer surface, so only a raster read can resolve it. */
static void incomplete_ground(void) {
    ground.partial=1;
    ground.uncertain=1;
}

/* Bounds rejection is much more common than division. Interpolate z in
 * screen space, at the D3D9 pixel centre. */
static float intersect(const TerrainVertex *a,const TerrainVertex *b,
                       const TerrainVertex *c,float x,float y,float *area,int *edge) {
    /* A zero-depth sky hit can skip the raster read only when no
     * nearer geometry can cover the pixel. Keep a one-pixel margin
     * for hardware subpixel rounding, in either submission order. */
    if ((y+1<a->y && y+1<b->y && y+1<c->y) || (y-1>a->y && y-1>b->y && y-1>c->y) ||
        (x+1<a->x && x+1<b->x && x+1<c->x) || (x-1>a->x && x-1>b->x && x-1>c->x)) return 0;
    if (a->z!=0 || b->z!=0 || c->z!=0) ground.near_depth=1;
    if ((x<a->x && x<b->x && x<c->x) || (x>a->x && x>b->x && x>c->x) ||
        (y<a->y && y<b->y && y<c->y) || (y>a->y && y>b->y && y>c->y)) return 0;
    float dx=b->x-a->x, dy=b->y-a->y, ex=c->x-a->x, ey=c->y-a->y;
    float det=dx*ey-dy*ex;
    if (!det) return 0;
    float s=((x-a->x)*ey-(y-a->y)*ex)/det;
    float t=((y-a->y)*dx-(x-a->x)*dy)/det;
    if (!(s>=0 && t>=0 && s+t<=1)) return 0;
    /* Exactly shared edges need the device's raster coverage rule. */
    *edge=(s==0 || t==0 || s+t==1);
    *area=det;
    return a->z+(b->z-a->z)*s+(c->z-a->z)*t;
}
/* The background can be split horizontally through the pointer. Prove
 * coverage on both sides of the same pixel before ignoring the tie.
 * Exclude endpoints, slivers and diagonals. */
static unsigned sky_side(const TerrainVertex *a,const TerrainVertex *b,
                         const TerrainVertex *c,int x,int y) {
    if (a->y!=y) { const TerrainVertex *tmp=a; a=c; c=tmp; }
    else if (b->y!=y) { const TerrainVertex *tmp=b; b=c; c=tmp; }
    if (a->y!=y || b->y!=y) return 0;
    float left=a->x<b->x ? a->x : b->x, right=a->x>b->x ? a->x : b->x;
    if (!(left<x-1.f && right>x+1.f && c->x>=left && c->x<=right)) return 0;
    return c->y<y-1.f ? 1u : c->y>y+1.f ? 2u : 0u;
}
static void coverage(IDirect3DDevice9 *dev,D3DPRIMITIVETYPE type,UINT count,
        const WORD *index,const TerrainVertex *v,UINT stride,UINT first,UINT n) {
    int x=GAME(int,0x8d686c),y=GAME(int,0x8d6868);
    DWORD frame=GAME(DWORD,0xb42768);
    if (!geometry_ready || dev!=DEVICE) return;
    int same_frame=ground.seen && ground.frame==frame && ground.device==dev;
    /* A mid-draw cursor change leaves a partial list for the new pixel.
     * Ask the depth buffer to confirm when available. */
    if (!same_frame || ground.x!=x || ground.y!=y)
        ground=(Ground){dev,frame,x,y,0,1,same_frame,0,same_frame,0,0,0};
    if (type<D3DPT_TRIANGLELIST || type>D3DPT_TRIANGLEFAN) return;
    if (stride!=sizeof(*v) || !v || count>65535) {
        incomplete_ground();
        return;
    }
    /* All hits in this submission share one raster state. Fetch it only
     * after a hit, and never carry it to the next draw. */
    DWORD enabled=0,write=0,cmp=0,cull=0,alpha=0,scissor=0;
    int queried=0;
    for (UINT i=0;i<count;i++) {
        UINT b=type==D3DPT_TRIANGLELIST?3*i+1:i+1;
        UINT a=type==D3DPT_TRIANGLEFAN?0:b-1, c=b+1;
        if (index) {
            a=index[a]; b=index[b]; c=index[c];
            if (a-first>=n || b-first>=n || c-first>=n) {incomplete_ground();continue;}
        }
        int edge=0;
        float area=0,z=intersect(v+a,v+b,v+c,(float)x,(float)y,&area,&edge);
        /* The background quad at 200000 units can have zero depth.
         * A miss also returns zero but leaves area unset. Never turn
         * sky into a world-space destination. */
        if (area && !index && z>=0 && z<=1 && v[a].rhw==1.f/200000.f &&
            v[b].rhw==v[a].rhw && v[c].rhw==v[a].rhw &&
            v[a].z==v[b].z && v[b].z==v[c].z) {
            if (edge) {
                unsigned side=z==0 ? sky_side(v+a,v+b,v+c,x,y) : 0;
                if (side) ground.sky_sides|=side;
                else ground.uncertain=1;
            }
            if (z==0) ground.zero_sky=1;
            else ground.sky=(DWORD)(z*65535.f+0.5f);
            continue;
        }
        if (edge) ground.uncertain=1;
        if (!(z>0 && z<=1)) continue;
        if (!queried) {
            queried=1;
            if (FAILED(D(GetRenderState,D3DRS_ZENABLE,&enabled)) ||
                FAILED(D(GetRenderState,D3DRS_ZWRITEENABLE,&write)) ||
                FAILED(D(GetRenderState,D3DRS_ZFUNC,&cmp)) ||
                FAILED(D(GetRenderState,D3DRS_CULLMODE,&cull)) ||
                FAILED(D(GetRenderState,D3DRS_ALPHATESTENABLE,&alpha)) ||
                FAILED(D(GetRenderState,D3DRS_SCISSORTESTENABLE,&scissor))) {
                incomplete_ground();
                queried=0;
                continue;
            }
        }
        if (!enabled || !write) continue;
        if (type==D3DPT_TRIANGLESTRIP && (i&1)) area=-area;
        if ((cull==D3DCULL_CW && area>0) || (cull==D3DCULL_CCW && area<0)) continue;
        if (alpha || scissor || (cmp!=D3DCMP_GREATEREQUAL && cmp!=D3DCMP_GREATER &&
            cmp!=D3DCMP_ALWAYS)) {ground.uncertain=1;continue;}
        if (z>ground.depth || cmp==D3DCMP_ALWAYS) ground.depth=z;
    }
}

/* On VBox WDDM the indexed UP path can produce triangles to the
 * origin. Keep the original winding, attributes, primitive count and
 * coverage input. Expand just the WORD streams used by this game. */
static int expand_indexed;
static inline __attribute__((always_inline)) HRESULT expanded_draw(IDirect3DDevice9 *dev,D3DPRIMITIVETYPE type,UINT count,
        const WORD *index,const TerrainVertex *v,UINT stride,UINT n) {
    static TerrainVertex small[1024]; /* single game render thread, like ground */
    if (!v || !index || !n || stride!=sizeof(*v) || type<D3DPT_TRIANGLELIST ||
        type>D3DPT_TRIANGLEFAN || !count || count>65535) return E_FAIL;
    UINT total=type==D3DPT_TRIANGLELIST?count*3:count+2;
    TerrainVertex *data=total<=1024?small:HeapAlloc(GetProcessHeap(),0,total*sizeof(*v));
    if (!data) return E_OUTOFMEMORY;
    HRESULT hr=E_FAIL;
    for (UINT i=0;i<total;i++) {
        if (index[i]>=n) goto done;
        data[i]=v[index[i]];
    }
    /* DrawIndexedPrimitiveUP clears both bindings. DrawPrimitiveUP only
     * clears stream zero. Unbind indices before drawing to allow retry. */
    hr=D(SetIndices,NULL);
    if (SUCCEEDED(hr)) hr=D(DrawPrimitiveUP,type,count,data,stride);
done:
    if (data!=small) HeapFree(GetProcessHeap(),0,data);
    return hr;
}
static inline __attribute__((always_inline)) HRESULT WINAPI ground_indexed(IDirect3DDevice9 *dev,D3DPRIMITIVETYPE type,
        UINT first,UINT n,UINT count,const void *indices,D3DFORMAT format,
        const void *vertices,UINT stride) {
    HRESULT hr=E_FAIL;
    if (expand_indexed && dev==DEVICE && !first && format==D3DFMT_INDEX16)
        hr=expanded_draw(dev,type,count,indices,vertices,stride,n);
    if (FAILED(hr)) hr=D(DrawIndexedPrimitiveUP,type,first,n,count,indices,format,vertices,stride);
    if (SUCCEEDED(hr) && n<=0x100000 && submitted_vertices<0x100000) submitted_vertices+=n;
    if (SUCCEEDED(hr)) {
        /* Let coverage record the current frame and pixel even when the
         * submitted index buffer cannot be decoded by this path. */
        coverage(dev,type,count,indices,format==D3DFMT_INDEX16 && indices ? vertices : NULL,
                 stride,first,n);
    } else ground.uncertain=1;
    return hr;
}
/* The transformed sky contains individual triangles millions of pixels
 * across. On the tested Radeon the hardware path stretches a texture
 * across the horizon. Use D3D9's original software clipping for these
 * submissions only. SetSoftwareVertexProcessing is outside state blocks. */
static inline __attribute__((always_inline)) int extreme_triangle(D3DPRIMITIVETYPE type,UINT count,const TerrainVertex *v,UINT stride) {
    if (type!=D3DPT_TRIANGLELIST || count!=1 || !v || stride!=sizeof(*v)) return 0;
    for (unsigned i=0;i<3;i++) {
        if (v[i].x<-16384.f || v[i].x>16384.f || v[i].y<-16384.f || v[i].y>16384.f)
            return 1;
    }
    return 0;
}
/* The sky is drawn first with Z = 0 and D3DCMP_ALWAYS. Its projected
 * horizon triangles can span several million pixels. Driver clipping
 * can separate their shared edges, retaining last frame's depth in
 * the gap. Clip the distant vertices before submission. Use the same
 * endpoint order on both sides of each edge and interpolate uv/w. */
typedef struct { double x,y,q,uq,vq; } SkyPoint;
static unsigned sky_plane(const SkyPoint *in,unsigned n,SkyPoint *out,
                          unsigned vertical,double edge,int upper) {
    if (!n) return 0;
    unsigned used=0;
    SkyPoint a=in[n-1];
    double da=(vertical ? a.y : a.x)-edge;
    for (unsigned i=0;i<n;i++) {
        SkyPoint b=in[i];
        double db=(vertical ? b.y : b.x)-edge;
        if ((da<0 && db>0) || (da>0 && db<0)) {
            SkyPoint l=da<0 ? a : b,h=da<0 ? b : a;
            double t=(da<0 ? da : db)/(da<0 ? da-db : db-da);
            out[used++]=(SkyPoint){
                vertical ? l.x+t*(h.x-l.x) : edge, vertical ? edge : l.y+t*(h.y-l.y),
                l.q+t*(h.q-l.q), l.uq+t*(h.uq-l.uq), l.vq+t*(h.vq-l.vq)};
        }
        if (upper ? db<=0 : db>=0) out[used++]=b;
        da=db; a=b;
    }
    return used;
}
static int clip_sky(const TerrainVertex *v,TerrainVertex *out,int w,int h) {
    SkyPoint a[7],b[7];
    if (w<=0 || h<=0) return -1;
    for (int i=0;i<3;i++) {
        if (v[i].z!=0 || !(v[i].rhw>0) ||
            v[i].colour!=v[0].colour || v[i].specular!=v[0].specular) return -1;
        double q=v[i].rhw;
        a[i]=(SkyPoint){v[i].x,v[i].y,q,q*v[i].u,q*v[i].v};
    }
    unsigned n=sky_plane(a,3,b,0,-1,0);
    n=sky_plane(b,n,a,0,w,1);
    n=sky_plane(a,n,b,1,-1,0);
    n=sky_plane(b,n,a,1,h,1);
    for (unsigned i=0;i<n;i++) {
        double q=a[i].q;
        if (!(q>0)) return -1;
        out[i]=(TerrainVertex){(float)a[i].x,(float)a[i].y,0,(float)q,
                   v[0].colour,v[0].specular,(float)(a[i].uq/q),(float)(a[i].vq/q)};
    }
    return (int)n;
}

static inline __attribute__((always_inline)) HRESULT WINAPI ground_plain(IDirect3DDevice9 *dev,D3DPRIMITIVETYPE type,
        UINT count,const void *vertices,UINT stride) {
    int extreme=dev==DEVICE && extreme_triangle(type,count,vertices,stride);
    TerrainVertex sky[7];
    if (extreme && ((const TerrainVertex *)vertices)->z==0) {
        int n=clip_sky(vertices,sky,GAME(int,0xf440c8),GAME(int,0xf440cc));
        if (n>=0) {
            if (n<3) return D3D_OK;
            vertices=sky;
            type=D3DPT_TRIANGLEFAN;
            count=(UINT)n-2;
            extreme=0;
        }
    }
    int switched=clip_extreme_triangles && extreme &&
        !IDirect3DDevice9_GetSoftwareVertexProcessing(dev) &&
        SUCCEEDED(D(SetSoftwareVertexProcessing,TRUE));
    HRESULT hr=D(DrawPrimitiveUP,type,count,vertices,stride);
    if (switched && FAILED(D(SetSoftwareVertexProcessing,FALSE)))
        IDirect3DDevice9_SetSoftwareVertexProcessing(dev,FALSE);
    if (SUCCEEDED(hr)) coverage(dev,type,count,NULL,vertices,stride,0,0);
    else ground.uncertain=1;
    return hr;
}
/* Only the two calibrated adapters install these callbacks. Inline the
 * normal draw so other devices incur no measurement branch or counter. */
static HRESULT WINAPI measured_indexed(IDirect3DDevice9 *dev,D3DPRIMITIVETYPE type,
        UINT first,UINT n,UINT count,const void *indices,D3DFORMAT format,
        const void *vertices,UINT stride) {
    HRESULT hr=ground_indexed(dev,type,first,n,count,indices,format,vertices,stride);
    if (SUCCEEDED(hr) && n<=0x100000) {
        if (submitted_calls<65536) submitted_calls++;
        if (sample_footprint && type==D3DPT_TRIANGLELIST && format==D3DFMT_INDEX16 &&
            !first && indices && vertices && n>=12 && n<=65536 && count<=65535 &&
            stride==sizeof(TerrainVertex))
            footprint(indices,vertices,count,n);
    }
    return hr;
}
static HRESULT WINAPI measured_plain(IDirect3DDevice9 *dev,D3DPRIMITIVETYPE type,
        UINT count,const void *vertices,UINT stride) {
    HRESULT hr=ground_plain(dev,type,count,vertices,stride);
    if (SUCCEEDED(hr) && stride==sizeof(TerrainVertex) && submitted_plain<65536)
        submitted_plain++;
    return hr;
}
static float current_ground(IDirect3DDevice9 *dev,int x,int y) {
    Ground p=ground;
    ground.seen=0;
    ground.sky=0;
    ground.zero_sky=0;
    if (!geometry_ready || !p.seen || p.device!=dev || p.x!=x || p.y!=y ||
        p.frame!=GAME(DWORD,0xb42768)) return 0;
    ground.sky=p.sky;
    ground.zero_sky=p.zero_sky && !p.near_depth && !p.partial;
    if (p.sky_sides && (p.sky_sides!=3 || !ground.zero_sky))
        ground.uncertain=1;
    /* Shared edges can still yield a useful geometric hit. A truncated
     * list cannot exclude a nearer surface, so require a raster sample. */
    if (p.partial || !(p.depth>0 && p.depth<1)) return 0;
    return p.depth;
}
