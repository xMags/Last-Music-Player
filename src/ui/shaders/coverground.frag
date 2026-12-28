#version 440

// The ground of an episode's card: a light in the colour of its cover that fades into
// that cover's darker shade, in a rounded box.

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
    float cornerRadius;
};

// Fixed noise of one colour step, which hides the bands of a slow gradient.
float noise(vec2 pixel)
{
    return fract(52.9829189 * fract(dot(pixel, vec2(0.06711056, 0.00583715)))) - 0.5;
}

void main()
{
    const vec2 point = qt_TexCoord0 * itemSize;

    const float away = clamp(length((point - glowCentre) / glowRadius), 0.0, 1.0);
    vec3 color = mix(middle.rgb, edge.rgb, away);
    color += noise(gl_FragCoord.xy) / 255.0;

    const vec2 corner = abs(point - itemSize * 0.5) - (itemSize * 0.5 - cornerRadius);
    const float distance = length(max(corner, 0.0)) + min(max(corner.x, corner.y), 0.0) - cornerRadius;
    const float soft = max(fwidth(distance), 1e-4);
    const float coverage = clamp(0.5 - distance / soft, 0.0, 1.0);

    fragColor = vec4(color, 1.0) * (coverage * qt_Opacity);
}
