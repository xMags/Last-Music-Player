#version 440

// A page's picture, melting into the page's colour. It stands at the page's end, sharp, and
// fades out towards the words and its own foot; a soft copy goes on behind and beside it.
// With `isWash` only the soft copy is there, faint and as wide as the page.

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec4 ground;
    vec4 deep;
    vec2 itemSize;
    // The sharp picture's side, in item units.
    float side;
    // The mip level the soft copy is read from, and how many of its texels span the picture.
    float softLevel;
    float softTexels;
    float isMirrored;
    float isWash;
};

layout(binding = 1) uniform sampler2D source;

const float WashStrength = 0.22;
// How much of the picture's width and height its fade takes.
const float SideFade = 0.42;
const float FootFade = 0.34;
const float TopShadeHeight = 110.0;
const float TopShadeStrength = 0.30;

// The soft copy, read between its few texels along a smooth curve: straight lines between
// them would show as a grid. Outside the picture its outermost colours go on.
vec3 softAt(vec2 place)
{
    const vec2 texel = clamp(place, 0.0, 1.0) * softTexels - 0.5;
    const vec2 cell = floor(texel);
    const vec2 f = texel - cell;

    const vec2 w0 = (1.0 - f) * (1.0 - f) * (1.0 - f) / 6.0;
    const vec2 w1 = (4.0 - 6.0 * f * f + 3.0 * f * f * f) / 6.0;
    const vec2 w3 = f * f * f / 6.0;
    const vec2 w2 = 1.0 - w0 - w1 - w3;

    const vec2 before = w0 + w1;
    const vec2 after = w2 + w3;
    const vec2 near = (cell - 0.5 + w1 / before) / softTexels;
    const vec2 far = (cell + 1.5 + w3 / after) / softTexels;

    return before.y * (before.x * textureLod(source, vec2(near.x, near.y), softLevel).rgb
                       + after.x * textureLod(source, vec2(far.x, near.y), softLevel).rgb)
        + after.y * (before.x * textureLod(source, vec2(near.x, far.y), softLevel).rgb
                     + after.x * textureLod(source, vec2(far.x, far.y), softLevel).rgb);
}

// Fixed noise of one colour step, which hides the bands of a slow gradient.
float noise(vec2 pixel)
{
    return fract(52.9829189 * fract(dot(pixel, vec2(0.06711056, 0.00583715)))) - 0.5;
}

float between(float from, float to, float value)
{
    return clamp((value - from) / (to - from), 0.0, 1.0);
}

vec3 pictureAt(vec2 point, float fromStart)
{
    const vec2 share = point / itemSize;
    if (isWash > 0.5)
        return mix(ground.rgb, softAt(share), WashStrength);

    const float pictureStart = isMirrored > 0.5 ? 0.0 : itemSize.x - side;
    const vec2 place = (point - vec2(pictureStart, 0.0)) / side;
    const float inside = (fromStart - (itemSize.x - side)) / side;
    const float strength = between(0.0, SideFade, inside) * between(1.0, 1.0 - FootFade, place.y);

    const vec3 soft = softAt(vec2(place.x, share.y));
    const vec3 sharp = textureLod(source, clamp(place, 0.0, 1.0), 0.0).rgb;
    return mix(soft, sharp, strength);
}

void main()
{
    const vec2 point = qt_TexCoord0 * itemSize;
    const float fromStart = isMirrored > 0.5 ? itemSize.x - point.x : point.x;

    vec3 color = pictureAt(point, fromStart);
    color = mix(color, ground.rgb, between(0.40, 0.96, point.y / itemSize.y));
    color = mix(color, ground.rgb, 1.0 - between(0.20, 0.78, fromStart / itemSize.x));
    color = mix(color, deep.rgb, TopShadeStrength * (1.0 - between(0.0, TopShadeHeight, point.y)));
    color += noise(gl_FragCoord.xy) / 255.0;

    fragColor = vec4(color, 1.0) * qt_Opacity;
}
