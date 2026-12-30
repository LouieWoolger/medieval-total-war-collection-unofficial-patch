/* Pure geometry shared by the final blit, mouse messages and clipping.
 * Rectangles are half-open. A spare pixel belongs to the right or bottom. */
#ifndef MTW_MENU_GEOMETRY_H
#define MTW_MENU_GEOMETRY_H
#include <stdint.h>
typedef struct { int width,height; } MenuSize;
typedef struct { int left,top,right,bottom; } MenuBox;
/* Keep all logical pixels reachable, including on odd-sized displays.
 * The last row/column of any spare space belongs on the bottom/right. */
static int fit_scene(MenuSize src,MenuSize dst,MenuBox *r) {
    if (src.width<640 || src.height<480 || dst.width<src.width || dst.height<src.height ||
        dst.width>32767 || dst.height>32767) return 0;
    int w=dst.width,h=dst.height;
    if (w*src.height>h*src.width) w=h*src.width/src.height;
    else h=w*src.height/src.width;
    r->left=(dst.width-w)/2;
    r->top=(dst.height-h)/2;
    r->right=r->left+w;
    r->bottom=r->top+h;
    return 1;
}
static int menu_fit(MenuSize size,MenuBox *r) {
    return fit_scene((MenuSize){800,600},size,r);
}
/* Input in a border still uses the usual centring policy. */
static inline int inside_image(MenuBox box,int x,int y) {
    return x>=box.left && x<box.right && y>=box.top && y<box.bottom;
}
static int screen_axis(int pos,int start,int end,int logical) {
    if (pos<0) return start;
    if (pos>=logical) return end-1;
    return start+((pos*2+1)*(end-start))/(logical*2);
}
static int menu_axis(int pos,int start,int end,int logical) {
    if (pos<=start) return 0;
    if (pos>=end) return logical-1;
    return ((pos-start)*2+1)*logical/((end-start)*2);
}
static int same_size(MenuSize a,MenuSize b) {
    return a.width==b.width && a.height==b.height;
}
/* The original window procedure applies a second scale only on the
 * special adapter selected at 6DCF6E, and only while it is current. */
static int game_rescales(uint32_t special,uint32_t active,float x,float y) {
    return special && special==active && (x!=1.f || y!=1.f);
}
static MenuSize retain_menu(MenuSize last,MenuSize map,MenuSize battle) {
    return same_size(last,battle) ? battle : map;
}
static MenuBox screen_box(MenuBox r,int x,int y) {
    return (MenuBox){r.left+x,r.top+y,r.right+x,r.bottom+y};
}
#endif
