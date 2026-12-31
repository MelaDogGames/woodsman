# Description
An engine and game source code mostly designed for the C64 game Woodsman, which cross compiles to PC, using LLVM-MOS and Raylib targets.
I decided to make this public because this was the most frustrating assembly project I've ever had to deal with.  So many undocumented features...
So here you go.  The collision, graphics, and sprite code on Raylib will help a lot too.

# AI Usage Declaration
Please note that getting Covert Bitops Loader to work with a crunched LLVM-MOS program was mostly Gemini-Google-spam.  
Nobody discusses this topic enough online, and reaching out to the developer wasn't working out.  
So I ended up needing its "research tooling" to figure out things.  
Nearly all updates to CMakeLists.txt are Google's output...
Though I did tweak it a heck of a lot.  I know 6502 assembly (as proven in loader/main.s), 
I just don't know how to get CMake to execute DASM and build a project in the same file.  That was interesting.

I also had it assist in figuring out the loops to get char and sprite graphics onto the Raylib screen using a RenderTexture.

A lot of the optimizations that come with some of LLVM-MOS's hidden or difficult to understand quirks were AI assissted as well.
I still directed it, for example, I enforced the 1.9.6 formatting for fixed point fractions.

That said, the rest of the project (gameplay, Raylib integration), will all be human done, by me.  
Now that the frustration is out of the way Gemini is more of my "talk to check" thing, rather than a generator for everything.

At the end of the day, the project's total AI contribution will be something closer to 30% in the code.  ART WILL NOT BE DONE WITH AI.

For that reason AI commit requests will kindly be asked to be just as careful as me.  
Do not Pull Request if it's not thoroughly tested, and already flexible.  I will reject Gemini Bombs.  
Use AI responsibly, and be honest!

# Dependencies
Most dependencies are pulled with `git submodule update --recursive` in here, but some are either no-brainers, or too big to deal with:

- CMake
- Git
- GCC/Clang (obvious why it's not included.)
- VICE (onto path, for c1541 commands.)
- LLVM-MOS-SDK (much too large to submodule into this project, no point!  MUST be the SDK or header files will be missing.)

# Features
The `engine/engine.h` header is a great place to see what all is supported by your game development.  
You should place your game into the `game` folder.
This engine is NOT a true C64 emulator.  We do not ship any roms, just emulating the VIC itself.
The "CPU side of things" is compiled directly to x86 like any other program.
Except for the C64 target to LLVM-MOS, of course.
It is called an engine (previously a framework) because my opinions on the layout of your game are enforced.
That said that's why this is open source; tweak that as you please!
Obvious in the assets folder, I highly recommend using C64Studio to generate your char and sprite sets.  

## IMPORTANT CAVEATS
Save files are named F8 to FF, do not use those for your asset names.
All asset files that will be put onto the disk must be named in hex.
When exporting your sprite sheet make sure to only export indexes 96-255, 
otherwise it will overlap memory outside of $5800-$7FFF
FOLLOW THE TEMPLATES/ FOLDER FOR INSTRUCTIONS.
This engine was designed for a relaxing, single screen experience,
and thus is not a platforming or shooter engine that needs the scrolling.
Char positions 00 and ff are invalid/empty spaces.
Char position of 0 will null terminate on DrawC64String.

## Cross Platform Wrapper Features
- [x] Joystick and Keyboard
- [x] Multicolor Character
- [x] Sprites
- [x] 8-bit Random Numbers (XORShift16)
- [x] Stable Raster
- [x] Crunched Asset Loading (Exomizer3)
- [x] Char I/O with Swaps
- [x] Fastloading Savegames
- [x] Screen Splitting
- [ ] SID PRG Music

## Shared Library Features
- [x] Engine Callbacks
- [x] Text Drawing
- [x] Char Image I/O with Swaps
- [x] Task Pool
- [x] Scene Swapping
- [x] Smooth Sprite Motion (1.9.6 Fraction add/subtract/convert)
- [x] Format Num To String (no string.h)
- [ ] AABB Overlap ("roll your own system")
- [ ] Menus

## (Not planned, for Woodsman doesn't need them)
- [ ] Sprite Targeting (task system "cross reference" update)
- [ ] Indexed Map Rendering
- [ ] True Double Buffering
- [ ] Hardware Scrolling
- [ ] REU
- [ ] SID Voice #3 SFX Packing
- [ ] Sprite Multiplexing
- [ ] Hi-Res
- [ ] Code Chainloading

# C64 Memory Map
- $0000 - $01FF system mem. 
- $0400 - $07FF save file area (512B)
- $0800 - $3FFF game code (14K LIMIT, INCLUDES HEAP) 
- $4000 - $47FF screen front and back buffer (playfield and “background swap space”) 
- $4800 - $4FFF menu char mem 
- $5000 - $57FF playfield char mem (asset loaded 2K) 
- $5800 - $7FFF sprite mem (asset loaded 10K) 
- $8000 - $AFFF SID music/sfx space (asset loaded 12K) 
- $B000 - $BFFF C stack (WARNING: LLVM-MOS DOES NOT KEEP LIMIT) 
- $C000 - $CFFF Covert Bitops Loader, Color BACK and Formatted String Buffer.
- $D000 - $FFFF system mem (KERNAL remains assumed, even though disabled, just in case Covert Bitops Loader falls back.)