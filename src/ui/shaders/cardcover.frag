#version 440

// The cover at the top of an episode's card: it fades out towards its foot, into the ground
// behind it, and its upper corners are as round as the card's.

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float side;
    float cornerRadius;
};

layout(binding = 1) uniform sampler2D source;

// Where the cover starts to fade, as a share of its side.
const float kFadeStart = 0.66;

void main()
{
    const float left = 1.0 - smoothstep(kFadeStart, 1.0, qt_TexCoord0.y);

    const vec2 fromCorner = vec2(min(qt_TexCoord0.x, 1.0 - qt_TexCoord0.x), qt_TexCoord0.y) * side;
    const float distance = length(max(vec2(cornerRadius) - fromCorner, 0.0)) - cornerRadius;
    const float soft = max(fwidth(distance), 1e-4);
    const float coverage = clamp(0.5 - distance / soft, 0.0, 1.0);

    fragColor = texture(source, qt_TexCoord0) * (left * coverage * qt_Opacity);
}
