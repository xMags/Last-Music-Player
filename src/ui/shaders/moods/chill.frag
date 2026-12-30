#version 440
#extension GL_GOOGLE_include_directive : enable
#include "scene.glsl"

// The sun going down over the sea, whose waves mirror the sky.

const vec3 kSun = normalize(vec3(0.06, 0.105, -1.0));

vec3 sky(vec3 look, float time)
{
    float up = max(look.y, 0.0);
    vec3 color = mix(vec3(1.0, 0.50, 0.20), vec3(0.92, 0.36, 0.32), smoothstep(0.0, 0.16, up));
    color = mix(color, vec3(0.40, 0.31, 0.50), smoothstep(0.10, 0.36, up));
    color = mix(color, vec3(0.09, 0.21, 0.40), smoothstep(0.28, 0.72, up));

    float toSun = max(dot(look, kSun), 0.0);
    color += vec3(1.0, 0.52, 0.20) * (0.30 * pow(toSun, 10.0) + 0.55 * pow(toSun, 120.0));
    return color + vec3(2.6, 2.0, 1.1) * smoothstep(0.9972, 0.9980, toSun);
}

vec3 withClouds(vec3 color, vec3 look, float time)
{
    vec2 place = look.xz / (look.y + 0.10) * vec2(0.8, 1.3) + vec2(time * 0.012, 3.0);
    float thick = clouds(place);
    float cover = smoothstep(0.44, 0.72, thick) * smoothstep(0.03, 0.16, look.y);
    float lit = clamp(0.5 + 3.0 * (thick - clouds(place + vec2(0.0, -0.16))), 0.0, 1.0);
    vec3 cloud = mix(vec3(0.36, 0.22, 0.34), vec3(1.15, 0.56, 0.36), lit);
    return mix(color, cloud, 0.78 * cover);
}

float waves(vec2 place, float time)
{
    float swell = noise(place * vec2(0.55, 1.1) + vec2(time * 0.10, time * 0.42));
    float chop = noise(place * vec2(1.7, 3.1) - vec2(time * 0.25, -time * 0.55));
    float ripple = noise(place * vec2(5.2, 8.4) + vec2(time * 0.4, time * 0.9));
    return 0.60 * swell + 0.26 * chop + 0.075 * ripple;
}

vec3 sea(vec3 look, float time)
{
    float far = 1.0 / max(-look.y, 0.004);
    vec2 place = look.xz * far;
    float here = waves(place, time);
    vec2 slope = vec2(waves(place + vec2(0.05, 0.0), time), waves(place + vec2(0.0, 0.05), time)) - here;
    slope *= 5.2 / (1.0 + far * 0.10);

    vec3 normal = normalize(vec3(-slope.x, 1.0, -slope.y));
    vec3 mirrored = reflect(look, normal);
    mirrored.y = abs(mirrored.y);

    float grazing = pow(1.0 - max(dot(-look, normal), 0.0), 4.0);
    vec3 deep = vec3(0.012, 0.075, 0.115) + vec3(0.02, 0.09, 0.10) * here;
    vec3 color = mix(deep, sky(mirrored, time) * 0.85, 0.05 + 0.90 * grazing);
    return color + vec3(1.5, 0.78, 0.34) * pow(max(dot(mirrored, kSun), 0.0), 160.0) * 0.9;
}

vec3 scene(vec2 point, float time)
{
    vec3 look = normalize(vec3(point.x, point.y - 0.02, -1.1));
    vec3 above = withClouds(sky(look, time), look, time);
    vec3 below = sea(look, time);
    float haze = exp(-abs(look.y) * 42.0);
    vec3 color = mix(below, above, smoothstep(-0.0025, 0.0025, look.y));
    return film(mix(color, vec3(1.0, 0.52, 0.30), 0.30 * haze) * 1.35);
}
