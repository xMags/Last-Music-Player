#version 440
#extension GL_GOOGLE_include_directive : enable
#include "scene.glsl"

// A neon grid running to mountains and a setting sun, mirrored in the floor.

const float kHorizon = -0.04;
const vec2 kSunAt = vec2(0.0, 0.13);
const float kSunSize = 0.215;

float mountains(float x)
{
    float side = smoothstep(0.02, 0.50, abs(x));
    return kHorizon + side * (0.05 + 0.20 * clouds(vec2(x * 4.5 + 3.0, 1.0)));
}

vec3 skyAt(vec2 point)
{
    vec3 color = mix(vec3(0.78, 0.10, 0.50), vec3(0.20, 0.035, 0.36), smoothstep(-0.04, 0.24, point.y));
    color = mix(color, vec3(0.012, 0.008, 0.06), smoothstep(0.14, 0.62, point.y));

    float away = length(point - kSunAt);
    color += vec3(1.0, 0.16, 0.46) * 0.42 * exp(-max(away - kSunSize, 0.0) * 7.5);
    float across = (point.y - kSunAt.y) / kSunSize;
    float slits = smoothstep(-0.16, 0.16, sin((point.y - 0.01) * 145.0) + 0.55 + across * 2.0);
    vec3 disc = mix(vec3(1.0, 0.06, 0.42), vec3(1.6, 0.92, 0.24), smoothstep(-0.8, 0.8, across));
    return mix(color, disc * 1.5, smoothstep(kSunSize, kSunSize - 0.006, away) * slits);
}

vec3 withStars(vec3 color, vec2 point, float time)
{
    vec2 place = point * 34.0;
    float own = hash(floor(place));
    float dot = smoothstep(0.13, 0.0, length(fract(place) - 0.5));
    float twinkle = 0.55 + 0.45 * sin(time * 0.9 + own * 90.0);
    return color + vec3(0.9, 0.85, 1.0) * step(0.95, own) * dot * twinkle * smoothstep(0.16, 0.45, point.y);
}

vec3 floorAt(vec2 point, float time)
{
    float below = kHorizon - point.y;
    float far = 0.20 / (below + 0.004);
    vec2 cell = vec2(point.x * far * 2.1, far * 1.5 + time * 0.42);
    vec2 toLine = abs(fract(cell + 0.5) - 0.5);
    vec2 width = vec2(0.012 + far * 0.0055, 0.014 + far * far * 0.0035);
    vec2 line = smoothstep(width * 1.4, width * 0.3, toLine);
    vec2 glow = exp(-toLine / (width * 5.0 + 0.04));

    // The floor mirrors the sky, more so farther out, and shivers a little.
    float shiver = 0.012 * sin(point.y * 160.0 + time * 1.4) * (1.0 - exp(-below * 9.0));
    vec3 color = skyAt(vec2(point.x + shiver, 2.0 * kHorizon - point.y)) * 0.34 * exp(-below * 2.6);
    float near = 1.0 - exp(-below * 26.0);
    vec3 neon = vec3(0.16, 0.78, 1.0);
    color += neon * max(line.x, line.y) * 1.25 * near + neon * (glow.x + glow.y) * 0.17 * near;
    return color + vec3(1.0, 0.20, 0.70) * 0.9 * exp(-below * 46.0);
}

vec3 scene(vec2 point, float time)
{
    if (point.y < kHorizon)
        return film(floorAt(point, time) * 1.35);

    vec3 color = withStars(skyAt(point), point, time);
    float ridge = mountains(point.x);
    float relief = clouds(vec2(point.x * 11.0, point.y * 9.0));
    vec3 rock = mix(vec3(0.05, 0.015, 0.12), vec3(0.26, 0.04, 0.34), relief)
        + vec3(0.7, 0.1, 0.5) * 0.35 * exp(-(point.y - kHorizon) * 26.0);
    color = mix(color, rock, smoothstep(0.004, -0.004, point.y - ridge));
    color += vec3(1.0, 0.35, 0.75) * 0.40 * exp(-abs(point.y - ridge) * 170.0);
    return film(color * 1.35);
}
