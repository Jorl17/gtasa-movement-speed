/* AppRecipes.MovementSpeed.asi 1.1.0: with Dynamic Locomotion, CJ runs and sprints as fast as in the default game, in GTA San
 * Andreas 1.0 US.
 *
 * Dynamic Locomotion moves CJ exactly as far as its recorded animations do, and those are slower than the ones of the game.
 * We play them faster while he runs or sprints. Walking, starting, stopping, turning and the choice of the animation keep the
 * time of the game.
 *
 * In a sprint, faster legs alone look like a machine. There we play the animation only a little faster and make his steps longer
 * (stride.h). We move the bones just before the game draws him.
 *
 * The settings are in AppRecipes.MovementSpeed.ini. Call AppRecipes_ReadSettings after changing it while the game runs.
 * AppRecipes.MovementSpeed.log contains the speeds that CJ reached. */

#include <windows.h>
#include "plugin_log.h"
#include "stride.h"
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#ifndef SPEED_TEST
#define GAME_PROCESS_CALL 0x53E981u /* in Idle: call CGame::Process */
#define PLAYER (*(uint8_t **)0xB7CD98u)
#define SPRINT_FACTOR 0x60A820u /* float __thiscall CPlayerPed::(int type): above 1 while the player taps the sprint button */
#define TIME_IN_MS (*(uint32_t *)0xB7CB84u)
#define PLAYER_RENDER 0x86D1B0u      /* CPlayerPed::Render in the virtual table */
#define ANIM_HIERARCHY 0x734A40u     /* void *__cdecl GetAnimHierarchyFromSkinClump(void *clump) */
#define BONE_INDEX 0x7C51A0u         /* int __cdecl RpHAnimIDGetIndex(void *hierarchy, int bone) */
#define BONE_MATRICES 0x7C5120u      /* Mat *__cdecl RpHAnimHierarchyGetMatrixArray(void *hierarchy) */
#endif

#define PED_CLUMP(ped) (*(void **)((ped) + 0x18))
#define HIERARCHY_BONES(hierarchy) (*(int *)((uint8_t *)(hierarchy) + 0x04))
#define PED_MATRIX(ped) (*(uint8_t **)((ped) + 0x14))
#define PED_PLAYER_DATA(ped) (*(void **)((ped) + 0x480))
#define PED_ANIMATION_GROUP(ped) (*(int *)((ped) + 0x4D4))

/* Dynamic Locomotion */
#define MOVEMENT "DynamicLocomotion.asi"
#define MOVEMENT_BUILD 0x6B126B4Fu
#define UPDATE_CALL 0x928Bu /* in OnPlayerAnimUpdated: call Locomotion::Update */
#define UPDATE 0x1D9D0u
#define PLAY_CALL 0x1DF0Au  /* in Locomotion::Update: call Locomotion::Play */
#define PLAY 0x1A1D0u

typedef enum { STANDING, WALKING, RUNNING, SPRINTING } Gait;
typedef struct {
    Gait gait;
    int style;
    int other[6];
    int aims_with; /* the kind of weapon he aims with, or 0 */
} Input;
_Static_assert(sizeof(Input) == 0x24, "the size that Locomotion::Update copies");
#define CROUCHING 1 /* Input.style */

typedef struct { float x, y; } V2;
typedef void(__cdecl *Function)(void);
typedef float(__attribute__((thiscall)) *GetSprintFactor)(uint8_t *ped, int type);
typedef void(__attribute__((thiscall)) *Update)(void *self, float seconds, const Input *input, float *heading, V2 *moved);
typedef void(__attribute__((thiscall)) *Play)(void *self, float seconds, V2 *moved, float *turned, float *other, uint8_t *ended);

static Update g_update;
static Play g_play;
static Input g_input;
static float g_setting = 1, g_factor = 1, g_clip_speed;
static float g_steps = 1;     /* the setting: how much of the extra speed of a sprint comes from longer steps, 0 to 1 */
static float g_steps_now;     /* 0 when he does not sprint */
static float g_longer = 1;    /* how many times longer his steps are */
static float g_seconds;       /* since the last frame that we drew */
static int g_has_played;      /* the animation was played in this frame */
static Stride g_stride;
static Mat g_legs_after[2 * LEG_BONES]; /* our last result, to move the bones once per frame */
typedef void(__fastcall *Render)(uint8_t *ped);
static Render g_render;
static char g_ini[MAX_PATH], g_log[MAX_PATH];

static void log_line(const char *format, ...) {
    va_list args;
    va_start(args, format);
    plugin_log_v(g_log, format, args);
    va_end(args);
}

/* The speeds of the default game in metres per second, from its animations. The groups are those of CJ in the animation table
 * of the game: his build and what he carries. With a large weapon he cannot sprint. */
static void default_speeds(int group, float *run, float *sprint) {
    static const float SPEEDS[][2] = {
        /* 54 */ {5.71f, 9.56f}, {3.94f, 7.78f}, {5.41f, 9.00f}, /* no large weapon: normal, fat, muscular */
        /* 57 */ {5.46f, 5.46f}, {3.94f, 3.94f}, {5.41f, 5.41f}, /* rocket launcher */
        /* 60 */ {5.98f, 5.98f}, {3.94f, 3.94f}, {5.41f, 5.41f}, /* rifle or shotgun */
        /* 63 */ {5.71f, 5.71f}, {3.94f, 3.94f}, {5.41f, 5.41f}, /* bat */
        /* 66 */ {5.98f, 5.98f}, {3.94f, 3.94f}, {5.41f, 5.41f}, /* chainsaw */
    };
    int i = group >= 54 && group <= 68 ? group - 54 : 0;
    *run = SPEEDS[i][0];
    *sprint = SPEEDS[i][1];
}

/* Return how much faster to play the animations. `clip` is the speed of the animation in m/s. Below 2 m/s he starts or stops,
 * and we leave that as it is. We never make him slower than Dynamic Locomotion does, unless the setting is below 1. */
static float factor_for(const Input *input, float clip, float run, float sprint, float setting) {
    if (input->gait < RUNNING || input->style == CROUCHING || input->aims_with || clip <= 2) return 1;
    float wanted = input->gait == SPRINTING ? sprint : run;
    /* The animations of running start at 4.2 m/s and those of sprinting at 6.2 m/s. Until then he still speeds up. */
    float steady = input->gait == SPRINTING ? 6.2f : 4.2f;
    float full = wanted * setting / (clip > steady ? clip : steady);
    float lowest = setting < 1 ? setting : 1;
    if (full < lowest) full = lowest;
    float t = clampf((clip - 2) / (steady - 2), 0, 1);
    return clampf(1 + (full - 1) * t, 0.5f, 2.5f);
}

/* Log the speed over the ground once he has kept the same gait for a second. */
static void log_speed(const uint8_t *ped, float seconds) {
    static float at[2], time;
    static Input last;
    static uint32_t start;
    static int logged;
    if (!PED_MATRIX(ped)) return;
    const float *position = (const float *)(PED_MATRIX(ped) + 0x30);
    if (time > 0 && last.gait == g_input.gait && last.aims_with == g_input.aims_with) {
        time += seconds;
        if (time < 1.5f) return;
        uint32_t passed = TIME_IN_MS - start;
        if (g_input.gait >= RUNNING && logged < 60 && passed) {
            logged++;
            log_line("%s: %.2f m/s over the ground in %.1f s, animation %.2f m/s played %.2f times as fast, group %d, style %d.",
                     g_input.gait == SPRINTING ? "Sprinting" : "Running",
                     hypotf(position[0] - at[0], position[1] - at[1]) * 1000 / (float)passed, (float)passed / 1000, g_clip_speed,
                     g_factor, PED_ANIMATION_GROUP(ped), g_input.style);
        }
    }
    last = g_input;
    time = 0.0001f;
    start = TIME_IN_MS;
    at[0] = position[0];
    at[1] = position[1];
}

static int find_bones(void *hierarchy, StrideBones *b) {
    static const int LEGS[2][LEG_BONES] = {{41, 42, 43, 44}, {51, 52, 53, 54}}, ARMS[2][SWING_BONES] = {{32, 33, 34, 35, 36}, {22, 23, 24, 25, 26}};
    int found = 1;
    b->spine = ((int(__cdecl *)(void *, int))BONE_INDEX)(hierarchy, 3);
    for (int i = 0; i < 2; i++) {
        for (int k = 0; k < LEG_BONES; k++) found &= (b->leg[i][k] = ((int(__cdecl *)(void *, int))BONE_INDEX)(hierarchy, LEGS[i][k])) >= 0;
        for (int k = 0; k < SWING_BONES; k++) found &= (b->arm[i][k] = ((int(__cdecl *)(void *, int))BONE_INDEX)(hierarchy, ARMS[i][k])) >= 0;
    }
    return found && b->spine >= 0;
}

static void lengthen_steps(uint8_t *ped) {
    StrideBones b;
    Mat legs[2 * LEG_BONES];
    void *hierarchy = PED_CLUMP(ped) ? ((void *(__cdecl *)(void *))ANIM_HIERARCHY)(PED_CLUMP(ped)) : NULL;
    Mat *bones = hierarchy ? ((Mat * (__cdecl *)(void *))BONE_MATRICES)(hierarchy) : NULL;
    if (!bones || !PED_MATRIX(ped) || !find_bones(hierarchy, &b)) return;
    for (int i = 0; i < 2 * LEG_BONES; i++) legs[i] = bones[b.leg[i / LEG_BONES][i % LEG_BONES]];
    /* The game draws him more than once per frame, for example for shadows. The bones still have our result then. */
    if (!memcmp(legs, g_legs_after, sizeof legs)) return;
    Vec forward = *(const Vec *)(PED_MATRIX(ped) + 0x10);
    forward.z = 0;
    stride_apply(bones, HIERARCHY_BONES(hierarchy), &b, v_unit(forward), g_longer, 0.25f * g_steps_now, &g_stride, g_seconds);
    g_seconds = 0;
    for (int i = 0; i < 2 * LEG_BONES; i++) g_legs_after[i] = bones[b.leg[i / LEG_BONES][i % LEG_BONES]];
}

static void __fastcall render_hook(uint8_t *ped) {
    if (ped == PLAYER) {
        if (g_has_played && g_longer > 1.005f) lengthen_steps(ped);
        else g_stride.started = 0;
    }
    g_render(ped);
}

static void __attribute__((thiscall)) update_hook(void *self, float seconds, const Input *input, float *heading, V2 *moved) {
    g_input = *input;
    g_update(self, seconds, input, heading, moved);
}

static void __attribute__((thiscall)) play_hook(void *self, float seconds, V2 *moved, float *turned, float *other, uint8_t *ended) {
    uint8_t *ped = PLAYER;
    if (!ped || !(seconds > 0)) { g_play(self, seconds, moved, turned, other, ended); return; }
    float run, sprint;
    default_speeds(PED_ANIMATION_GROUP(ped), &run, &sprint);
    /* In the default game, tapping the button makes him sprint up to 30 % faster than holding it. */
    if (g_input.gait == SPRINTING && PED_PLAYER_DATA(ped))
        sprint *= clampf(((GetSprintFactor)SPRINT_FACTOR)(ped, 0), 1, 1.3f);
    float wanted = factor_for(&g_input, g_clip_speed, run, sprint, g_setting);
    /* The factor goes down quicker than up, so he does not pass his final speed while he speeds up. */
    g_factor += (wanted - g_factor) * (1 - expf(-seconds / (wanted < g_factor ? 0.04f : 0.1f)));
    float steps = g_input.gait == SPRINTING && wanted > 1 ? g_steps : 0;
    g_steps_now += (steps - g_steps_now) * (1 - expf(-seconds / 0.12f));
    /* The recorded sprint has 4.1 steps per second, and more than 4.5 look unnatural. */
    float faster = g_factor > 1 ? powf(g_factor, 1 - 0.8f * g_steps_now) : g_factor;
    g_longer = g_factor / faster;
    g_play(self, seconds * faster, moved, turned, other, ended);
    g_clip_speed = hypotf(moved->x, moved->y) / (seconds * faster);
    moved->x *= g_longer;
    moved->y *= g_longer;
    g_has_played = 1;
    g_seconds += seconds;
    log_speed(ped, seconds);
}

__declspec(dllexport) void __cdecl AppRecipes_ReadSettings(void) {
    char text[32];
    GetPrivateProfileStringA("Speed", "RunAndSprint", "1", text, sizeof text, g_ini);
    g_setting = clampf((float)atof(text), 0.6f, 1.6f);
    GetPrivateProfileStringA("Speed", "LongerSteps", "1", text, sizeof text, g_ini);
    g_steps = clampf((float)atof(text), 0, 1);
}

/* Replace the target of the call instruction at `at`. Return the old target, or NULL if there is no call there. */
static void *replace_call(uint8_t *code, void *target) {
    DWORD protection;
    if (code[0] != 0xE8 || !VirtualProtect(code, 5, PAGE_EXECUTE_READWRITE, &protection)) return NULL;
    int32_t *offset = (int32_t *)(code + 1);
    void *old_target = code + 5 + *offset;
    *offset = (int32_t)((uint8_t *)target - (code + 5));
    VirtualProtect(code, 5, protection, &protection);
    FlushInstructionCache(GetCurrentProcess(), code, 5);
    return old_target;
}

static int calls(const uint8_t *module, uint32_t at, uint32_t target) {
    return module[at] == 0xE8 && at + 5 + *(const uint32_t *)(module + at + 1) == target;
}

static void install(uint8_t *module) {
    if (!module) { log_line("Dynamic Locomotion is not loaded: off."); return; }
    const IMAGE_NT_HEADERS32 *nt = (const IMAGE_NT_HEADERS32 *)(module + ((const IMAGE_DOS_HEADER *)module)->e_lfanew);
    if (nt->FileHeader.TimeDateStamp != MOVEMENT_BUILD || !calls(module, UPDATE_CALL, UPDATE) || !calls(module, PLAY_CALL, PLAY)) {
        log_line("Dynamic Locomotion is another build: off.");
        return;
    }
    g_update = (Update)(void *)(module + UPDATE);
    g_play = (Play)(void *)(module + PLAY);
    if (replace_call(module + UPDATE_CALL, (void *)update_hook) && replace_call(module + PLAY_CALL, (void *)play_hook))
        log_line("1.1.0 on: %.2f times the speed of the default game.", g_setting);
    else
        log_line("Could not change Dynamic Locomotion.");
}

#ifndef SPEED_TEST
static Function g_game_process;

static void hook_render(void) {
    DWORD protection;
    void **entry = (void **)PLAYER_RENDER;
    if (!g_play || !VirtualProtect(entry, sizeof *entry, PAGE_EXECUTE_READWRITE, &protection)) return;
    g_render = (Render)*entry;
    *entry = (void *)render_hook;
    VirtualProtect(entry, sizeof *entry, protection, &protection);
}

/* We install in the first frame, after every plugin has loaded. We replace Render one frame later, so ours is called before the
 * one of Weapon Reach, which moves the arm after us. */
static void game_process_hook(void) {
    static int frame;
    if (frame < 2 && ++frame == 1) install((uint8_t *)GetModuleHandleA(MOVEMENT));
    else if (frame == 2 && !g_render) hook_render();
    g_has_played = 0;
    g_game_process();
}

BOOL WINAPI DllMain(HINSTANCE self, DWORD reason, LPVOID reserved) {
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(self);
        DWORD n = GetModuleFileNameA(self, g_ini, MAX_PATH);
        char *dot = strrchr(g_ini, '.');
        if (!n || n >= MAX_PATH || !dot) return TRUE;
        strcpy(dot, ".ini");
        strcpy(g_log, g_ini);
        strcpy(strrchr(g_log, '.'), ".log");
        AppRecipes_ReadSettings();
        g_game_process = (Function)replace_call((uint8_t *)GAME_PROCESS_CALL, (void *)game_process_hook);
        if (!g_game_process) log_line("The call to CGame::Process is not where we expect it: off.");
    }
    return TRUE;
}
#endif
