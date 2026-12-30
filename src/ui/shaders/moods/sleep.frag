#version 440
#extension GL_GOOGLE_include_directive : enable
#include "scene.glsl"

// The moon over hills in mist, with thin clouds passing.

const vec2 kMoonAt = vec2(0.09, 0.25);
const float kMoonSize = 0.172;
const vec3 kSunlight = normalize(vec3(-0.62, 0.34, 0.62));

// How the ground of the moon rises: rims around craters of several sizes.
float craters(vec2 place)
{
    float height = 0.0;
    float scale = 2.4;
    for (int i = 0; i < 4; i++) {
        vec2 grid = place * scale + float(i) * 4.7;
        vec2 cell = floor(grid);
        float own = hash(cell);
        vec2 from = fract(grid) - 0.5 - 0.35 * (vec2(hash(cell + 2.0), hash(cell + 5.0)) - 0.5);
        float size = 0.12 + 0.20 * own;
        float away = length(from) / size;
        float bowl = smoothstep(1.0, 0.30, away);
        float rim = exp(-pow((away - 1.0) * 3.2, 2.0));
        height += (0.34 * rim - 0.42 * bowl) * step(0.62, hash(cell + 11.0)) * size / scale;
        scale *= 1.85;
    }
    return height;
}

vec3 moon(vec2 from)
{
    vec3 normal = vec3(from, sqrt(max(1.0 - dot(from, from), 0.0)));
    vec2 place = from * (1.0 + 0.35 * dot(from, from));
    float here = craters(place);
    vec2 slope = vec2(craters(place + vec2(0.012, 0.0)), craters(place + vec2(0.0, 0.012))) - here;
    vec3 ground = normalize(normal - vec3(slope / 0.012 * 0.42, 0.0));

    float lit = smoothstep(-0.02, 0.55, dot(ground, kSunlight));
    float plains = smoothstep(0.40, 0.60, clouds(place * 1.5 + 2.2));
    vec3 dust = mix(vec3(1.0, 0.95, 0.85), vec3(0.50, 0.49, 0.50), plains * 0.85) * (0.86 + 0.28 * clouds(place * 9.0));
    return dust * (lit * 1.55 + 0.012);
}

vec3 stars(vec2 point, float time, float scale)
{
    vec2 place = point * scale;
    vec2 cell = floor(place);
    float own = hash(cell + scale);
    vec2 from = fract(place) - 0.5 - 0.7 * (vec2(hash(cell + 1.0), hash(cell + 4.0)) - 0.5);
    float bright = pow(fract(own * 31.0), 5.0);
    float twinkle = 0.75 + 0.25 * sin(time * (0.5 + own) + own * 80.0);
    vec3 color = mix(vec3(0.70, 0.82, 1.0), vec3(1.0, 0.88, 0.74), fract(own * 7.0));
    return color * step(0.62, own) * (0.10 + bright) * twinkle * exp(-dot(from, from) * 260.0);
}

vec3 scene(vec2 point, float time)
{
    vec2 fromMoon = point - kMoonAt;
    float away = length(fromMoon);
    vec3 color = mix(vec3(0.075, 0.105, 0.23), vec3(0.008, 0.014, 0.050), smoothstep(-0.25, 0.60, point.y));
    float outside = smoothstep(kMoonSize * 0.99, kMoonSize * 1.02, away);
    color += (stars(point, time, 15.0) + stars(point, time, 27.0)) * 1.1 * outside * smoothstep(-0.12, 0.10, point.y);
    color += vec3(0.42, 0.50, 0.80) * 0.34 * exp(-away * 4.6);
    color = mix(moon(fromMoon / kMoonSize), color, outside);

    // Clouds catch the moon's light, most of all beside it.
    float cloud = smoothstep(0.42, 0.78, clouds(point * vec2(1.7, 5.2) + vec2(time * 0.018, 1.4)));
    vec3 silver = vec3(0.065, 0.085, 0.16) + vec3(0.62, 0.66, 0.82) * 0.62 * exp(-away * 5.0);
    color = mix(color, silver, 0.72 * cloud);

    for (int i = 0; i < 4; i++) {
        float row = float(i);
        float ridge = -0.13 - row * 0.115
            + (0.15 + row * 0.01) * (clouds(vec2(point.x * (2.2 + row * 0.5) + row * 5.0, row)) - 0.4);
        float trees = 0.012 * row * noise(vec2(point.x * (90.0 - row * 14.0), row));
        vec3 hill = mix(vec3(0.085, 0.115, 0.22), vec3(0.006, 0.010, 0.024), row / 3.0);
        hill += vec3(0.15, 0.19, 0.33) * (0.85 - row * 0.20) * smoothstep(0.02, 0.16, ridge - point.y)
            * (0.55 + 0.7 * clouds(vec2(point.x * 2.2 + time * (0.012 + row * 0.006), row * 3.0)));
        color = mix(color, hill, smoothstep(0.003, -0.003, point.y - ridge - trees));
    }
    return film(color * 1.6);
}
