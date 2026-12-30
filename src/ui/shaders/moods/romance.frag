#version 440
#extension GL_GOOGLE_include_directive : enable
#include "scene.glsl"

// Candlelight out of focus, through a lens that turns every light into a heart.

// Distance to a heart about one unit tall, less than 0 inside it.
float heart(vec2 p)
{
    p.y += 0.5;
    p.x = abs(p.x);
    if (p.x + p.y > 1.0)
        return length(p - vec2(0.25, 0.75)) - 0.35355;
    vec2 tip = p - vec2(0.0, 1.0);
    vec2 side = p - 0.5 * max(p.x + p.y, 0.0);
    return sqrt(min(dot(tip, tip), dot(side, side))) * sign(p.x - p.y);
}

vec3 heartsAt(vec2 point, float time, float layer)
{
    float scale = 5.4 - layer * 1.5;
    vec2 place = point * scale;
    place.y -= time * (0.045 + layer * 0.03);
    place.x += layer * 4.1;

    vec3 light = vec3(0.0);
    for (int x = -1; x <= 1; x++) {
        for (int y = -1; y <= 1; y++) {
            vec2 cell = floor(place) + vec2(float(x), float(y));
            float own = hash(cell + layer * 7.0);
            vec2 centre = cell + 0.5 + 0.7 * (vec2(hash(cell + 1.7), hash(cell + 9.2)) - 0.5);
            centre.x += 0.10 * sin(time * 0.35 + own * 20.0);
            float size = 0.34 + 0.34 * hash(cell + 4.0);
            float edge = heart((place - centre) / size) * size;
            float soft = 0.020 + 0.022 * layer;
            float shape = smoothstep(soft, -soft, edge);
            float rim = shape * smoothstep(-0.075, -0.012, edge);
            float flicker = 0.80 + 0.20 * sin(time * (0.7 + own) + own * 50.0);
            vec3 color = mix(vec3(1.0, 0.10, 0.20), vec3(1.0, 0.52, 0.26), fract(own * 5.7));
            light += color * step(0.52, own) * flicker * (0.34 * shape + 0.40 * rim) * (0.45 + 0.9 * fract(own * 11.0));
        }
    }
    return light * (1.0 - layer * 0.18);
}

vec3 scene(vec2 point, float time)
{
    vec3 color = mix(vec3(0.10, 0.004, 0.028), vec3(0.42, 0.035, 0.085),
        smoothstep(-0.7, 0.7, point.y + 0.35 * point.x));
    color += vec3(1.0, 0.34, 0.16) * 0.62 * exp(-length(point - vec2(0.24, 0.34)) * 2.8);
    color += vec3(0.85, 0.10, 0.20) * 0.30 * exp(-length(point - vec2(-0.34, -0.12)) * 3.2);
    color *= 0.82 + 0.40 * clouds(point * 1.7 + time * 0.02);
    for (int i = 0; i < 3; i++)
        color += heartsAt(point, time, float(i));
    return film(color * 1.5);
}
