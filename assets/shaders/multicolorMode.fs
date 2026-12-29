#version 330

in vec2 fragTexCoord;
in vec4 fragColor;

uniform sampler2D texture0;
uniform vec4 uPalette[16];

// Menu background/multicolors (below split)
uniform int uBg0; // $D021 & 0x0F
uniform int uBg1; // $D022 & 0x0F
uniform int uBg2; // $D023 & 0x0F

// Playfield background/multicolors (above split)
uniform int uPfBg0; // $D021 & 0x0F
uniform int uPfBg1; // $D022 & 0x0F
uniform int uPfBg2; // $D023 & 0x0F

out vec4 finalColor;

void main() {
    int idx = int(round(texture(texture0, fragTexCoord).r * 255.0));

    // R channel holds Color RAM (0..15), G channel selects region (0 = playfield, 255 = menu)
    int colorRam = int(round(fragColor.r * 255.0));
    bool isMenu  = fragColor.g > 0.5;

    int activeBg0 = isMenu ? uBg0 : uPfBg0;
    int activeBg1 = isMenu ? uBg1 : uPfBg1;
    int activeBg2 = isMenu ? uBg2 : uPfBg2;

    bool isMulticolor = (colorRam & 8) != 0;
    int fgColor = colorRam & 7;

    int chosenColor;
    if (!isMulticolor) {
        chosenColor = (idx == 0) ? activeBg0 : colorRam;
    } else {
        if (idx == 0)      chosenColor = activeBg0;
        else if (idx == 1) chosenColor = activeBg1;
        else if (idx == 2) chosenColor = activeBg2;
        else               chosenColor = fgColor;
    }

    finalColor = uPalette[chosenColor & 15];
}