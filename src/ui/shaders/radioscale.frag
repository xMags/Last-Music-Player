#version 440

// The scale under the Live radio page's dial: a short line every `gap`, a long one
// every ten, fading out to both sides. The lines are placed from `origin`, the left
// edge of a long one, and each keeps whole pixels when it stands on them.

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec4 ink;
    vec2 itemSize;
    float origin;
    float gap;
};

const float kShortWidth = 1.0;
const float kShortHeight = 8.0;
const float kShortStrength = 0.55;
const float kLongWidth = 2.0;
const float kLongStrength = 0.9;
const float kShortPerLong = 10.0;
const float kFadeShare = 0.22;

// How much of this pixel a line of `width` covers, one standing every `step`.
float lineAt(float x, float step, float width, float pixel)
{
    const float fromLine = mod(x - width * 0.5 + step * 0.5, step) - step * 0.5;
    return clamp((width * 0.5 - abs(fromLine)) / pixel + 0.5, 0.0, 1.0);
}

void main()
{
    const vec2 point = qt_TexCoord0 * itemSize;
    const float pixel = max(fwidth(point.x), 1e-4);
    const float x = point.x - origin;

    const float shortLine = point.y < kShortHeight ? lineAt(x, gap, kShortWidth, pixel) * kShortStrength : 0.0;
    const float longLine = lineAt(x, gap * kShortPerLong, kLongWidth, pixel) * kLongStrength;
    const float toSide = min(point.x, itemSize.x - point.x) / (itemSize.x * kFadeShare);
    const float strength = max(shortLine, longLine) * clamp(toSide, 0.0, 1.0);

    fragColor = ink * (strength * qt_Opacity);
}
