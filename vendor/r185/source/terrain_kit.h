/* Per-battle unit visuals. Both item loaders create and own independent
 * tracks. Redirect only the names used to open missing stock tracks.
 * No table pointer is shared and no paths or soldier data are saved. */
#ifndef MTW_TERRAIN_KIT_H
#define MTW_TERRAIN_KIT_H
#include "stock_equipment.h"

typedef BYTE (__cdecl *KitRead)(int,const char *,void *,BYTE *);
typedef char *(__cdecl *KitNumber)(int,char *);
typedef struct {
    union { float uv[4]; int pixels[4]; } rect;
    int x,y,w,h;
} KitCell;
typedef char kit_cell_size[(sizeof(KitCell)==32)?1:-1];
extern int mtw_kit_match(const wchar_t *path,const char *sha);
static unsigned kit_valid;
static DWORD kit_javelin_thread;

static int kit_lower(int c) {
    return (c>='A' && c<='Z') ? c+'a'-'A' : c;
}
static int kit_eq(const char *s,const char *t) {
    if (!s || !t) return 0;
    while (*s && kit_lower(*s)==kit_lower(*t)) { s++; t++; }
    return !*s && !*t;
}
/* All caller-provided components are short ASCII game identifiers. */
static int kit_missing(const char *name,int slot,int shield,const char *suffix) {
    char path[96]="Textures\\Men\\Items\\Weapon1\\";
    if (!name || strlen(name)>42 || slot<0 || slot>7 || strlen(suffix)>22) return 0;
    if (shield) memcpy(path+sizeof("Textures\\Men\\Items\\")-1,"Shield",6);
    size_t n=strlen(path);
    path[n-2]+=(char)slot;
    memcpy(path+n,name,strlen(name));
    memcpy(path+n+strlen(name),suffix,strlen(suffix)+1);
    WIN32_FIND_DATAA entry;
    HANDLE h=FindFirstFileA(path,&entry);
    if (h!=INVALID_HANDLE_VALUE) { FindClose(h); return 0; }
    DWORD e=GetLastError();
    return e==ERROR_FILE_NOT_FOUND || e==ERROR_PATH_NOT_FOUND;
}
static unsigned kit_sources(void) {
    unsigned mask=MTW_KIT_PAVISE|MTW_KIT_JINETES|MTW_KIT_CREW|
                  MTW_KIT_CROSSBOW|MTW_KIT_JAVELIN|MTW_KIT_JAVELIN_SHIELD|
                  MTW_KIT_CHARGE|MTW_KIT_RELOAD|MTW_KIT_KNEEL|MTW_KIT_GUN;
    for (size_t i=0;i<sizeof mtw_kit_files/sizeof *mtw_kit_files;i++) {
        const MtwKitFile *p=&mtw_kit_files[i];
        if ((mask&p->mask) && !mtw_kit_match(p->path,p->sha256)) mask&=~p->mask;
    }
    return mask;
}
static KitCell kit_cell(const BYTE r[6],int pixels) {
    /* The engine stores (bottom,top,right,left) and omits a texel at
     * either edge. Reversed horizontal bounds mark rotated cells. */
    KitCell c;
    int rect[4]={r[5],r[3],r[4],r[2]};
    for (unsigned i=0;i<4;i++) {
        if (pixels) c.rect.pixels[i]=rect[i];
        else c.rect.uv[i]=rect[i]*(1.f/256.f);
    }
    c.x=r[0]; c.y=r[1];
    int dx=r[4]-r[2],dy=r[5]-r[3];
    c.w=(dx>0?dx:dy)-1;
    c.h=(dx>0?dy:-dx)-1;
    return c;
}
static int kit_is(const KitCell *c,const BYTE expected[6],int pixels) {
    KitCell ref=kit_cell(expected,pixels);
    return !memcmp(c,&ref,sizeof ref);
}
static void kit_pavise(KitCell *death,int pixels) {
    /* The fourth numeric read at the end of die consumes no input
     * and leaves the third view in place. Both MSHELM base crossbow
     * pages give the same fourth view. Keep custom pages intact. */
    static const BYTE third[]={24,41,105,1,54,46},fourth[]={21,42,193,156,243,206};
    if (kit_is(death+2,third,pixels) && !memcmp(death+2,death+3,sizeof *death))
        death[3]=kit_cell(fourth,pixels);
}
static void kit_crew(KitCell *fight,int pixels) {
    /* The twelve engine crews use the common sword track with the
     * two-handed spear pose. Match it to ArtilleryCrew's sword pose. */
    static const BYTE spear[4][6]={{14,44,219,1,169,31},{13,43,25,89,55,140},
                                   {15,42,212,131,164,172},{19,41,49,142,1,182}};
    static const BYTE sword[4][6]={{17,42,25,39,56,87},{14,42,151,189,105,218},
                                   {13,43,221,106,253,154},{9,43,142,53,167,101}};
    for (int i=0;i<4;i++) if (!kit_is(fight+i,spear[i],pixels)) return;
    for (int i=0;i<4;i++) fight[i]=kit_cell(sword[i],pixels);
}
static const char *kit_donor(const char *unit,const char *body,int slot,int shield,unsigned mask) {
    int irish=kit_eq(unit,"Bonnachts") || kit_eq(unit,"IrishDartmen");
    if (shield) {
        if (slot==1 && (mask&MTW_KIT_JINETES) && kit_eq(body,"LArmWCav") && kit_eq(unit,"SpanishJinetes"))
            return "SpanishJinettes";
        if (!slot && (mask&MTW_KIT_CROSSBOW) && kit_eq(body,"MSHelm") && kit_eq(unit,"PictishCrossbows"))
            return "Crossbows";
        if (slot==1 && (mask&MTW_KIT_JAVELIN_SHIELD) && kit_eq(body,"NewPeasant") && irish)
            return "SlavJavelinmen";
    } else if (slot==1 && (mask&MTW_KIT_JAVELIN) && kit_eq(body,"NewPeasant") &&
              (irish || kit_eq(unit,"SlavJavelinmen") || kit_eq(unit,"SpanishJavelinmen")))
        return "Kern";
    return NULL;
}
static char *__cdecl kit_number(int number,char *out) {
    /* Only the directory uses Kern's slot 5. Length, width, atlas
     * and the destination of every allocated frame stay in slot 2. */
    if (number==2 && kit_javelin_thread && kit_javelin_thread==GetCurrentThreadId()) number=5;
    return ((KitNumber)0x408d80)(number,out);
}
static int kit_stock_crew(const char *name) {
    static const char *const crews[]={
        "BallistaCrew",
        "MangonelCrew",
        "CatapultCrew",
        "TrebuchetCrew",
        "BombardCrew",
        "MortarCrew",
        "DemiculverinCrew",
        "CulverinCrew",
        "DemicannonCrew",
        "SerpentineCrew",
        "SiegecannonCrew",
        "OrganCrew"
    };
    static const wchar_t *const rel[]={L"ActionsPage\\",L"Peasant\\",L"Items\\Weapon4\\"};
    static const wchar_t *const tail[]={L".txt",L"_W.txt",L"\\fight.txt"};
    static const char *const hashes[]={
        "016D1FD051BC5EC71B4F9A51CC7A6C1FF242F1DC933E7D6DF8796C71F964DD9D",
        "4B227777D4DD1FC61C6F884F48641D02B4D121D3FD328CB08B5531FCACDABF8A",
        "7398DBBE492CEF22214AEDD12CCF86D24B9AA9277FE52458528CE8E9B31DCE10",
        "4E07408562BEDB8B60CE05C1DECFE3AD16B72230967DE01F640B7E4729B49FCE"
    };
    for (unsigned i=0;i<sizeof crews/sizeof *crews;i++) {
        if (!kit_eq(name,crews[i])) continue;
        for (int j=0;j<3;j++) {
            wchar_t wide[128]=L"Textures\\Men\\";
            wcscat(wide,rel[j]);
            size_t n=wcslen(wide);
            for (const char *p=crews[i];*p;p++) wide[n++]=*p;
            wide[n]=0;
            wcscat(wide,tail[j]);
            if (!mtw_kit_match(wide,hashes[j==1 && kit_eq(name,"SerpentineCrew")?3:j])) return 0;
        }
        return 1;
    }
    return 0;
}
/* Some otherwise complete numbered folders omit the equipment for a
 * second action with exactly the same four body cells. The stock reader
 * appends the action to its local path, checks it, then opens it. Only
 * change the leaf (never longer) on a genuine miss. This also preserves
 * an overriding file supplied by a mod and the loader's ownership. */
static const char *kit_equivalent(const char *path,unsigned valid) {
    static const struct { unsigned mask; const char *path,*leaf; } aliases[]={
        {MTW_KIT_CHARGE,"Shield4\\PictishCavalry\\Charge.Txt","Run.Txt"},
        {MTW_KIT_CHARGE,"Shield1\\Turcopole\\Charge.Txt","Run.Txt"},
        {MTW_KIT_RELOAD,"Shield3\\SipahiofthePorte\\Reload.Txt","Stand.Txt"},
        {MTW_KIT_RELOAD,"Shield1\\TurcomanHorse\\Reload.Txt","Stand.Txt"},
        {MTW_KIT_GUN,"Weapon1\\HandGun\\Charge.Txt","Run.Txt"},
        {MTW_KIT_KNEEL,"Shield5\\PaviseArbalester\\KnShoot.Txt","SShoot.Txt"},
        {MTW_KIT_KNEEL,"Shield5\\PaviseCrossbows\\KnShoot.Txt","SShoot.Txt"}
    };
    static const char root[]="Textures\\Men\\Items\\";
    if (strncmp(path,root,sizeof root-1)) return NULL;
    if (!(valid&MTW_KIT_PAVISE)) valid&=~MTW_KIT_KNEEL;
    for (size_t i=0;i<sizeof aliases/sizeof *aliases;i++)
        if ((valid&aliases[i].mask) && kit_eq(path+sizeof root-1,aliases[i].path))
            return aliases[i].leaf;
    return NULL;
}
static BYTE __cdecl kit_exists(char *path,int mode) {
    typedef BYTE (__cdecl *Exists)(char *,int);
    Exists exists=(Exists)0x408fc0;
    if (exists(path,mode)) return 1;
    const char *leaf=kit_equivalent(path,kit_valid);
    if (!leaf) return 0;
    char *tail=path+strlen(path);
    while (tail>path && tail[-1]!='\\') tail--;
    if (strlen(leaf)>strlen(tail)) return 0;
    memcpy(tail,leaf,strlen(leaf)+1);
    return exists(path,mode);
}

static BYTE kit_load(int slot,const char *prefix,void *tracks,BYTE *troop,int shield) {
    KitRead load=shield ? (KitRead)0x40ded0 : (KitRead)0x40e280;
    DWORD kind=(*(DWORD *)(troop+0x74)),model=(*(DWORD *)(troop+0x288));
    if (model>=50 || kind>=256 || !GAME(int,0x8d7bd0+model*4))
        return load(slot,prefix,tracks,troop);
    const char *name=(*(const char * *)(troop+0x78));
    const char *body=GAME(const char *,0x8d7c98+model*8);
    KitCell **pages=GAME(KitCell **,0x8dcd14);
    KitCell *page=pages?pages[kind]:NULL;
    const char *donor=kit_donor(name,body,slot,shield,kit_valid);
    if (donor && kit_missing(name,slot,shield,"")) {
        /* The item reader only reads kind, name and model. Work on
         * a private descriptor so all other lookups see the real ID. */
        BYTE copy[0x28c];
        memcpy(copy,troop,sizeof copy);
        (*(const char * *)(copy+0x78))=donor;
        if (!shield) kit_javelin_thread=GetCurrentThreadId();
        BYTE result=load(slot,prefix,tracks,copy);
        if (!shield) kit_javelin_thread=0;
        return result;
    }
    if (!shield && page) {
        int pixels=GAME(int,0x8d671c)!=0;
        if (slot==3 && (kit_valid&MTW_KIT_PAVISE) && kit_eq(body,"MSHelm") &&
            (kit_eq(name,"PaviseArbalester") || kit_eq(name,"PaviseCrossbows")))
            kit_pavise(page+4*4,pixels);
        if ((kit_valid&MTW_KIT_CREW) && kit_eq(body,"Peasant") && kit_stock_crew(name)) {
            if (slot==2 && kit_eq(name,"SerpentineCrew") &&
                (*(DWORD *)(troop+0x290))==4 && kit_missing(name,slot,0,"")) {
                BYTE result=load(3,prefix,tracks,troop);
                if (result) {
                    (*(DWORD *)(troop+0x290))=8;
                    kit_crew(page+3*4,pixels);
                }
                return result;
            }
            if (slot==3 && (*(DWORD *)(troop+0x290))==8) kit_crew(page+3*4,pixels);
        }
    }
    return load(slot,prefix,tracks,troop);
}
static BYTE __cdecl kit_weapon(int slot,const char *prefix,void *tracks,BYTE *troop) {
    return kit_load(slot,prefix,tracks,troop,0);
}
static BYTE __cdecl kit_shield(int slot,const char *prefix,void *tracks,BYTE *troop) {
    return kit_load(slot,prefix,tracks,troop,1);
}
static void install_kit(void) {
    kit_valid=kit_sources();
    if (!kit_valid) return;
    if ((kit_valid&MTW_KIT_JAVELIN) && !redirect(0x40e2d8,0x408d80,(uintptr_t)kit_number))
        kit_valid&=~MTW_KIT_JAVELIN;
    redirect(0x40e016,0x408fc0,(uintptr_t)kit_exists);
    redirect(0x40e3d0,0x408fc0,(uintptr_t)kit_exists);
    redirect(0x40fac9,0x40e280,(uintptr_t)kit_weapon);
    redirect(0x40fb50,0x40ded0,(uintptr_t)kit_shield);
}
#endif
