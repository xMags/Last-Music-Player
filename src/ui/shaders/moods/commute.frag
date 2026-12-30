#version 440
#extension GL_GOOGLE_include_directive : enable
#include "scene.glsl"

// City lights out of focus, going by a window at night.

// A lamp as a lens draws it out of focus: an even disc with a brighter rim.
float lamp(float distance, float size, float softness)
{
    float disc = smoothstep(size, size - softness, distance);
    float rim = smoothstep(size - 0.05, size - 0.012, distance) * disc;
    return 0.62 * disc + 0.55 * rim;
}

vec3 lampColor(float pick)
{
    if (pick < 0.60)
        return vec3(1.0, 0.62, 0.22);
    if (pick < 0.73)
        return vec3(1.0, 0.20, 0.12);
    if (pick < 0.90)
        return vec3(0.80, 0.90, 1.0);
    return vec3(0.22, 0.86, 0.66);
}

vec3 lampsAt(vec2 point, float time, float layer)
{
    float scale = 5.6 - layer * 1.15;
    vec2 place = point * scale;
    place.x += time * (0.10 + layer * 0.15) + layer * 5.3;
    place.y += layer * 0.37;

    // A lamp may reach into the cells beside its own.
    vec3 light = vec3(0.0);
    for (int x = -1; x <= 1; x++) {
        for (int y = -1; y <= 1; y++) {
            vec2 cell = floor(place) + vec2(float(x), float(y));
            float pick = hash(cell + layer * 13.7);
            vec2 centre = cell + 0.5 + 0.8 * (vec2(hash(cell + 3.1), hash(cell + 8.4)) - 0.5);
            float street = exp(-pow((centre.y - layer * 0.37) / scale * 3.0 + 0.22, 2.0) * 1.6);
            float size = 0.16 + 0.20 * hash(cell + 5.2);
            float bright = step(0.34, pick) * street * (0.35 + 0.95 * hash(cell + 21.0));
            light += lampColor(fract(pick * 7.13)) * bright * lamp(length(place - centre), size, 0.02 + layer * 0.02);
        }
    }
    return light * (0.62 - layer * 0.10);
}

vec3 scene(vec2 point, float time)
{
    vec3 color = mix(vec3(0.010, 0.016, 0.045), vec3(0.055, 0.12, 0.27), smoothstep(-0.25, 0.65, point.y));
    color += vec3(0.75, 0.30, 0.10) * 0.24 * exp(-pow((point.y + 0.10) * 4.0, 2.0));
    for (int i = 0; i < 4; i++)
        color += lampsAt(point, time, float(i));

    // Dust and the room on the glass.
    color *= 0.90 + 0.22 * clouds(point * 2.2 + 4.0);
    color += vec3(0.05, 0.07, 0.10) * smoothstep(0.55, 0.0, abs(point.x + 0.55 * point.y - 0.32));
    return film(color * 1.5);
}
