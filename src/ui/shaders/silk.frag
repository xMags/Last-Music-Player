#version 440

// Folds of silk that slowly shift, in four colours of one look, dark at the foot where
// words stand on it. The corners are cut out here, so the card needs no layer.

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec4 deep;
    vec4 body;
    vec4 warm;
    vec4 light;
    vec2 itemSize;
    float cornerRadius;
    float seconds;
    float seed;
    float foot;
    float folds;
};

const vec3 kLamp = normalize(vec3(-0.55, 0.75, 0.62));
// How far apart the heights are read that give the cloth's slope, and how flat it lies.
const float kStep = 0.004;
const float kFlatness = 0.85;
// A power of nothing is undefined on some graphics cards, and drew black dots.
const float kAlmostNothing = 1e-4;
// The dark foot: from where, up from the bottom, to where it is darkest.
const float kFootTop = 0.50;
const float kFootEnd = 0.06;

// Fixed noise of one colour step, which hides the bands of a slow gradient.
float noise(vec2 pixel)
{
    return fract(52.9829189 * fract(dot(pixel, vec2(0.06711056, 0.00583715)))) - 0.5;
}

mat2 turned(float angle)
{
    const float c = cos(angle);
    const float s = sin(angle);
    return mat2(c, -s, s, c);
}

// From the deepest shade of the cloth (0) to its brightest (1).
vec3 shade(float brightness)
{
    vec3 color = mix(deep.rgb, body.rgb, smoothstep(0.0, 0.42, brightness));
    color = mix(color, warm.rgb, smoothstep(0.36, 0.76, brightness));
    return mix(color, light.rgb, smoothstep(0.74, 1.0, brightness));
}

// The height of the cloth: wide folds with fine ones on them.
float clothHeight(vec2 point, float time)
{
    vec2 p = turned(0.55 + seed * 0.37) * point;
    p.x += 0.20 * sin(p.y * 2.3 + time + seed) + 0.07 * sin(p.y * 5.1 - time * 1.3);
    p.y += 0.12 * sin(p.x * 3.1 - time * 0.8 + seed * 2.0);

    const float wide = sin(p.x * 6.2 + 1.3 * sin(p.y * 1.7 + time * 0.7) + seed);
    const float fine = sin(p.x * 13.0 + 2.1 * sin(p.y * 2.2 - time * 0.6) + seed * 3.0);
    return 0.105 * wide + 0.030 * fine * (0.6 + 0.4 * wide);
}

vec3 silk(vec2 point, float up)
{
    const float time = (seconds + seed * 9.0) * 0.22;
    const float height = clothHeight(point, time);
    const vec3 normal = normalize(vec3(height - clothHeight(point + vec2(kStep, 0.0), time),
                                       height - clothHeight(point + vec2(0.0, kStep), time),
                                       kStep * kFlatness));

    const float lit = max(dot(normal, kLamp), 0.0);
    const float sheen = pow(max(dot(normal, normalize(kLamp + vec3(0.0, 0.0, 1.0))), kAlmostNothing), 26.0);
    const float steepness = pow(max(1.0 - normal.z, kAlmostNothing), 2.2);
    const float drift = sin(point.x * 2.0 + point.y * 3.0 + time * 0.45 + seed);

    vec3 color = shade(0.10 + 0.62 * lit + 1.1 * height + 0.16 * (up - 0.4) + 0.10 * drift);
    color = mix(color, warm.rgb, 0.30 * steepness);
    return color + light.rgb * sheen * 0.34;
}

void main()
{
    const float up = 1.0 - qt_TexCoord0.y;
    const vec2 fromCentre = (qt_TexCoord0 - 0.5) * itemSize;
    // In shares of the card's width, y upwards.
    const vec2 point = vec2(fromCentre.x, -fromCentre.y) * folds / itemSize.x;

    vec3 color = silk(point, up);
    color = mix(color, deep.rgb * 0.8, 0.86 * foot * (1.0 - smoothstep(kFootEnd, kFootTop, up)));
    color = clamp(color + noise(gl_FragCoord.xy) / 255.0, 0.0, 1.0);

    const vec2 corner = abs(fromCentre) - itemSize * 0.5 + cornerRadius;
    const float distance = length(max(corner, 0.0)) + min(max(corner.x, corner.y), 0.0) - cornerRadius;
    const float soft = max(fwidth(distance), 1e-4);
    const float coverage = clamp(0.5 - distance / soft, 0.0, 1.0);

    fragColor = vec4(color, 1.0) * (coverage * qt_Opacity);
}
