#version 440
#extension GL_GOOGLE_include_directive : enable
#include "scene.glsl"

// Drops falling on a still pond that mirrors the trees and the sky.

const int kDrops = 3;
const float kPause = 3.4;

float ringsOf(vec2 place, float time, float which)
{
    float turn = time / (kPause * float(kDrops)) + which / float(kDrops);
    float age = fract(turn) * kPause * float(kDrops);
    vec2 at = vec2(0.10, -1.62) + 0.34 * (vec2(hash(vec2(floor(turn), which)), hash(vec2(which, floor(turn)))) - 0.5);
    float away = length(place - at);
    float front = age * 0.34;
    float packet = exp(-pow((away - front * 0.72) * (3.0 / (0.5 + age * 0.26)), 2.0));
    float fading = exp(-age * 0.30) * smoothstep(0.0, 0.25, age) / (0.6 + away);
    return sin((away - front) * 24.0) * packet * fading * 0.017;
}

float water(vec2 place, float time)
{
    float height = 0.0045 * noise(place * 2.6 + time * 0.12) + 0.0012 * noise(place * 8.0 - time * 0.2);
    for (int i = 0; i < kDrops; i++)
        height += ringsOf(place, time, float(i));
    return height;
}

// Trees out of focus with the sky between them.
vec3 surroundings(vec3 look)
{
    vec2 place = look.xz / (look.y + 0.35);
    float leaves = clouds(place * 2.1 + 3.0);
    float open = smoothstep(0.36, 0.66, leaves + 0.42 * (look.y - 0.55));
    vec3 wood = mix(vec3(0.010, 0.055, 0.040), vec3(0.06, 0.24, 0.13), smoothstep(0.25, 0.60, clouds(place * 5.0)));
    return mix(wood, vec3(0.74, 0.95, 0.84), open);
}

vec3 scene(vec2 point, float time)
{
    vec3 look = normalize(vec3(point.x, point.y - 0.80, -1.15));
    vec2 place = look.xz / -look.y;
    float here = water(place, time);
    vec2 slope = vec2(water(place + vec2(0.012, 0.0), time), water(place + vec2(0.0, 0.012), time)) - here;
    vec3 normal = normalize(vec3(-slope.x / 0.012, 1.0, -slope.y / 0.012));

    vec3 mirrored = reflect(look, normal);
    mirrored.y = abs(mirrored.y);
    float grazing = pow(1.0 - max(dot(-look, normal), 0.0), 3.0);
    vec3 bed = mix(vec3(0.010, 0.070, 0.055), vec3(0.03, 0.15, 0.10), clouds(place * 3.0 + normal.xz * 2.0));
    vec3 color = mix(bed, surroundings(mirrored), 0.20 + 0.80 * grazing);

    float glint = pow(max(dot(mirrored, normalize(vec3(-0.25, 0.86, -0.75))), 0.0), 70.0);
    return film((color + vec3(0.85, 1.0, 0.92) * 0.55 * glint) * 1.75);
}
