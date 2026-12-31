#version 440

// The cover at the top of an episode's card: it fades out towards its foot, into the ground
// behind it.

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
};

layout(binding = 1) uniform sampler2D source;

// Where the cover starts to fade, as a share of its side.
const float kFadeStart = 0.66;

void main()
{
    const float left = 1.0 - smoothstep(kFadeStart, 1.0, qt_TexCoord0.y);

    fragColor = texture(source, qt_TexCoord0) * (left * qt_Opacity);
}
