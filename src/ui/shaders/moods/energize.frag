#version 440
#extension GL_GOOGLE_include_directive : enable
#include "scene.glsl"

// Threads of light, drawn as by a long exposure.

// A bundle of threads along a slow curve: each has its own bend, and pulses run along it.
vec3 bundle(vec2 point, float time, float which)
{
    vec3 light = vec3(0.0);
    for (int i = 0; i < 9; i++) {
        float thread = float(i);
        float own = hash(vec2(thread, which + 2.0));
        float spread = (thread - 4.0) * 0.020 * (1.0 + 1.6 * sin(point.x * 2.3 + which * 2.1 + time * 0.10));
        float bend = 0.20 * sin(point.x * 2.6 + time * 0.30 + which * 1.9)
            + 0.07 * sin(point.x * (4.6 + own) - time * 0.45 + own * 5.0 + which);
        float away = abs(point.y - bend - spread - (which - 1.0) * 0.30);

        float pulse = 0.30 + 0.95 * pow(0.5 + 0.5 * sin(point.x * 4.5 - time * (1.2 + own) + own * 20.0), 3.0);
        vec3 color = mix(vec3(1.0, 0.07, 0.30), vec3(1.0, 0.46, 0.08), own);
        light += color * pulse * (0.0016 / (away * away * 6.0 + 0.0011) + 0.012 / (away + 0.05));
    }
    return light;
}

vec3 scene(vec2 point, float time)
{
    vec2 turned = mat2(0.80, -0.60, 0.60, 0.80) * point;
    vec3 color = mix(vec3(0.020, 0.002, 0.030), vec3(0.12, 0.006, 0.065), smoothstep(-0.7, 0.7, point.y));
    color += vec3(0.13, 0.012, 0.055) * clouds(turned * 2.4 + vec2(-time * 0.09, 0.0));
    for (int i = 0; i < 3; i++)
        color += bundle(turned, time, float(i)) * 0.52;
    return film(color * 1.15);
}
