/*
* Used for wrapping between platforms.  This is for the Plasma demo.
*/

#include <stdint.h>
#include <stdbool.h>

void start(void);
void start_sid_random_generator(void);
uint8_t rand8(void);
void set_vic_address(uint8_t newAddress);
void increment_vic_bordercolor(void);
void finalize_charset(uint16_t indexInRam);
bool should_finish(void);
void render(void);
void cleanup(void);

#ifdef PLATFORM_RAYLIB
    // We end up going to emulated ram space in raylib.
    void poke(uint16_t index, uint8_t val);
    #define POKE(addr, val) poke((uint16_t)(addr), (uint8_t)(val))
#else
    #define POKE(addr, val) (*(volatile uint8_t *)(addr) = (val))
#endif