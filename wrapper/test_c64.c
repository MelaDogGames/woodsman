#include "test.h"
#include <c64.h>

enum 
{
    SID_NOISE_BIT = 0x80
};

/* Pseudo random number generator using SID noise */
uint8_t rand8(void) { return SID.noise; }

void set_vic_address(uint8_t newAddress)
{
    VIC.addr = newAddress;
}

void increment_vic_bordercolor(void)
{
    VIC.bordercolor++;
}

/*
 * Tell SID to start generating noise waveform as source for randomness
 * https://www.atarimagazines.com/compute/issue72/random_numbers.php
 */
void start(void)
{
    struct __sid_voice voice;
    voice.freq = UINT16_MAX;
    voice.ctrl = SID_NOISE_BIT;
    SID.v3 = voice;
}

// 6502 never finishes!  Hardware reset instead.
bool should_finish(void)
{
    return false;
}

void render(void)
{
    // Does nothing on the C64.
}

void cleanup(void)
{
    // Does nothing on the C64.
}

void finalize_charset(uint16_t indexInRam)
{
    // Does nothing on the C64.
}