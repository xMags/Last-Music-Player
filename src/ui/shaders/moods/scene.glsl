// What every mood's scene shares: its uniforms, noise, and a main() that rounds the corners.
// A scene draws itself in scene(), where `point` is in shares of the card's shorter side, from
// its centre and upwards, and `time` is in seconds.

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec4 tint;
    vec2 itemSize;
    float cornerRadius;
    float seconds;
};

vec3 scene(vec2 point, float time);

float hash(vec2 p)
{
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

float noise(vec2 p)
{
    vec2 cell = floor(p);
    vec2 f = p - cell;
    f = f * f * (3.0 - 2.0 * f);
    float below = mix(hash(cell), hash(cell + vec2(1.0, 0.0)), f.x);
    float above = mix(hash(cell + vec2(0.0, 1.0)), hash(cell + vec2(1.0, 1.0)), f.x);
    return mix(below, above, f.y);
}

// Noise in five sizes, each turned so the grid never shows. About 0.5 on average.
float clouds(vec2 p)
{
    float sum = 0.0;
    float weight = 0.5;
    for (int i = 0; i < 5; i++) {
        sum += weight * noise(p);
        p = mat2(1.6, -1.2, 1.2, 1.6) * p + 7.3;
        weight *= 0.5;
    }
    return sum;
}

// Light as film takes it: bright parts roll off instead of being cut.
vec3 film(vec3 light)
{
    return 1.0 - exp(-max(light, 0.0));
}

void main()
{
    vec2 fromCentre = (qt_TexCoord0 - 0.5) * itemSize;
    vec2 point = vec2(fromCentre.x, -fromCentre.y) / min(itemSize.x, itemSize.y);

    // Darker at the foot, where the name stands, in the picture's own colours.
    vec3 color = scene(point, seconds) * mix(0.26, 1.0, smoothstep(0.02, 0.44, 1.0 - qt_TexCoord0.y));
    // The noise hides the bands of slow gradients.
    color = clamp(color + (hash(gl_FragCoord.xy * 0.37) - 0.5) / 160.0, 0.0, 1.0);

    vec2 corner = abs(fromCentre) - itemSize * 0.5 + cornerRadius;
    float edge = length(max(corner, 0.0)) + min(max(corner.x, corner.y), 0.0) - cornerRadius;
    float coverage = clamp(0.5 - edge / max(fwidth(edge), 1e-4), 0.0, 1.0);

    fragColor = vec4(color, 1.0) * (coverage * qt_Opacity);
}
