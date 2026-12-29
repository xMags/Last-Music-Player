#version 440

// A line of the full-screen lyrics: its sung part shines and stands a little higher, with
// a soft edge that moves through the word being sung. What lies before that word in the
// line is sung, what lies after it is not.

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    // The item, and the text's rows in it, in item units. What stands above the first
    // row belongs to it.
    vec2 itemSize;
    float textLeft;
    float textTop;
    float rowHeight;
    // The word being sung: its row (-1 before the first word) and sides within the text.
    float wordRow;
    float wordLeft;
    float wordRight;
    // How much of it is sung, 0 to 1.
    float share;
    float rightToLeft;
    // Half the width of the soft edge, and how far a sung word rises.
    float softness;
    float lift;
    // How strongly the sung and the other words show.
    float sungLight;
    float quietLight;
};

layout(binding = 1) uniform sampler2D source;

void main()
{
    const vec2 point = qt_TexCoord0 * itemSize;
    const float row = max(0.0, floor((point.y - textTop) / rowHeight));
    const float place = point.x - textLeft;

    // Along the reading direction, from the start of the word.
    const float along = rightToLeft > 0.5 ? wordRight - place : place - wordLeft;
    const float wordWidth = wordRight - wordLeft;
    const float edge = mix(-softness, wordWidth + softness, share);

    float sung = row < wordRow ? 1.0 : 0.0;
    float raised = sung;
    if (row == wordRow) {
        const bool inWord = along >= 0.0 && along <= wordWidth;
        sung = inWord ? clamp((edge + softness - along) / (2.0 * softness), 0.0, 1.0) : (along < 0.0 ? 1.0 : 0.0);
        raised = inWord ? smoothstep(0.0, 1.0, share) : sung;
    }

    const vec4 color = texture(source, qt_TexCoord0 + vec2(0.0, raised * lift / itemSize.y));
    fragColor = color * (mix(quietLight, sungLight, sung) * qt_Opacity);
}
