#version 330

in vec2 fragTexCoord;
in vec4 fragColor;

uniform sampler2D texture0;
uniform vec4 uPalette[16];
uniform int uSpMc0; // $D025 & 0x0F (Sprite multicolor 0)
uniform int uSpMc1; // $D026 & 0x0F (Sprite multicolor 1)

out vec4 finalColor;

void main() {
    float parity = round(fragColor.g * 255.0); // 0.0 or 1.0
    float localU = (fragTexCoord.x * 128.0 - parity * 64.0) / 64.0;
    float localV = fract(fragTexCoord.y * 1024.0 / 8.0);

    int sx = clamp(int(floor(localU * 24.0)), 0, 23);
    int sy = clamp(int(floor(localV * 21.0)), 0, 20);

    // Snap to even bit pair (12x21 double-wide multicolor pixels, 2 bpp)
    int pairX = sx & ~1;
    int byteIdx = sy * 3 + (pairX >> 3);
    int bitHi = pairX & 7;
    int bitLo = bitHi + 1;

    float tileBaseX = parity * 64.0 + float((byteIdx >> 3) * 8);
    float rowY = (floor(fragTexCoord.y * 1024.0 / 8.0) * 8.0 + float(byteIdx & 7) + 0.5) / 1024.0;

    vec2 uvHi = vec2((tileBaseX + float(bitHi) + 0.5) / 128.0, rowY);
    vec2 uvLo = vec2((tileBaseX + float(bitLo) + 0.5) / 128.0, rowY);

    int hi = int(round(texture(texture0, uvHi).r * 255.0)) & 1;
    int lo = int(round(texture(texture0, uvLo).r * 255.0)) & 1;
    int idx = (hi << 1) | lo;

    // 00 = transparent, 01 = $D025, 10 = sprite color, 11 = $D026
    if (idx == 0) {
        discard;
    } else if (idx == 1) {
        finalColor = uPalette[uSpMc0 & 15];
    } else if (idx == 2) {
        int spColor = int(round(fragColor.r * 255.0)) & 15;
        finalColor = uPalette[spColor];
    } else {
        finalColor = uPalette[uSpMc1 & 15];
    }
}