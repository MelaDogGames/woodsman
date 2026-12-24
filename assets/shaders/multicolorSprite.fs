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

    int sx = int(floor(localU * 24.0));
    int sy = int(floor(localV * 21.0));

    // Byte offset (0..62) and bit offset (0..7) within the 64-byte sprite block
    int byteIdx = sy * 3 + (sx >> 3);
    int bitInByte = sx & 7;

    // Inside the 64x8 atlas slot, byte `byteIdx` lives at tile (byteIdx >> 3), row (byteIdx & 7)
    float texX = parity * 64.0 + float((byteIdx >> 3) * 8 + bitInByte) + 0.5;
    float texY = floor(fragTexCoord.y * 1024.0 / 8.0) * 8.0 + float(byteIdx & 7) + 0.5;

    vec2 exactUV = vec2(texX / 128.0, texY / 1024.0);
    int idx = int(round(texture(texture0, exactUV).r * 255.0));

    // Multicolor sprite: 00 = transparent, 01 = $D025, 10 = sprite color, 11 = $D026
    if (idx == 0) {
        discard;
    } else if (idx == 1) {
        finalColor = uPalette[uSpMc0 % 15];
    } else if (idx == 2) {
        int spColor = int(round(fragColor.r * 255.0)) & 15;
        finalColor = uPalette[spColor % 15];
    } else {
        finalColor = uPalette[uSpMc1 % 15];
    }
}