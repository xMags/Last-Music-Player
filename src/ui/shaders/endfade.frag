#version 440

// GlidingText's layer: the text fades out towards a side it goes on behind.

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    // How strongly each side fades, 0 to 1, and over what share of the width.
    float leftFade;
    float rightFade;
    float fadeShare;
};

layout(binding = 1) uniform sampler2D source;

void main()
{
    const float fromLeft = smoothstep(0.0, fadeShare, qt_TexCoord0.x);
    const float fromRight = smoothstep(0.0, fadeShare, 1.0 - qt_TexCoord0.x);
    const float shown = mix(1.0, fromLeft, leftFade) * mix(1.0, fromRight, rightFade);

    fragColor = texture(source, qt_TexCoord0) * (shown * qt_Opacity);
}
