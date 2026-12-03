#define MTW_DUST_CHILD_DELTA 1
#include "../vendor/dust-fidelity/d3d9_proxy.c"

#include <stdio.h>

static unsigned int original_calls;
static int return_code;
static int lose_graphics;
static int change_type;

static int MTW_THISCALL stock_update(void *pointer) {
    BYTE *particle = (BYTE *)pointer;
    ++original_calls;
    if (return_code < 0) {
        return return_code;
    }
    write_particle_float(particle, PARTICLE_POSITION_X_OFFSET,
                         read_particle_float(particle, PARTICLE_POSITION_X_OFFSET) + 2.f);
    write_particle_float(particle, PARTICLE_POSITION_Y_OFFSET,
                         read_particle_float(particle, PARTICLE_POSITION_Y_OFFSET) + 2.f);
    write_particle_float(particle, PARTICLE_POSITION_Z_OFFSET,
                         read_particle_float(particle, PARTICLE_POSITION_Z_OFFSET) + 2.f);
    write_particle_float(particle, PARTICLE_SIZE_X_OFFSET,
                         read_particle_float(particle, PARTICLE_SIZE_X_OFFSET) + 2.f);
    write_particle_float(particle, PARTICLE_SIZE_Y_OFFSET,
                         read_particle_float(particle, PARTICLE_SIZE_Y_OFFSET) + 2.f);
    write_particle_float(particle, 0x18u, 63.f);
    if (lose_graphics) {
        mtw_dust_simulation_set_graphics_ready(0);
    }
    if (change_type) {
        const DWORD new_type = 7u;
        memcpy(particle + PARTICLE_TYPE_OFFSET, &new_type, sizeof(new_type));
    }
    return return_code;
}

typedef struct {
    const char *label;
    DWORD type;
    float size;
    DWORD elapsed[4];
    unsigned int steps;
    int ready;
    int original_result;
    int loses_device;
    int changes_type;
    float expected_position;
    float expected_size;
} ParticleCase;

static int check_at_reference(const ParticleCase *test, const DWORD *frame_clocks,
                              DWORD reference_us, volatile DWORD *viewport) {
    BYTE particle[0xb8] = {0};
    DWORD elapsed = 0;
    DWORD frame_elapsed = 0;
    unsigned int step;
    int result = 0;
    float final_x;
    float final_width;

    memcpy(particle + PARTICLE_TYPE_OFFSET, &test->type, sizeof(test->type));
    write_particle_float(particle, PARTICLE_SIZE_X_OFFSET, test->size);
    write_particle_float(particle, PARTICLE_SIZE_Y_OFFSET, test->size);
    original_particle_update = stock_update;
    loop_elapsed_ms = &elapsed;
    particle_frame_elapsed_ms = &frame_elapsed;
#ifdef MTW_PARTICLE_VIEWPORT_RVA
    particle_viewport_dimensions = viewport;
#else
    (void)viewport;
#endif
    mtw_dust_simulation_set_reference_microseconds(reference_us);
    mtw_dust_simulation_set_graphics_ready(test->ready);
    original_calls = 0;
    return_code = test->original_result;
    lose_graphics = test->loses_device;
    change_type = test->changes_type;

    for (step = 0; step < test->steps; ++step) {
        elapsed = test->elapsed[step];
        frame_elapsed = frame_clocks ? frame_clocks[step] : elapsed;
        result = particle_update_delta_hook(particle);
    }
    loop_elapsed_ms = NULL;
    particle_frame_elapsed_ms = NULL;
#ifdef MTW_PARTICLE_VIEWPORT_RVA
    particle_viewport_dimensions = NULL;
#endif

    final_x = read_particle_float(particle, PARTICLE_POSITION_X_OFFSET);
    final_width = read_particle_float(particle, PARTICLE_SIZE_X_OFFSET);
    if (final_x != test->expected_position ||
        read_particle_float(particle, PARTICLE_POSITION_Y_OFFSET) != test->expected_position ||
        read_particle_float(particle, PARTICLE_POSITION_Z_OFFSET) != test->expected_position ||
        final_width != test->expected_size ||
        read_particle_float(particle, PARTICLE_SIZE_Y_OFFSET) != test->expected_size ||
        read_particle_float(particle, 0x18u) != (return_code < 0 ? 0.f : 63.f) ||
        result != return_code || original_calls != test->steps ||
        read_particle_dword(particle, PARTICLE_TYPE_OFFSET) != (change_type ? 7u : test->type)) {
        fprintf(stderr, "%s: position %.2f, size %.2f; expected %.2f, %.2f\n",
                test->label, final_x, final_width, test->expected_position, test->expected_size);
        return 0;
    }
    return 1;
}

static int check_case(const ParticleCase *test, const DWORD *frame_clocks) {
    return check_at_reference(test, frame_clocks, 20000u, NULL);
}

int main(void) {
    /*
     * The supported game's type-8 constructor starts both dimensions at 2.
     * The game calls the child update in the same producer pass and adds 2.
     * The elapsed time before construction cannot age or grow that child.
     */
    const ParticleCase cases[] = {
        {"fast birth",        8u,  2.f, {  5},           1, 1,  1, 0, 0, 2.f,  4.f},
        {"zero-time birth",   8u,  2.f, {  0},           1, 1,  1, 0, 0, 2.f,  4.f},
        {"hitch birth",       8u,  2.f, {200},           1, 1,  1, 0, 0, 2.f,  4.f},
        {"max-interval birth",8u,  2.f, {250},           1, 1,  1, 0, 0, 2.f,  4.f},
        {"long-frame birth",  8u,  2.f, {251},           1, 1,  1, 0, 0, 2.f,  4.f},
        {"hitch then advance",8u,  2.f, {200, 5},        2, 1,  1, 0, 0, 4.f,  4.5f},
        {"established smoke", 8u, 60.f, {  5, 5, 5,  5}, 4, 1,  1, 0, 0, 8.f, 62.f},
        {"quantized clock",   8u, 60.f, {  0, 0, 0, 20}, 4, 1,  1, 0, 0, 8.f, 62.f},
        /* The stock child adds 2 once, even if the manager was delayed. */
        {"below native step", 8u, 60.f, { 19},           1, 1,  1, 0, 0, 2.f, 61.9f},
        {"at native step",    8u, 60.f, { 20},           1, 1,  1, 0, 0, 2.f, 62.f},
        {"above native step", 8u, 60.f, { 21},           1, 1,  1, 0, 0, 2.f, 62.f},
        {"established hitch", 8u, 60.f, {190},           1, 1,  1, 0, 0, 2.f, 62.f},
        {"max-interval hitch",8u, 60.f, {250},           1, 1,  1, 0, 0, 2.f, 62.f},
        {"long-frame fallback",8u,60.f, {251},           1, 1,  1, 0, 0, 2.f, 62.f},
        {"expired child",     8u, 60.f, {  5},           1, 1, -1, 0, 0, 0.f, 60.f},
        {"graphics inactive", 8u, 60.f, {  5},           1, 0,  1, 0, 0, 2.f, 62.f},
        {"device lost",       8u, 60.f, {  5},           1, 1,  1, 1, 0, 2.f, 62.f},
        {"type changed",      8u, 60.f, {  5},           1, 1,  1, 0, 1, 2.f, 62.f},
        {"movement dust 0",   0u,  2.f, {  5, 5, 5,  5}, 4, 1,  1, 0, 0, 2.f,  4.f},
        {"movement dust 1",   1u,  2.f, {  5, 5, 5,  5}, 4, 1,  1, 0, 0, 2.f,  4.f},
        {"movement zero step",1u,  2.f, {  0},           1, 1,  1, 0, 0, 2.f,  4.f},
        {"movement hitch",    1u,  2.f, {190},           1, 1,  1, 0, 0,19.f, 21.f},
        {"unrelated effect",  7u,  2.f, {  5, 5, 5,  5}, 4, 1,  1, 0, 0, 8.f, 10.f},
        {"other family",      9u,  2.f, {  5},           1, 1,  1, 0, 0, 2.f,  4.f},
        {"invalid family", UINT32_MAX, 2.f, {5},        1, 1,  1, 0, 0, 2.f,  4.f},
    };
    /* A simulation catch-up may write its clock again before the manager
       visits a child. The observed stock result is one growth increment. */
    const struct {
        ParticleCase particle;
        DWORD frame[4];
    } clock_cases[] = {
        {{"catch-up survivor", 8u, 60.f, {1}, 1, 1, 1, 0, 0, 2.f, 62.f}, {190}},
        {{"catch-up zero",     8u, 60.f, {0}, 1, 1, 1, 0, 0, 2.f, 62.f}, {189}},
        {{"fast outer pass",   8u, 60.f, {0}, 1, 1, 1, 0, 0, 2.f, 60.5f}, {5}},
        {{"same outer tick",   8u, 60.f, {5}, 1, 1, 1, 0, 0, 2.f, 60.f}, {0}},
        {{"movement clock",    1u,  2.f, {5}, 1, 1, 1, 0, 0, .5f, 2.5f}, {190}},
    };
    unsigned int index;
    int ok = 1;
    for (index = 0; index < sizeof(cases) / sizeof(cases[0]); ++index) {
        if (!check_case(&cases[index], NULL)) {
            ok = 0;
        }
    }
    for (index = 0; index < sizeof(clock_cases) / sizeof(clock_cases[0]); ++index) {
        if (!check_case(&clock_cases[index].particle, clock_cases[index].frame)) {
            ok = 0;
        }
    }

    /*
     * In the matched 640x480 replay, stock advanced every 12.49-12.51 ms
     * on average. A 13 ms visit is one stock increment. R297's measured
     * 17.74 ms reference formerly made the same visit fractional.
     */
    {
        DWORD low[2] = {640u, 480u};
        DWORD middle[2] = {1920u, 1080u};
        DWORD high[2] = {2560u, 1440u};
        DWORD missing[2] = {0u, 0u};
        DWORD unsupported[2] = {320u, 240u};
        DWORD large[2] = {UINT32_MAX, UINT32_MAX};
        const ParticleCase low_smoke = {
            "640x480 gray at native visit", 8u, 60.f, {13}, 1, 1, 1, 0, 0, 2.f, 62.f
        };
        const ParticleCase middle_smoke = {
            "1920x1080 gray at native visit", 8u, 60.f, {16}, 1, 1, 1, 0, 0, 2.f, 62.f
        };
        const ParticleCase baseline_smoke = {
            "anchor, missing or unsupported viewport", 8u, 60.f, {5},
            1, 1, 1, 0, 0, 2.f, 60.5f
        };
        const ParticleCase light_work = {
            "low work keeps a bounded fractional step", 8u, 60.f, {5},
            1, 1, 1, 0, 0, 2.f, 61.f
        };
        ParticleCase movement_hitch = {
            "movement keeps original reference at 250ms", 0u, 2.f, {250},
            1, 1, 1, 0, 0, 25.f, 27.f
        };
        const ParticleCase low_long_frame = {
            "low viewport still gives one increment after long frame",
            8u, 60.f, {251}, 1, 1, 1, 0, 0, 2.f, 62.f
        };
        if (!check_at_reference(&low_smoke, NULL, 17745u, low)) ok = 0;
        if (!check_at_reference(&middle_smoke, NULL, 17745u, middle)) ok = 0;
        if (!check_at_reference(&baseline_smoke, NULL, 20000u, high)) ok = 0;
        if (!check_at_reference(&baseline_smoke, NULL, 20000u, missing)) ok = 0;
        if (!check_at_reference(&baseline_smoke, NULL, 20000u, unsupported)) ok = 0;
        if (!check_at_reference(&baseline_smoke, NULL, 20000u, large)) ok = 0;
        if (!check_at_reference(&light_work, NULL, 14500u, low)) ok = 0;
        if (!check_at_reference(&movement_hitch, NULL, 20000u, low)) ok = 0;
        movement_hitch.type = 1u;
        if (!check_at_reference(&movement_hitch, NULL, 20000u, low)) ok = 0;
        if (!check_at_reference(&low_long_frame, NULL, 17745u, low)) ok = 0;
    }
    return ok ? 0 : 1;
}
