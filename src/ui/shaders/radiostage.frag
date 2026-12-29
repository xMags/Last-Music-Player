#version 440

// The ground of the Live radio page's stage: a light behind the tuned radio that
// fades into the station's darker colour, and into that colour alone at the bottom.
// The places are measured from `topInset`, below the window's title strip.

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec4 edge;
    vec4 middle;
    vec2 itemSize;
    vec2 glowCentre;
    vec2 glowRadius;
    float topInset;
};

const float kFadeStart = 180.0;
const float kFadeEnd = 292.0;

// Fixed noise of one colour step, which hides the bands of a slow gradient.
float noise(vec2 pixel)
{
    return fract(52.9829189 * fract(dot(pixel, vec2(0.06711056, 0.00583715)))) - 0.5;
}

void main()
{
    const vec2 point = qt_TexCoord0 * itemSize - vec2(0.0, topInset);

    const float away = clamp(length((point - glowCentre) / glowRadius), 0.0, 1.0);
    const float fade = clamp((point.y - kFadeStart) / (kFadeEnd - kFadeStart), 0.0, 1.0);
    vec3 color = mix(mix(middle.rgb, edge.rgb, away), edge.rgb, fade);
    color += noise(gl_FragCoord.xy) / 255.0;

    fragColor = vec4(color, 1.0) * qt_Opacity;
}
