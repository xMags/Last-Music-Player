#version 440
#extension GL_GOOGLE_include_directive : enable
#include "scene.glsl"

// Running down a stadium's track under its floodlights.

const float kHorizon = 0.10;

vec3 floodlight(vec2 from)
{
    float away = length(from);
    vec3 light = vec3(0.86, 0.93, 1.0) * (0.0042 / (away * away + 0.0016) + 0.040 / (away + 0.08));
    light += vec3(0.55, 0.72, 1.0) * 0.16 * exp(-abs(from.y) * 70.0) * exp(-abs(from.x) * 5.0);
    return light;
}

vec3 stadium(vec2 point, float time)
{
    vec3 color = mix(vec3(0.055, 0.115, 0.22), vec3(0.008, 0.018, 0.055), smoothstep(kHorizon, 0.65, point.y));
    float mist = 0.55 + 0.9 * clouds(point * 2.2 + vec2(time * 0.03, 0.0));
    float top = kHorizon + 0.085 + 0.055 * point.x * point.x * 4.0;
    float stand = smoothstep(0.004, -0.004, point.y - top);
    float people = pow(noise(point * vec2(170.0, 130.0)), 3.0);
    color = mix(color, vec3(0.012, 0.020, 0.040)
        + vec3(0.10, 0.12, 0.17) * people * smoothstep(kHorizon, top, point.y), stand);
    for (int i = 0; i < 2; i++) {
        float side = float(i) * 2.0 - 1.0;
        vec2 mast = point - vec2(side * 0.335, 0.455);
        float pole = smoothstep(0.007, 0.004, abs(mast.x)) * step(mast.y, 0.0) * step(top, point.y);
        color = mix(color, vec3(0.01, 0.014, 0.026), pole);
        for (int k = 0; k < 3; k++)
            color += floodlight(mast - vec2((float(k) - 1.0) * 0.052, 0.0)) * 0.36 * mist;
    }
    return color;
}

vec3 track(vec2 point, float time)
{
    float below = kHorizon - point.y;
    float far = 0.34 / (below + 0.003);
    float along = far + time * 1.5;
    float across = point.x * far + 0.018 * far * far * 0.4;

    // Rubber grain, drawn out by the speed.
    float grain = noise(vec2(across * 70.0, along * 9.0)) * 0.6 + noise(vec2(across * 24.0, along * 3.0)) * 0.4;
    float fine = 1.0 / (1.0 + far * 0.45);
    vec3 color = vec3(0.40, 0.060, 0.035) * (1.0 + (grain - 0.5) * 0.95 * fine);
    color *= 0.86 + 0.28 * clouds(vec2(across * 1.3, along * 0.35));

    float toLine = abs(fract(across * 1.55 + 0.5) - 0.5) / 1.55;
    float width = 0.024;
    float line = smoothstep(width + 0.0035 * far, width - 0.0035 * far, toLine);
    color = mix(color, vec3(0.86, 0.88, 0.92) * (0.90 + 0.25 * (grain - 0.5)), line * 0.92);

    // The floodlights shine on it, most at a low angle.
    float sheen = exp(-pow((abs(point.x) - 0.20 - 0.10 * below) * 5.0, 2.0)) * exp(-below * 3.4);
    color *= 0.30 + 1.05 * exp(-below * 1.1);
    color += vec3(0.66, 0.78, 1.0) * 0.42 * sheen * (0.62 + 0.8 * (grain - 0.3) * fine);
    return mix(color, vec3(0.10, 0.15, 0.25), exp(-below * 26.0) * 0.85);
}

vec3 scene(vec2 point, float time)
{
    // The step of the runner.
    point.y += 0.0045 * sin(time * 5.0);
    vec3 color = point.y > kHorizon ? stadium(point, time) : track(point, time);
    return film(color * 1.7);
}
