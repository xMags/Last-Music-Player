#version 440

// The light of the Live radio page's stage: strongest behind the tuned radio, faint far from
// it and gone at the bottom, where the page goes on in its own colour.

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec4 light;
    vec2 itemSize;
    vec2 glowCentre;
    vec2 glowRadius;
    float nearStrength;
    float farStrength;
};

// How far down the light begins to go, of the stage's height.
const float kFadeStart = 0.35;

// Fixed noise of one colour step, which hides the bands of a slow gradient.
float noise(vec2 pixel)
{
    return fract(52.9829189 * fract(dot(pixel, vec2(0.06711056, 0.00583715)))) - 0.5;
}

void main()
{
    const vec2 point = qt_TexCoord0 * itemSize;

    const float away = smoothstep(0.0, 1.0, length((point - glowCentre) / glowRadius));
    const float fade = 1.0 - smoothstep(kFadeStart, 1.0, qt_TexCoord0.y);
    const float strength = clamp(mix(nearStrength, farStrength, away) * fade + noise(gl_FragCoord.xy) / 255.0, 0.0, 1.0);

    fragColor = vec4(light.rgb, 1.0) * strength * qt_Opacity;
}
