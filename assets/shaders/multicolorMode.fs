#version 330

in vec2 fragTexCoord;
in vec4 fragColor;

uniform sampler2D texture0;
uniform vec4 uPalette[16];
uniform int uBg0; // $D021 & 0x0F
uniform int uBg1; // $D022 & 0x0F
uniform int uBg2; // $D023 & 0x0F

out vec4 finalColor;

void main() {
    // Expect texture R channel to hold raw bit-pair index: 0, 1, 2, or 3
    // (or 0 and 3 if uploaded as 1-bit hi-res)
    int idx = int(round(texture(texture0, fragTexCoord).r * 255.0));

    // Pass raw colorCode (0..15) through vertex tint R channel
    int colorRam = int(round(fragColor.r * 255.0));
    bool isMulticolor = (colorRam & 8) != 0;
    int fgColor = colorRam & 7;

    int chosenColor;
    if (!isMulticolor) {
        // Hi-res mode inside MCM: 0 = bg0, non-zero = full 4-bit colorRam
        chosenColor = (idx == 0) ? uBg0 : colorRam;
    } else {
        // Multicolor mode: 00=$D021, 01=$D022, 10=$D023, 11=ColorRAM(0..7)
        if (idx == 0)      chosenColor = uBg0;
        else if (idx == 1) chosenColor = uBg1;
        else if (idx == 2) chosenColor = uBg2;
        else               chosenColor = fgColor;
    }

    // Only allowed to look at those 15 colours.
    finalColor = uPalette[chosenColor & 15];
}