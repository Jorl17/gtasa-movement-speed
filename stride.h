/* Longer steps for CJ's sprint. This file does not use the game, so the viewer runs the same code.
 *
 * We move each foot further from the hips in the direction he runs, by the same factor as his speed over the ground. A foot that
 * stands on the ground then still stays where it is. The knees follow, and the body goes down a little when a leg would
 * otherwise be too short. The arms swing less, by turning them towards their average position. */

#ifndef STRIDE_H
#define STRIDE_H

#include "reach.h"

enum { THIGH, CALF, FOOT, TOE, LEG_BONES };
enum { SWING_UPPER, SWING_FOREARM, SWING_HAND, SWING_FINGERS, SWING_TIPS, SWING_BONES };
typedef struct { /* where each bone is in the array of all bones */
    int leg[2][LEG_BONES], arm[2][SWING_BONES], spine;
} StrideBones;
typedef struct {
    int started;
    float drop;            /* of the whole body, in metres */
    Mat average[2][2];     /* of the upper arm against the spine and the forearm against the upper arm, only the axes */
} Stride;

#define LONGEST_LEG 0.985f
#define MOST_DROP 0.07f

static inline Vec without(Vec v, Vec axis) { return v_sub(v, v_scale(axis, v_dot(v, axis))); }

/* Turn `count` bones around `pivot`. */
static inline void turn_bones(Mat *all, const int *which, int count, Vec pivot, Vec axis, float angle) {
    for (int i = 0; i < count; i++) {
        Mat *m = &all[which[i]];
        turn_axes(m, axis, angle);
        m->pos = v_add(pivot, turn(v_sub(m->pos, pivot), axis, angle));
    }
}

/* Bend the leg so that the foot is at `target`. The foot keeps its direction. */
static inline void place_foot(Mat *all, const int *leg, Vec target) {
    Mat foot = all[leg[FOOT]], toe_on_foot = mat_to_inner(&all[leg[TOE]], &foot);
    Vec hip = all[leg[THIGH]].pos, knee = all[leg[CALF]].pos;
    float upper = v_length(v_sub(knee, hip)), lower = v_length(v_sub(foot.pos, knee));
    Vec reach = v_sub(target, hip), along = v_unit(reach);
    float distance = clampf(v_length(reach), fabsf(upper - lower) + 0.02f, (upper + lower) * LONGEST_LEG);
    Vec pole = without(v_sub(knee, v_scale(v_add(hip, foot.pos), 0.5f)), along);
    if (v_length(pole) < 1e-3f) pole = without(foot.y, along);
    float cosine = clampf((upper * upper + distance * distance - lower * lower) / (2 * upper * distance), -1, 1), angle;
    Vec new_knee = v_add(hip, v_add(v_scale(along, upper * cosine), v_scale(v_unit(pole), upper * sqrtf(1 - cosine * cosine))));
    Vec axis = turn_between(v_sub(knee, hip), v_sub(new_knee, hip), &angle);
    turn_bones(all, leg, 3, hip, axis, angle);
    foot.pos = v_add(hip, v_scale(along, distance));
    axis = turn_between(v_sub(all[leg[FOOT]].pos, new_knee), v_sub(foot.pos, new_knee), &angle);
    turn_bones(all, leg + CALF, 1, new_knee, axis, angle);
    all[leg[FOOT]] = foot;
    all[leg[TOE]] = mat_to_outer(&toe_on_foot, &foot);
}

static inline Mat only_axes(Mat m) { m.pos = (Vec){0, 0, 0}; return m; }
static inline void follow_average(Mat *average, const Mat *now, float part) {
    average->x = v_unit(v_mix(average->x, now->x, part));
    average->y = v_unit(without(v_mix(average->y, now->y, part), average->x));
    average->z = v_cross(average->x, average->y);
}
/* Turn an arm bone and what hangs on it towards its average direction against `base`. */
static inline void calm(Mat *all, const int *bones, int count, const Mat *base, Mat *average, float amount, float part) {
    Mat now = mat_to_inner(&all[bones[0]], base);
    now = only_axes(now);
    follow_average(average, &now, part);
    Mat wanted = mix_axes(&now, average, amount), was = only_axes(all[bones[0]]), base_axes = only_axes(*base);
    wanted = mat_to_outer(&wanted, &base_axes);
    float angle;
    Vec axis = turn_of(&was, &wanted, &angle);
    turn_bones(all, bones, count, all[bones[0]].pos, axis, angle);
}

/* `longer` is how many times longer the steps are, `calmer` is the part of the arm swing to take away, 0 to 1. `forward` is the
 * level direction he runs in. */
static inline void stride_apply(Mat *all, int count, const StrideBones *b, Vec forward, float longer, float calmer, Stride *s, float seconds) {
    Vec hips = v_scale(v_add(all[b->leg[0][THIGH]].pos, all[b->leg[1][THIGH]].pos), 0.5f), target[2];
    float needed = 0, lowest = 1e9f;
    for (int i = 0; i < 2; i++) {
        Vec foot = all[b->leg[i][FOOT]].pos;
        target[i] = v_add(foot, v_scale(forward, v_dot(v_sub(foot, hips), forward) * (longer - 1)));
        if (foot.z < lowest) lowest = foot.z;
    }
    for (int i = 0; i < 2; i++) {
        const int *leg = b->leg[i];
        Vec hip = all[leg[THIGH]].pos, knee = all[leg[CALF]].pos, foot = all[leg[FOOT]].pos;
        float length = (v_length(v_sub(knee, hip)) + v_length(v_sub(foot, knee))) * LONGEST_LEG;
        float level = hypotf(target[i].x - hip.x, target[i].y - hip.y), height = hip.z - target[i].z;
        if (foot.z > lowest + 0.02f) continue; /* only the foot on the ground must not move */
        float drop = height - (level < length ? sqrtf(length * length - level * level) : 0);
        if (drop > needed) needed = drop;
    }
    if (!s->started) s->drop = 0;
    s->drop += (clampf(needed, 0, MOST_DROP) - s->drop) * (1 - expf(-seconds / 0.05f));
    for (int i = 0; i < count; i++) all[i].pos.z -= s->drop;
    for (int i = 0; i < 2; i++) {
        /* The body went down, and the feet stay at their height. */
        place_foot(all, b->leg[i], target[i]);
    }
    float part = s->started ? 1 - expf(-seconds / 0.4f) : 1;
    for (int i = 0; i < 2; i++) {
        const int *arm = b->arm[i];
        calm(all, arm, SWING_BONES, &all[b->spine], &s->average[i][0], calmer, part);
        calm(all, arm + SWING_FOREARM, SWING_BONES - SWING_FOREARM, &all[arm[SWING_UPPER]], &s->average[i][1], calmer, part);
    }
    s->started = 1;
}

#endif
