#version 440
#extension GL_GOOGLE_include_directive : enable
#include "scene.glsl"

// Rain on a window at blue hour. Each drop is a lens that shows the street upside down.

// The street behind the glass: `blur` is how far out of focus it is.
vec3 street(vec2 point, float blur)
{
    vec3 color = mix(vec3(0.045, 0.075, 0.13), vec3(0.21, 0.33, 0.47), smoothstep(-0.55, 0.65, point.y));
    float roofs = 0.06 + 0.20 * noise(vec2(point.x * 6.0, 3.0));
    color = mix(color, vec3(0.030, 0.050, 0.085), 0.65 * smoothstep(0.05 + blur, -0.05 - blur, point.y - roofs));
    for (int i = 0; i < 9; i++) {
        float which = float(i);
        vec2 at = vec2(fract(which * 0.618) - 0.5, -0.02 - 0.30 * fract(which * 0.37 + 0.2)) * vec2(1.25, 1.0);
        float size = 0.022 + blur * (0.55 + 0.4 * fract(which * 0.73));
        float disc = smoothstep(size, size * 0.62, length(point - at));
        vec3 lamp = which < 5.0 ? vec3(1.0, 0.52, 0.18) : which < 7.0 ? vec3(0.95, 0.16, 0.10) : vec3(0.62, 0.80, 1.0);
        color += lamp * disc * (0.30 + 0.20 * fract(which * 0.91)) * (0.05 + 0.05 / size) * 0.55;
    }
    return color;
}

// Adds a round drop at `from` to the lens: which way it bends the view (xy) and its cover (z).
vec3 dropAt(vec2 from, float size)
{
    float away = length(from) / size;
    return vec3(from / size, 1.0) * smoothstep(1.0, 0.78, away);
}

vec3 stillDrops(vec2 point, float time, float scale)
{
    vec2 place = point * scale;
    vec2 cell = floor(place);
    float own = hash(cell + scale);
    vec2 from = fract(place) - 0.5 - 0.55 * (vec2(hash(cell + 1.0), hash(cell + 2.0)) - 0.5);
    // Comes, sits, and dries up.
    float life = fract(time * 0.025 + own * 13.0);
    float size = (0.10 + 0.17 * own) * smoothstep(0.0, 0.06, life) * smoothstep(1.0, 0.75, life);
    from.y *= 0.88;
    return dropAt(from, max(size, 1e-3)) * step(0.42, hash(cell + 7.0));
}

vec3 runningDrops(vec2 point, float time, float scale)
{
    vec2 grid = vec2(scale, scale * 0.30);
    vec2 place = point * grid;
    float lane = floor(place.x);
    float own = hash(vec2(lane, scale));
    place.y += time * (0.035 + 0.05 * own) + own * 9.0;
    vec2 cell = vec2(lane, floor(place.y));
    float turn = hash(cell + 3.0);
    vec2 f = fract(place);

    // It hesitates, then runs on.
    float phase = time * (0.10 + 0.10 * turn) + turn * 6.3;
    float at = 0.45 - 0.30 * sin(phase + 0.6 * sin(phase));
    float path = 0.5 + 0.22 * (turn - 0.5) + 0.08 * sin(place.y * 7.0 + own * 9.0);
    vec2 from = (f - vec2(path, at)) / grid;
    float size = (0.20 + 0.12 * turn) / scale;
    vec3 lens = dropAt(from * vec2(1.0, from.y > 0.0 ? 0.62 : 0.95), size);

    // Beads left along the way it came.
    float bead = fract(f.y * 9.0) - 0.5;
    vec2 fromBead = vec2(from.x, bead / 9.0 / grid.y);
    float left = smoothstep(at, at + 0.06, f.y) * smoothstep(1.0, 0.70, f.y);
    lens += dropAt(fromBead, size * 0.42 * left + 1e-4) * left * (1.0 - lens.z);
    return lens * step(0.38, own);
}

vec3 scene(vec2 point, float time)
{
    vec3 lens = runningDrops(point, time, 6.0);
    lens += runningDrops(point + 0.37, time, 9.5) * (1.0 - lens.z);
    lens += stillDrops(point, time, 11.0) * (1.0 - lens.z);
    lens += stillDrops(point + 0.21, time, 23.0) * (1.0 - lens.z);

    vec3 misted = street(point, 0.085) + 0.035 * clouds(point * 3.0);
    vec3 seen = street(point * 0.4 - lens.xy * 0.42 + vec2(0.0, -0.02), 0.014);
    float rim = smoothstep(0.55, 1.0, length(lens.xy));
    seen = seen * (1.25 - 0.75 * rim * step(0.0, lens.y)) + 0.05;
    seen += vec3(0.8, 0.9, 1.0) * 0.55 * smoothstep(0.30, 0.10, length(lens.xy - vec2(-0.34, 0.42)));
    return film(mix(misted, seen, lens.z) * 1.9);
}
