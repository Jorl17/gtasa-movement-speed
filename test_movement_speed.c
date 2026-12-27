/* Tests movement_speed.c with the real DynamicLocomotion.asi, loaded without running it: test_movement_speed <path of the asi>.
 * We replace its Play function by one that moves CJ at the speed of an animation. */
#include <stdint.h>
#include <stdio.h>
static uint8_t ped[0x800], matrix[0x40];
static uint8_t *player = ped;
static float tapping;
static uint32_t time_ms;
static float __attribute__((thiscall)) sprint_factor(uint8_t *p, int type) { (void)p; (void)type; return tapping; }
#define SPEED_TEST
#define PLAYER player
#define SPRINT_FACTOR sprint_factor
#define TIME_IN_MS time_ms
#define ANIM_HIERARCHY hierarchy_of
#define BONE_INDEX index_of
#define BONE_MATRICES matrices_of
#include "stride.h"
static Mat skeleton[24]; static int ids[24], bone_count; static int hierarchy[4];
static void *__cdecl hierarchy_of(void *clump) { (void)clump; hierarchy[1] = bone_count; return hierarchy; }
static int __cdecl index_of(void *h, int id) { (void)h; for (int i = 0; i < bone_count; i++) if (ids[i] == id) return i; return -1; }
static Mat *__cdecl matrices_of(void *h) { (void)h; return skeleton; }
#include "movement_speed.c"

static int failed;
static void check(int ok, const char *what) { printf("%s: %s\n", ok ? "ok" : "FAILED", what); failed += !ok; }

static float clip;
static void *seen_self;
static void __attribute__((thiscall)) fake_play(void *self, float seconds, V2 *moved, float *turned, float *other, uint8_t *ended) {
    seen_self = self;
    moved->x = clip * seconds; moved->y = 0; *turned = *other = 0; *ended = 0;
}
/* Speed up to `speed` like the animations do, keep it for 3 seconds and return the speed over the ground. */
static float reach_speed(Gait gait, int style, int aims, int group, float speed) {
    static int self;
    PED_ANIMATION_GROUP(ped) = group;
    g_input = (Input){.gait = gait, .style = style, .aims_with = aims};
    float last = 0, highest = 0;
    for (int i = 0; i < 200; i++) {
        V2 moved; float a, b; uint8_t c;
        clip = speed * clampf((float)i / 30, 0, 1);
        play_hook(&self, 0.02f, &moved, &a, &b, &c);
        time_ms += 20;
        *(float *)(matrix + 0x30) += moved.x;
        last = moved.x / 0.02f;
        if (last > highest) highest = last;
    }
    if (highest > last * 1.08f) { printf("   at most %.2f, then %.2f m/s\n", highest, last); check(0, "no speed far above the final one"); }
    if (seen_self != &self) check(0, "the object");
    return last;
}
static void expect(const char *what, float got, float wanted) {
    printf("   %-34s %.2f m/s\n", what, got);
    check(fabsf(got - wanted) < 0.05f, what);
}

static void add_bone(int id, float x, float y, float z) {
    ids[bone_count] = id;
    skeleton[bone_count++] = (Mat){{0, 0, -1}, 0, {0, 1, 0}, 0, {1, 0, 0}, 0, {x, y, z}, 0};
}
/* A pose in the middle of a sprint: the left foot in front, the right one behind and in the air. */
static void sprint_pose(void) {
    bone_count = 0;
    add_bone(1, 0, 0, 1); add_bone(3, 0, 0.05f, 1.2f);
    add_bone(41, -0.1f, 0, 0.95f); add_bone(42, -0.1f, 0.30f, 0.62f); add_bone(43, -0.1f, 0.35f, 0.18f); add_bone(44, -0.1f, 0.5f, 0.1f);
    add_bone(51, 0.1f, 0, 0.95f); add_bone(52, 0.1f, -0.05f, 0.5f); add_bone(53, 0.1f, -0.42f, 0.35f); add_bone(54, 0.1f, -0.5f, 0.25f);
    for (int side = 0; side < 2; side++) for (int i = 0; i < 5; i++) add_bone((side ? 22 : 32) + i, side ? 0.2f : -0.2f, 0.1f * (float)i, 1.4f - 0.1f * (float)i);
}
static int drawn;
static void __fastcall draw(uint8_t *p) { (void)p; drawn++; }

int main(int argc, char **argv) {
    if (argc < 2) return 1;
    strcpy(g_log, "test_movement_speed.log");
    strcpy(g_ini, "none.ini");
    AppRecipes_ReadSettings();
    uint8_t *module = (uint8_t *)LoadLibraryExA(argv[1], NULL, DONT_RESOLVE_DLL_REFERENCES);
    install(module);
    check(module && g_play && !calls(module, PLAY_CALL, PLAY) && !calls(module, UPDATE_CALL, UPDATE), "the real Dynamic Locomotion");
    if (!module) return 1;
    check(!memcmp(module + UPDATE, "\x57\x8D\x7C\x24\x08", 5) && !memcmp(module + PLAY, "\x55\x57\x56\x53\x83\xEC\x38", 7), "both functions");
    g_play = fake_play;
    PED_MATRIX(ped) = matrix;
    PED_PLAYER_DATA(ped) = ped;
    expect("walking", reach_speed(WALKING, 0, 0, 54, 1.5f), 1.5f);
    expect("running", reach_speed(RUNNING, 0, 0, 54, 4.55f), 5.71f);
    expect("running, a fast animation", reach_speed(RUNNING, 0, 0, 54, 5.10f), 5.71f);
    expect("sprinting", reach_speed(SPRINTING, 0, 0, 54, 7.14f), 9.56f);
    expect("sprinting, a slow animation", reach_speed(SPRINTING, 0, 0, 54, 6.44f), 9.56f);
    tapping = 1.3f;
    expect("sprinting, tapping the button", reach_speed(SPRINTING, 0, 0, 54, 7.14f), 9.56f * 1.3f);
    tapping = 0;
    expect("running with a rifle", reach_speed(RUNNING, 0, 0, 60, 4.55f), 5.98f);
    expect("sprinting with a rifle", reach_speed(SPRINTING, 0, 0, 60, 7.14f), 7.14f);
    expect("a fat CJ sprints", reach_speed(SPRINTING, 0, 0, 55, 7.14f), 7.78f);
    expect("crouching", reach_speed(RUNNING, CROUCHING, 0, 54, 3), 3);
    expect("aiming", reach_speed(RUNNING, 0, 1, 60, 3), 3);
    reach_speed(SPRINTING, 0, 0, 54, 7.14f);
    printf("   played %.2f times as fast, steps %.2f times longer\n", g_factor / g_longer, g_longer);
    check(g_factor / g_longer < 1.08f && g_longer > 1.2f, "a sprint is mostly longer steps");
    g_render = draw; PED_CLUMP(ped) = ped; g_has_played = 1;
    ((float *)matrix)[4] = 0; ((float *)matrix)[5] = 1; ((float *)matrix)[6] = 0;
    sprint_pose(); render_hook(ped);
    float in_front = skeleton[index_of(NULL, 43)].pos.y, behind = skeleton[index_of(NULL, 53)].pos.y;
    printf("   left foot from 0.35 to %.2f, right foot from -0.42 to %.2f\n", in_front, behind);
    check(fabsf(in_front - 0.35f * g_longer) < 0.02f && behind < -0.45f, "the feet are further apart");
    check(fabsf(skeleton[index_of(NULL, 43)].pos.z - 0.18f) < 0.01f, "the foot on the ground keeps its height");
    check(fabsf(v_length(v_sub(skeleton[index_of(NULL, 42)].pos, skeleton[index_of(NULL, 41)].pos)) - hypotf(0.30f, 0.33f)) < 1e-3f, "the leg keeps its length");
    Mat once[24]; memcpy(once, skeleton, sizeof once); render_hook(ped);
    check(!memcmp(once, skeleton, sizeof once) && drawn == 2, "the shadow pass moves nothing again");
    g_has_played = 0; sprint_pose(); memcpy(once, skeleton, sizeof once); render_hook(ped);
    check(!memcmp(once, skeleton, sizeof once), "another animation is not changed");
    reach_speed(RUNNING, 0, 0, 54, 4.55f);
    check(g_longer < 1.005f, "running has its own steps");
    g_steps = 0; reach_speed(SPRINTING, 0, 0, 54, 7.14f);
    check(g_longer < 1.005f, "the setting 0"); g_steps = 1;
    g_setting = 0.8f;
    expect("setting 0.8", reach_speed(RUNNING, 0, 0, 54, 4.55f), 5.71f * 0.8f);
    g_setting = 1.2f;
    expect("setting 1.2", reach_speed(SPRINTING, 0, 0, 54, 7.14f), 9.56f * 1.2f);
    g_setting = 1;
    player = NULL;
    V2 moved; float a, b; uint8_t c;
    clip = 3; play_hook(&moved, 0.02f, &moved, &a, &b, &c);
    check(fabsf(moved.x - 0.06f) < 1e-5f, "without a player");
    printf("%d failed\n", failed);
    return failed;
}
