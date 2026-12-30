#version 440
#extension GL_GOOGLE_include_directive : enable
#include "scene.glsl"

// Morning sun over a sea of clouds.

const vec3 kSun = normalize(vec3(0.05, 0.25, -1.0));
const float kEye = 1.15;
const int kSteps = 34;
const int kRefinements = 5;

// Round tops with creases between them.
float puffs(vec2 p)
{
    return pow(abs(2.0 * noise(p) - 1.0) + 0.002, 0.72);
}

// How high the clouds stand at a place.
float cloudTop(vec2 place, float time)
{
    vec2 p = place + vec2(time * 0.05, -time * 0.035);
    float wide = noise(p * 0.42 + 3.0);
    float height = 0.52 * wide + 0.30 * puffs(p * 0.85) * (0.35 + wide);
    height += 0.135 * puffs(p * 1.9 + 5.0) + 0.062 * puffs(p * 4.1 + 9.0);
    return height + 0.030 * noise(p * 8.7 + 2.0) + 0.012 * noise(p * 19.0);
}

vec3 sky(vec3 look, float time)
{
    float up = max(look.y, 0.0);
    vec3 color = mix(vec3(1.35, 0.68, 0.26), vec3(0.72, 0.66, 0.68), smoothstep(0.0, 0.32, up));
    color = mix(color, vec3(0.10, 0.36, 0.80), smoothstep(0.20, 0.58, up));

    vec2 place = look.xz / (up + 0.12) * vec2(0.5, 1.5);
    float veil = smoothstep(0.42, 0.80, clouds(place + vec2(time * 0.01, 1.0))) * smoothstep(0.12, 0.34, up);
    color = mix(color, vec3(1.10, 0.90, 0.78), 0.50 * veil);

    float toSun = max(dot(look, kSun), 0.0);
    color += vec3(1.0, 0.58, 0.22) * (0.42 * pow(toSun, 8.0) + 0.8 * pow(toSun, 90.0));
    return color + vec3(4.0, 3.3, 2.1) * smoothstep(0.9970, 0.9984, toSun);
}

// How far along `look` the clouds begin; negative where only sky is.
float distanceToClouds(vec3 look, float time)
{
    float before = 0.0;
    float far = 0.30;
    for (int i = 0; i < kSteps; i++) {
        vec3 place = vec3(0.0, kEye, 0.0) + look * far;
        if (place.y < cloudTop(place.xz, time)) {
            for (int k = 0; k < kRefinements; k++) {
                float middle = 0.5 * (before + far);
                vec3 at = vec3(0.0, kEye, 0.0) + look * middle;
                if (at.y < cloudTop(at.xz, time))
                    far = middle;
                else
                    before = middle;
            }
            return far;
        }
        before = far;
        far += 0.06 + far * 0.115;
    }
    return -1.0;
}

vec3 cloudColor(vec3 place, vec3 look, float far, float time)
{
    float step = 0.03 + far * 0.012;
    float here = cloudTop(place.xz, time);
    vec2 slope = vec2(cloudTop(place.xz + vec2(step, 0.0), time), cloudTop(place.xz + vec2(0.0, step), time)) - here;
    vec3 normal = normalize(vec3(-slope.x, step * 0.85, -slope.y));

    // Light goes some way into a cloud, so the side away from the sun is never dark.
    float direct = clamp(0.40 + 0.60 * dot(normal, normalize(kSun + vec3(0.0, 0.30, 0.0))), 0.0, 1.0);
    float open = smoothstep(0.25, 0.95, here);
    vec3 color = mix(vec3(0.24, 0.30, 0.56), vec3(0.86, 0.66, 0.66), open);
    color = mix(color, vec3(2.10, 1.42, 0.86), direct * direct * (0.35 + 0.65 * open));
    float rim = pow(1.0 - max(dot(-look, normal), 0.0), 3.0);
    color += vec3(1.0, 0.60, 0.28) * 0.20 * rim * pow(max(dot(look, kSun), 0.0), 3.0);
    return mix(color, vec3(1.50, 0.86, 0.42), 1.0 - exp(-far * 0.075));
}

vec3 scene(vec2 point, float time)
{
    vec3 look = normalize(vec3(point.x, point.y - 0.02, -1.15));
    vec3 color = sky(look, time);
    float far = look.y < 0.0 ? distanceToClouds(look, time) : -1.0;
    if (far > 0.0) {
        vec3 place = vec3(0.0, kEye, 0.0) + look * far;
        color = mix(cloudColor(place, look, far, time), color, smoothstep(14.0, 24.0, far));
    }
    float flare = pow(max(dot(look, kSun), 0.0), 24.0);
    return film((color + vec3(1.0, 0.58, 0.24) * 0.30 * flare) * 1.35);
}
