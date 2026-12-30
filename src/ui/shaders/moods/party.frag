#version 440
#extension GL_GOOGLE_include_directive : enable
#include "scene.glsl"

// Stage lights through haze over a dancing crowd, with confetti in the air.

vec3 beamColor(float which)
{
    if (which < 0.5)
        return vec3(1.0, 0.10, 0.44);
    if (which < 1.5)
        return vec3(0.12, 0.46, 1.0);
    if (which < 2.5)
        return vec3(1.0, 0.58, 0.16);
    if (which < 3.5)
        return vec3(0.46, 0.16, 1.0);
    return vec3(0.06, 0.82, 0.72);
}

vec3 beams(vec2 point, float time)
{
    float haze = 0.35 + 1.25 * clouds(point * vec2(2.6, 2.0) + vec2(time * 0.07, -time * 0.03));
    vec3 light = vec3(0.0);
    for (int i = 0; i < 5; i++) {
        float which = float(i);
        vec2 from = point - vec2((which - 2.0) * 0.215, 0.60);
        float lean = 0.46 * sin(time * (0.24 + which * 0.04) + which * 1.9);
        float away = length(from);
        float off = atan(from.x, -from.y) - lean;
        float beam = exp(-pow(off * 13.0, 2.0)) + 0.22 * exp(-pow(off * 4.2, 2.0));
        beam *= smoothstep(0.02, -0.06, from.y) * (0.75 * exp(-away * 1.5) + 0.06 / (away + 0.05));
        light += beamColor(which) * beam * haze * 1.35;
        light += mix(beamColor(which), vec3(1.0), 0.6)
            * (0.0016 / (away * away + 0.0007) + 0.012 / (away + 0.03)) * 0.55;
    }
    return light;
}

// Heads and raised arms, near ones larger. Returns how much of the crowd covers the point.
float crowd(vec2 point, float time, float row)
{
    float scale = 6.4 - row * 1.5;
    float x = point.x * scale + row * 3.7;
    float covered = 0.0;
    for (int i = -1; i <= 1; i++) {
        float person = floor(x) + float(i);
        float own = hash(vec2(person, row));
        float bounce = 0.05 * abs(sin(time * 1.9 + own * 6.0));
        vec2 head = vec2(person + 0.5 + 0.3 * (own - 0.5), (-0.335 - row * 0.095) * scale + 0.35 * own + bounce);
        vec2 from = vec2(x, point.y * scale) - head;
        float soft = 0.03 + 0.03 * row;
        covered = max(covered, smoothstep(0.215 + soft, 0.215 - soft, length(from * vec2(1.15, 0.92))));
        // Neck, and shoulders that go down out of the picture.
        covered = max(covered, smoothstep(soft, -soft, max(abs(from.x) - 0.085, from.y)) * step(-0.5, from.y));
        vec2 shoulders = vec2(from.x, max(from.y + 0.86, 0.0));
        float body = length(shoulders * vec2(0.98, 0.80 + 0.5 * abs(from.x)));
        covered = max(covered, smoothstep(0.43 + soft, 0.43 - soft, body));

        float side = own > 0.5 ? 1.0 : -1.0;
        float reach = 0.92 * step(0.50, hash(vec2(person, row + 5.0)));
        float up = clamp(from.y + 0.42, 0.0, reach);
        float arm = abs(from.x - side * (0.36 + 0.09 * up * sin(time * 1.4 + own * 9.0) - 0.10 * up * up));
        float below = step(-0.90, from.y) * step(from.y + 0.42, reach);
        covered = max(covered, smoothstep(0.060 + soft, 0.060 - soft, arm) * below);
        // The hand, and an arm held down has none.
        float hand = length(vec2(arm, from.y + 0.42 - reach) * vec2(1.0, 0.75));
        covered = max(covered, smoothstep(0.082 + soft, 0.082 - soft, hand) * step(0.5, reach));
    }
    return covered;
}

vec3 confetti(vec2 point, float time, float layer)
{
    float scale = 8.0 - layer * 2.6;
    vec2 place = point * scale;
    place.y += time * (0.42 + layer * 0.16);
    place.x += 0.30 * sin(time * 0.6 + floor(place.y) * 2.0);
    vec2 cell = floor(place);
    float own = hash(cell + layer * 9.0);
    float angle = own * 6.3 + time * (own - 0.5) * 2.4;
    vec2 from = fract(place) - 0.5 - 0.5 * (vec2(hash(cell + 2.0), hash(cell + 6.0)) - 0.5);
    from = mat2(cos(angle), -sin(angle), sin(angle), cos(angle)) * from;
    // Paper turning in the air: it narrows, and flashes when it faces the light.
    float turning = sin(time * (1.4 + own) + own * 40.0);
    float soft = 0.02 + 0.035 * layer;
    float paper = smoothstep(0.10 + soft, 0.10 - soft, abs(from.x))
        * smoothstep(0.065 * abs(turning) + soft, 0.065 * abs(turning) - soft, abs(from.y));
    return beamColor(floor(fract(own * 17.0) * 5.0)) * paper * step(0.70, own) * (0.45 + 1.1 * pow(abs(turning), 4.0));
}

vec3 scene(vec2 point, float time)
{
    vec3 color = mix(vec3(0.035, 0.008, 0.085), vec3(0.085, 0.02, 0.17), smoothstep(-0.6, 0.6, point.y));
    vec3 light = beams(point, time);
    color += light;
    color += vec3(0.34, 0.10, 0.52) * 0.55 * exp(-pow((point.y + 0.30) * 4.0, 2.0));
    for (int i = 0; i < 3; i++) {
        float row = float(i);
        vec3 figure = vec3(0.075, 0.03, 0.13) * (1.0 - row * 0.40) + light * (0.10 - row * 0.03);
        color = mix(color, figure, crowd(point, time, row));
    }
    color += confetti(point, time, 0.0) + confetti(point, time, 1.0) * 0.8;
    return film(color * 1.35);
}
