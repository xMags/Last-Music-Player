#version 440

// SilkCover's layer: a cover in the top corner of a card, which melts into the card towards
// the card's end and its foot. The corner it stands in is as round as the card's.

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float side;
    float cornerRadius;
    float isMirrored;
};

layout(binding = 1) uniform sampler2D source;

// From where to where the cover fades, in shares of its side.
const float kFadeStart = 0.46;
const float kFadeEnd = 0.98;

void main()
{
    // From the corner that the cover stands in.
    const vec2 place = vec2(isMirrored > 0.5 ? 1.0 - qt_TexCoord0.x : qt_TexCoord0.x, qt_TexCoord0.y);
    const vec2 left = 1.0 - smoothstep(vec2(kFadeStart), vec2(kFadeEnd), place);

    const vec2 inCorner = max(vec2(cornerRadius) - place * side, 0.0);
    const float distance = length(inCorner) - cornerRadius;
    const float soft = max(fwidth(distance), 1e-4);
    const float coverage = clamp(0.5 - distance / soft, 0.0, 1.0);

    fragColor = texture(source, qt_TexCoord0) * (left.x * left.y * coverage * qt_Opacity);
}
