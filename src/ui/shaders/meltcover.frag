#version 440

// SilkCover's layer: a cover in the top corner of a card, which melts into the card towards
// the card's end and its foot.

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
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

    fragColor = texture(source, qt_TexCoord0) * (left.x * left.y * qt_Opacity);
}
