/* Test the actual final blit/cursor transforms on both axes. */
#include <assert.h>
#include <stdio.h>
#include "menu_geometry.h"

int main(void) {
    const MenuSize source[]={{640,480},{800,600},{1024,768},{1280,720},
        {1280,1024},{1360,768},{1680,1050},{1920,1080},{2560,1440},{3440,1440},{3840,2160}};
    const MenuSize output[]={{640,480},{800,600},{1024,768},{1366,768},{1536,864},
        {1280,1024},{1920,1080},{1920,1200},{2560,1440},{3440,1440},{3840,2160},
        {5120,1440},{7680,4320},{1919,1079},{1080,1920},{0,0}};
    unsigned pairs=0,points=0;
    for (unsigned i=0;i<sizeof source/sizeof *source;i++) {
        for (unsigned j=0;j<sizeof output/sizeof *output;j++) {
            MenuBox r={0};
            MenuSize a=source[i], b=output[j];
            int ok=fit_scene(a,b,&r);
            assert(ok==(a.width<=b.width && a.height<=b.height));
            pairs++;
            if (!ok) continue;
            int w=r.right-r.left,h=r.bottom-r.top;
            assert(w>=a.width && h>=a.height);
            assert(r.left>=0 && r.top>=0 && r.right<=b.width && r.bottom<=b.height);
            assert(r.left==(b.width-w)/2 && r.top==(b.height-h)/2);
            assert(w==b.width || h==b.height);
            assert(inside_image(r,r.left,r.top));
            assert(inside_image(r,r.right-1,r.bottom-1));
            assert(!inside_image(r,r.left-1,r.top));
            assert(!inside_image(r,r.left,r.top-1));
            assert(!inside_image(r,r.right,r.top));
            assert(!inside_image(r,r.left,r.bottom));
            int error=w*a.height-h*a.width;
            assert(error<a.width && error>-a.height);
            MenuBox shifted=screen_box(r,-1920,75);
            assert(shifted.right+1920==r.right && shifted.top-75==r.top);
            for (int axis=0;axis<2;axis++) {
                int from=axis?r.top:r.left, end=axis?r.bottom:r.right, n=axis?a.height:a.width;
                assert(menu_axis(from-1,from,end,n)==0);
                assert(menu_axis(end,from,end,n)==n-1);
                for (int t=0;t<n;t++) {
                    int x=screen_axis(t,from,end,n);
                    assert(from<=x && x<end && menu_axis(x,from,end,n)==t);
                    points++;
                }
            }
        }
    }
    /* Restore at Acre. Keep the player's first press at 230,372 rather
     * than issuing a narrower order from the middle of the field. */
    MenuBox box;
    assert(fit_scene((MenuSize){1024,768},(MenuSize){2560,1440},&box));
    assert(inside_image(box,752,698) && !inside_image(box,319,698));
    assert(menu_axis(752,box.left,box.right,1024)==230);
    assert(menu_axis(698,box.top,box.bottom,768)==372);
    assert(!menu_fit((MenuSize){0,0},&box));
    assert(game_rescales(1,1,1.f,0.9f) && !game_rescales(0,0,0.f,0.f));
    assert(same_size(retain_menu(source[1],source[5],source[1]),source[1]));
    assert(same_size(retain_menu(source[2],source[5],source[1]),source[5]));
    printf("RESULT pairs=%u points=%u\n",pairs,points);
    return 0;
}
