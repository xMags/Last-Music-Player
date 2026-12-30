#version 440
#extension GL_GOOGLE_include_directive : enable
#include "scene.glsl"

// Northern lights in the colour of the mood: for one without a scene of its own.

vec3 scene(vec2 point, float time)
{
    vec3 color = mix(vec3(0.030, 0.045, 0.10), vec3(0.006, 0.009, 0.034), smoothstep(-0.3, 0.6, point.y));
    vec2 place = point * 24.0;
    float own = hash(floor(place));
    vec2 off = fract(place) - 0.5;
    float twinkle = 0.4 + 0.3 * sin(time * 0.7 + own * 70.0);
    color += vec3(0.8, 0.88, 1.0) * step(0.90, own) * exp(-dot(off, off) * 200.0) * twinkle;

    for (int i = 0; i < 4; i++) {
        float which = float(i);
        float sway = 0.16 * sin(point.x * 2.4 + time * 0.10 + which * 1.7)
            + 0.24 * (clouds(vec2(point.x * 1.6 + time * 0.035, which * 4.0)) - 0.5);
        float foot = -0.20 + which * 0.13 + sway;
        float up = point.y - foot;
        float rays = 0.35 + 1.10 * noise(vec2(point.x * 26.0 + sway * 40.0 + time * 0.16, which * 9.0))
            * noise(vec2(point.x * 7.0 - time * 0.08, which));
        float curtain = smoothstep(-0.03, 0.06, up) * exp(-max(up, 0.0) * (4.2 + which));
        vec3 dye = mix(tint.rgb * 1.7 + 0.05, tint.gbr * 0.9 + 0.12, smoothstep(0.0, 0.42, up));
        color += dye * curtain * rays * (0.95 - which * 0.14);
    }

    float ridge = -0.34 + 0.16 * (clouds(vec2(point.x * 2.6 + 8.0, 2.0)) - 0.4);
    float trees = 0.010 * noise(vec2(point.x * 80.0, 1.0));
    color = mix(color, vec3(0.006, 0.010, 0.020), smoothstep(0.003, -0.003, point.y - ridge - trees));
    return film(color * 1.9);
}
