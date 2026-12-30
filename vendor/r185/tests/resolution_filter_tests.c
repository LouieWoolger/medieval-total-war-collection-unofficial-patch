#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../source/resolution_filter_core.h"

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "CHECK failed: %s:%d: %s\n", \
                __FILE__, __LINE__, #condition); \
        return 1; \
    } \
} while (0)

static mtw_resolution_record record(uint32_t width, uint32_t height,
                                    uint8_t strategy, uint8_t battle,
                                    uint32_t refresh) {
    mtw_resolution_record item;

    memset(&item, 0, sizeof(item));
    item.flags[0] = 1u;
    item.flags[1] = strategy;
    item.flags[3] = battle;
    item.width = width;
    item.height = height;
    item.refresh_or_field14 = refresh;
    return item;
}

static int apply(mtw_resolution_filter_state *state,
                 mtw_resolution_record *records, uint32_t count,
                 uintptr_t identity, uintptr_t output_identity,
                 uint32_t width, uint32_t height,
                 mtw_resolution_filter_result *result) {
    return mtw_resolution_filter_apply(
        state, records, count, identity, output_identity,
        width, height, result);
}

static int test_componentwise_caps(void) {
    mtw_resolution_record records[8] = {0};
    mtw_resolution_filter_state state;
    mtw_resolution_filter_result result;

    records[0] = record(800u, 600u, 1u, 1u, 60u);
    records[1] = record(1280u, 1024u, 1u, 1u, 60u);
    records[2] = record(1600u, 1200u, 1u, 1u, 60u);
    records[3] = record(1920u, 1080u, 1u, 1u, 60u);
    records[4] = record(1920u, 1200u, 1u, 1u, 60u);
    records[5] = record(2560u, 1440u, 1u, 1u, 60u);
    records[6] = record(2560u, 1600u, 1u, 1u, 60u);
    records[7] = record(3840u, 2160u, 1u, 1u, 60u);

    mtw_resolution_filter_initialize(&state);
    CHECK(apply(&state, records, 8u, 0x1000u, 0xA0u,
                1920u, 1080u, &result));
    CHECK(records[0].flags[1] == 1u && records[0].flags[3] == 1u);
    CHECK(records[1].flags[1] == 1u && records[1].flags[3] == 1u);
    CHECK(records[2].flags[1] == 0u && records[2].flags[3] == 0u);
    CHECK(records[3].flags[1] == 1u && records[3].flags[3] == 1u);
    CHECK(records[4].flags[1] == 0u && records[4].flags[3] == 0u);
    CHECK(records[5].flags[1] == 0u && records[5].flags[3] == 0u);
    CHECK(records[6].flags[1] == 0u && records[6].flags[3] == 0u);
    CHECK(records[7].flags[1] == 0u && records[7].flags[3] == 0u);
    CHECK(result.strategy_records == 3u);
    CHECK(result.battle_records == 3u);
    CHECK(result.rejected_records == 5u);
    return 0;
}

static int test_1440p_4k_and_portrait_caps(void) {
    mtw_resolution_record records[5] = {0};
    mtw_resolution_filter_state state;
    mtw_resolution_filter_result result;

    records[0] = record(1024u, 768u, 1u, 1u, 60u);
    records[1] = record(1440u, 1080u, 1u, 1u, 60u);
    records[2] = record(1920u, 1440u, 1u, 1u, 60u);
    records[3] = record(2560u, 1440u, 1u, 1u, 60u);
    records[4] = record(3840u, 2160u, 1u, 1u, 60u);

    mtw_resolution_filter_initialize(&state);
    CHECK(apply(&state, records, 5u, 0x2000u, 0xB0u,
                2560u, 1440u, &result));
    CHECK(records[0].flags[1] == 1u);
    CHECK(records[1].flags[1] == 1u);
    CHECK(records[2].flags[1] == 1u);
    CHECK(records[3].flags[1] == 1u);
    CHECK(records[4].flags[1] == 0u);

    CHECK(apply(&state, records, 5u, 0x2000u, 0xB0u,
                3840u, 2160u, &result));
    CHECK(records[4].flags[1] == 1u);

    CHECK(apply(&state, records, 5u, 0x2000u, 0xC0u,
                1440u, 2560u, &result));
    CHECK(records[0].flags[1] == 1u);
    CHECK(records[1].flags[1] == 1u);
    CHECK(records[2].flags[1] == 0u);
    CHECK(records[3].flags[1] == 0u);
    CHECK(records[4].flags[1] == 0u);
    return 0;
}

static int test_duplicates_refresh_and_order_are_preserved(void) {
    mtw_resolution_record records[4] = {0};
    mtw_resolution_filter_state state;
    mtw_resolution_filter_result result;

    records[0] = record(1920u, 1080u, 1u, 1u, 60u);
    records[1] = record(1920u, 1080u, 1u, 1u, 120u);
    records[2] = record(2560u, 1440u, 1u, 1u, 60u);
    records[3] = record(1280u, 1024u, 1u, 1u, 75u);
    records[0].format_or_field0c = 16u;
    records[1].format_or_field0c = 32u;

    mtw_resolution_filter_initialize(&state);
    CHECK(apply(&state, records, 4u, 0x3000u, 0xD0u,
                1920u, 1080u, &result));
    CHECK(records[0].flags[1] == 1u);
    CHECK(records[1].flags[1] == 1u);
    CHECK(records[2].flags[1] == 0u);
    CHECK(records[3].flags[1] == 1u);
    CHECK(records[0].refresh_or_field14 == 60u);
    CHECK(records[1].refresh_or_field14 == 120u);
    CHECK(records[0].format_or_field0c == 16u);
    CHECK(records[1].format_or_field0c == 32u);
    CHECK(records[3].width == 1280u && records[3].height == 1024u);
    return 0;
}

static int test_monitor_refresh_restores_original_flags(void) {
    mtw_resolution_record records[3] = {0};
    mtw_resolution_filter_state state;
    mtw_resolution_filter_result result;
    uint32_t first_generation;

    records[0] = record(1280u, 720u, 1u, 1u, 60u);
    records[1] = record(1920u, 1080u, 1u, 1u, 60u);
    records[2] = record(2560u, 1440u, 1u, 1u, 60u);
    mtw_resolution_filter_initialize(&state);

    CHECK(apply(&state, records, 3u, 0x4000u, 0xE0u,
                1920u, 1080u, &result));
    CHECK(records[2].flags[1] == 0u);
    first_generation = state.output_generation;

    CHECK(apply(&state, records, 3u, 0x4000u, 0xF0u,
                2560u, 1440u, &result));
    CHECK(records[2].flags[1] == 1u);
    CHECK(state.output_generation == first_generation + 1u);

    CHECK(apply(&state, records, 3u, 0x4000u, 0x100u,
                2560u, 1440u, &result));
    CHECK(records[2].flags[1] == 1u);
    CHECK(state.output_generation == first_generation + 2u);

    records[2] = record(3840u, 2160u, 1u, 1u, 144u);
    CHECK(apply(&state, records, 3u, 0x5000u, 0x100u,
                2560u, 1440u, &result));
    CHECK(result.recaptured_baseline == 1);
    CHECK(records[2].flags[1] == 0u);
    return 0;
}

static int test_original_selector_independence_is_preserved(void) {
    mtw_resolution_record records[3] = {0};
    mtw_resolution_filter_state state;
    mtw_resolution_filter_result result;

    records[0] = record(640u, 480u, 0u, 1u, 60u);
    records[1] = record(800u, 600u, 1u, 1u, 60u);
    records[2] = record(3840u, 2160u, 1u, 0u, 60u);
    mtw_resolution_filter_initialize(&state);
    CHECK(apply(&state, records, 3u, 0x6000u, 0x110u,
                1920u, 1080u, &result));
    CHECK(records[0].flags[1] == 0u && records[0].flags[3] == 1u);
    CHECK(records[1].flags[1] == 1u && records[1].flags[3] == 1u);
    CHECK(records[2].flags[1] == 0u && records[2].flags[3] == 0u);
    return 0;
}

static int test_cached_selector_indices_are_filtered_and_restored(void) {
    mtw_resolution_record records[5] = {0};
    uint32_t strategy_indices[5] = {1u, 2u, 3u, 4u, 0u};
    uint32_t battle_indices[5] = {0u, 1u, 2u, 3u, 4u};
    uint32_t strategy_count = 4u;
    uint32_t battle_count = 5u;
    mtw_resolution_filter_state state;
    mtw_resolution_filter_result result;

    records[0] = record(640u, 480u, 0u, 1u, 60u);
    records[1] = record(800u, 600u, 1u, 1u, 60u);
    records[2] = record(1920u, 1080u, 1u, 1u, 60u);
    records[3] = record(2560u, 1440u, 1u, 1u, 60u);
    records[4] = record(3840u, 2160u, 1u, 1u, 60u);
    mtw_resolution_filter_initialize(&state);

    CHECK(mtw_resolution_filter_apply_selectors(
        &state, records, 5u, 0x6100u, 0x111u, 1u,
        2560u, 1440u,
        strategy_indices, &strategy_count, 5u,
        battle_indices, &battle_count, 5u, &result));
    CHECK(strategy_count == 3u);
    CHECK(strategy_indices[0] == 1u);
    CHECK(strategy_indices[1] == 2u);
    CHECK(strategy_indices[2] == 3u);
    CHECK(battle_count == 4u);
    CHECK(battle_indices[0] == 0u);
    CHECK(battle_indices[1] == 1u);
    CHECK(battle_indices[2] == 2u);
    CHECK(battle_indices[3] == 3u);
    CHECK(records[4].flags[1] == 0u && records[4].flags[3] == 0u);

    CHECK(mtw_resolution_filter_apply_selectors(
        &state, records, 5u, 0x6100u, 0x112u, 1u,
        3840u, 2160u,
        strategy_indices, &strategy_count, 5u,
        battle_indices, &battle_count, 5u, &result));
    CHECK(strategy_count == 4u);
    CHECK(strategy_indices[3] == 4u);
    CHECK(battle_count == 5u);
    CHECK(battle_indices[4] == 4u);
    CHECK(records[4].flags[1] == 1u && records[4].flags[3] == 1u);

    strategy_indices[0] = 1u;
    strategy_indices[1] = 2u;
    strategy_indices[2] = 4u;
    strategy_count = 3u;
    battle_indices[0] = 0u;
    battle_indices[1] = 1u;
    battle_indices[2] = 2u;
    battle_indices[3] = 4u;
    battle_count = 4u;
    records[3].flags[1] = 0u;
    records[3].flags[3] = 0u;
    CHECK(mtw_resolution_filter_apply_selectors(
        &state, records, 5u, 0x6100u, 0x112u, 2u,
        2560u, 1440u,
        strategy_indices, &strategy_count, 5u,
        battle_indices, &battle_count, 5u, &result));
    CHECK(result.recaptured_baseline == 1);
    CHECK(strategy_count == 2u);
    CHECK(strategy_indices[0] == 1u && strategy_indices[1] == 2u);
    CHECK(battle_count == 3u);
    CHECK(battle_indices[0] == 0u && battle_indices[1] == 1u &&
          battle_indices[2] == 2u);
    return 0;
}

static int test_invalid_caps_capacity_and_reentrancy_fail_closed(void) {
    mtw_resolution_record records[2] = {0};
    mtw_resolution_record before[2];
    mtw_resolution_filter_state state;
    mtw_resolution_filter_result result;

    records[0] = record(800u, 600u, 1u, 1u, 60u);
    records[1] = record(1920u, 1080u, 1u, 1u, 60u);
    memcpy(before, records, sizeof(records));
    mtw_resolution_filter_initialize(&state);

    CHECK(!apply(&state, records, 2u, 0x7000u, 0x120u,
                 0u, 1080u, &result));
    CHECK(memcmp(before, records, sizeof(records)) == 0);
    CHECK(!apply(&state, records, 2u, 0x7000u, 0x120u,
                 UINT32_MAX, 1080u, &result));
    CHECK(memcmp(before, records, sizeof(records)) == 0);
    state.operation_active = 1;
    CHECK(!apply(&state, records, 2u, 0x7000u, 0x120u,
                 1920u, 1080u, &result));
    CHECK(memcmp(before, records, sizeof(records)) == 0);
    state.operation_active = 0;
    CHECK(!apply(&state, records, MTW_RESOLUTION_FILTER_CAPACITY + 1u,
                 0x7000u, 0x120u, 1920u, 1080u, &result));
    CHECK(memcmp(before, records, sizeof(records)) == 0);
    return 0;
}

static int test_fallback_never_invents_a_mode(void) {
    mtw_resolution_record records[4] = {0};
    uint32_t width = 0u;
    uint32_t height = 0u;

    records[0] = record(640u, 480u, 0u, 1u, 60u);
    records[1] = record(800u, 600u, 1u, 1u, 60u);
    records[2] = record(1280u, 1024u, 1u, 1u, 60u);
    records[3] = record(1920u, 1080u, 1u, 1u, 60u);

    CHECK(mtw_resolution_select_fallback(
        records, 4u, MTW_RESOLUTION_SELECTOR_STRATEGY,
        3840u, 2160u, &width, &height));
    CHECK(width == 1920u && height == 1080u);
    CHECK(mtw_resolution_select_fallback(
        records, 4u, MTW_RESOLUTION_SELECTOR_BATTLE,
        3840u, 2160u, &width, &height));
    CHECK(width == 1920u && height == 1080u);

    records[1].flags[1] = 0u;
    records[2].flags[1] = 0u;
    records[3].flags[1] = 0u;
    CHECK(!mtw_resolution_select_fallback(
        records, 4u, MTW_RESOLUTION_SELECTOR_STRATEGY,
        3840u, 2160u, &width, &height));

    records[0].flags[3] = 0u;
    records[1].flags[3] = 1u;
    records[2].flags[3] = 0u;
    records[3].flags[3] = 0u;
    CHECK(mtw_resolution_select_fallback(
        records, 4u, MTW_RESOLUTION_SELECTOR_BATTLE,
        3840u, 2160u, &width, &height));
    CHECK(width == 800u && height == 600u);
    return 0;
}

static int test_conservative_cap_uses_existing_safe_modes(void) {
    mtw_resolution_record records[3] = {0};
    uint32_t width = 0u;
    uint32_t height = 0u;

    records[0] = record(640u, 480u, 0u, 1u, 60u);
    records[1] = record(800u, 600u, 1u, 1u, 60u);
    records[2] = record(1920u, 1080u, 1u, 1u, 60u);
    CHECK(mtw_resolution_conservative_cap(
        records, 3u, &width, &height));
    CHECK(width == 800u && height == 600u);
    CHECK(mtw_resolution_candidate_fits(640u, 480u, width, height));
    CHECK(mtw_resolution_candidate_fits(800u, 600u, width, height));
    CHECK(!mtw_resolution_candidate_fits(1920u, 1080u, width, height));
    return 0;
}

static int test_strategy_selector_restores_only_identical_saved_record(void) {
    mtw_resolution_record active = record(1920u, 1080u, 1u, 1u, 60u);
    mtw_resolution_record saved = active;

    /* The game may pick the last duplicate (187), although the saved
     * 1920x1080 slider choice points to another identical entry (180). */
    CHECK(mtw_resolution_should_restore_strategy_index(
        &active, &saved, 1920u, 1080u));
    saved.height = 1200u;
    CHECK(!mtw_resolution_should_restore_strategy_index(
        &active, &saved, 1920u, 1080u));
    saved = active;
    saved.refresh_or_field14 = 75u;
    CHECK(!mtw_resolution_should_restore_strategy_index(
        &active, &saved, 1920u, 1080u));
    saved = active;
    saved.flags[1] = 0u;
    CHECK(!mtw_resolution_should_restore_strategy_index(
        &active, &saved, 1920u, 1080u));
    saved = active;
    CHECK(!mtw_resolution_should_restore_strategy_index(
        &active, &saved, 1920u, 1200u));
    CHECK(!mtw_resolution_should_restore_strategy_index(
        NULL, &saved, 1920u, 1080u));
    CHECK(!mtw_resolution_should_restore_strategy_index(
        &active, NULL, 1920u, 1080u));
    return 0;
}

#include "../source/resolution_steps.h"

static int test_video_steps(void) {
    mtw_resolution_record r[]={
        record(800,600,1,1,60),record(1920,1080,1,1,120),
        record(1920,1080,1,1,360),record(2560,1440,0,1,360),
        record(1920,1080,1,1,360),record(1920,1080,1,1,360)
    };
    r[5].format_or_field0c=32;
    uint32_t battle[]={1,1,0,2,3,4,5}, strategy[]={0,2,1,4,5}, tiny[]={0};
    ResolutionStep map[244];
    mtw_resolution_record copy[6];
    memcpy(copy,r,sizeof copy);
    for (int pass=0;pass<2;pass++) {
        CHECK(resolution_steps(map,r,6,battle,7,3,NULL)==3);
        CHECK(map[0].stop==0 && map[1].stop==0 && map[2].stop==1 && map[4].stop==2);
        CHECK(map[3].stop==0 && map[5].stop==0 && map[6].stop==0);
        CHECK(map[0].preferred==1); /* no format/refresh substitution */
        CHECK(resolution_steps(map,r,6,battle,7,1,NULL)==0);
        CHECK(resolution_steps(map,r,6,strategy,5,1,NULL)==2);
        CHECK(map[1].preferred==3 && !memcmp(copy,r,sizeof copy));
        CHECK(resolution_steps(map,r,6,tiny,1,3,NULL)==1);
        CHECK(thumb_pixel(0,1)==0 && thumb_stop(0,1,80,1)==0);
        int missing;
        CHECK(restore_ordinal(r,6,battle,7,3,1920,1080,&missing,NULL)==3 && !missing);
        CHECK(restore_ordinal(r,6,strategy,5,0,1920,1080,&missing,NULL)==4 && !missing);
        CHECK(restore_ordinal(r,6,strategy,5,4,2560,1440,&missing,NULL)==0 && missing);
        CHECK(restore_ordinal(r,6,battle,7,0,2560,1440,&missing,NULL)==4 && !missing);
    }
    /* The original 82-pixel track shares many labels for the live
     * 244-entry list. Both arrow directions and every drag pixel matter. */
    for (uint32_t n=2;n<=244;n++) {
        uint32_t old=0;
        for (uint32_t i=0;i<n;i++) {
            int x=thumb_pixel(i,n);
            int delta=(SLIDER_TRAVEL+n-2)/(n-1);
            CHECK(thumb_stop(i,n,x,0)==i);
            CHECK(thumb_stop(i,n,x-delta,0)==(i?i-1:0));
            CHECK(thumb_stop(i,n,x+delta,0)==(i+1<n?i+1:i));
            if (n<=83) CHECK(thumb_stop(i,n,x,1)==i);
        }
        for (int x=0;x<=SLIDER_TRAVEL;x++) {
            uint32_t index=thumb_stop(old,n,x,1);
            CHECK(index>=old && index<n && (n>83 || index-old<=1));
            old=index;
        }
        CHECK(old==n-1);
    }
    return 0;
}

static int test_panel_choices(void) {
    mtw_resolution_record r[]={record(3840,2160,1,1,60),record(800,600,1,1,60),
        record(1920,1200,1,1,60),record(2560,1440,1,1,360),record(1920,1080,1,1,60),
        record(1280,1024,0,1,60),record(2561,1200,1,1,60),record(800,1441,1,1,60)};
    uint32_t row[]={0,1,2,3,4,0,3,6,7},single[]={0,5,0},bad[]={0};
    ResolutionStep map[9];
    ModeList panel={0};
    int missing;
    /* Identical modes offered to an unknown adapter on a 4K screen
     * with the desktop at 1080p and to a 1440p screen with scaling. */
    for(unsigned i=0;i<8;i++) if (i!=2) add_mode(&panel,r[i].width,r[i].height,360);
    panel_limit(&panel,3840,2160,0);
    CHECK(resolution_steps(map,r,8,row,9,1,&panel)==6);
    CHECK(map[0].stop==0 && map[5].stop==0 && map[2].stop==NO_STEP);
    panel_limit(&panel,2560,1440,0);
    CHECK(resolution_steps(map,r,8,row,9,1,&panel)==3);
    CHECK(map[0].stop==NO_STEP && map[2].stop==NO_STEP && map[3].stop==1);
    CHECK(map[6].stop==1 && map[7].stop==NO_STEP && map[8].stop==NO_STEP);
    CHECK(restore_ordinal(r,8,row,9,0,3840,2160,&missing,map)==1 && missing);
    CHECK(restore_ordinal(r,8,row,9,6,2560,1440,&missing,map)==6 && !missing);
    CHECK(resolution_steps(map,r,8,single,3,3,&panel)==1 && map[0].preferred==1);
    CHECK(resolution_steps(map,r,8,bad,1,1,&panel)==0 && map[0].stop==NO_STEP);
    CHECK(restore_ordinal(r,8,bad,1,0,3840,2160,&missing,map)==1 && missing);
    panel_limit(&panel,1920,1080,0);
    CHECK(resolution_steps(map,r,8,row,9,1,&panel)==2);
    panel.width=panel.height=0;
    panel_limit(&panel,1920,1080,1);
    CHECK(!supported_mode(&panel,1920,1080) && supported_mode(&panel,800,600));
    panel_limit(&panel,3840,2160,0);
    CHECK(panel.width==1080 && panel.height==1920);
    return 0;
}


#include "../source/menu_geometry.h"
static int test_canvas_geometry(void) {
    static const struct { MenuSize size;MenuBox image; } cases[]={
        {{800,600},{0,0,800,600}},{{1600,1200},{0,0,1600,1200}},
        {{1920,1080},{240,0,1680,1080}},{{1920,1200},{160,0,1760,1200}},
        {{1280,1024},{0,32,1280,992}},{{2560,1440},{320,0,2240,1440}},
        {{3440,1440},{760,0,2680,1440}},{{3840,2160},{480,0,3360,2160}},
        {{1080,1920},{0,555,1080,1365}},{{1365,767},{171,0,1193,767}},
        {{1281,1025},{0,32,1281,992}}
    };
    MenuBox b;
    CHECK(!menu_fit((MenuSize){720,576},&b));
    CHECK(!fit_scene((MenuSize){2560,1440},(MenuSize){1920,1080},&b));
    CHECK(fit_scene((MenuSize){1920,1080},(MenuSize){3440,1440},&b));
    CHECK(b.left==440 && b.right==3000 && !b.top && b.bottom==1440);
    CHECK(fit_scene((MenuSize){640,480},(MenuSize){2560,1440},&b));
    CHECK(b.left==320 && b.right==2240 && !b.top && b.bottom==1440);
    CHECK(!same_size(cases[2].size,cases[3].size));
    CHECK(!game_rescales(0,0,0,0) && !game_rescales(1,2,2,2));
    CHECK(!game_rescales(2,2,1,1) && game_rescales(2,2,1,2));
    MenuSize map=cases[3].size,battle=cases[2].size;
    CHECK(same_size(retain_menu(battle,map,battle),battle));
    CHECK(same_size(retain_menu(cases[6].size,map,battle),map));
    CHECK(same_size(retain_menu((MenuSize){1920,1440},map,battle),map));
    for (unsigned i=0;i<sizeof cases/sizeof cases[0];i++) {
        CHECK(menu_fit(cases[i].size,&b));
        CHECK(!memcmp(&b,&cases[i].image,sizeof b));
        for (int offset=-3840;offset<=3840;offset+=1920) {
            MenuBox s=screen_box(b,offset,-offset);
            for (int px=0;px<800;px++) {
                int x=screen_axis(px,s.left,s.right,800);
                CHECK(x==s.left+(2*px+1)*(s.right-s.left)/1600);
                CHECK(menu_axis(x-offset,b.left,b.right,800)==px);
            }
            for (int py=0;py<600;py++) {
                int y=s.top+(2*py+1)*(s.bottom-s.top)/1200;
                CHECK(menu_axis(y+offset,b.top,b.bottom,600)==py);
            }
            CHECK(menu_axis(s.right+1,s.left,s.right,800)==799);
            CHECK(menu_axis(s.top-1,s.top,s.bottom,600)==0);
        }
    }
    return 0;
}


int main(void) {
    CHECK(test_canvas_geometry()==0);
    CHECK(test_panel_choices()==0);
    CHECK(test_video_steps() == 0);
    CHECK(sizeof(mtw_resolution_record) == 32u);
    CHECK(test_componentwise_caps() == 0);
    CHECK(test_1440p_4k_and_portrait_caps() == 0);
    CHECK(test_duplicates_refresh_and_order_are_preserved() == 0);
    CHECK(test_monitor_refresh_restores_original_flags() == 0);
    CHECK(test_original_selector_independence_is_preserved() == 0);
    CHECK(test_cached_selector_indices_are_filtered_and_restored() == 0);
    CHECK(test_invalid_caps_capacity_and_reentrancy_fail_closed() == 0);
    CHECK(test_fallback_never_invents_a_mode() == 0);
    CHECK(test_conservative_cap_uses_existing_safe_modes() == 0);
    CHECK(test_strategy_selector_restores_only_identical_saved_record() == 0);
    puts("resolution filter tests passed");
    return 0;
}
