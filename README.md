# Description
An engine and game source code for the C64 game Woodsman, which cross compiles to PC, using LLVM-MOS and some other git repositories.
I decided to make this public because this was the most frustrating assembly project I've ever had to deal with.  So many undocumented features...
So here you go.  The collision, graphics, and sprite code on Raylib will help a lot too.

# AI Usage Declaration
Please note that getting Covert Bitops Loader to work with a crunched LLVM-MOS program was mostly Gemini-Google-spam.  
Nobody discusses this topic enough online, and reaching out to the developer wasn't working out.  
So I ended up needing its "research tooling" to figure out things.  
That said I estimate only 70% of loader/loader.s, and nearly 90% of CMakeLists.txt to be Google's output...
Though I did tweak it a heck of a lot.  I know 6502 assembly (as proven in loader/main.s), 
I just don't know Covert Bitops Loader.  Or how to get CMake to execute DASM.  That was interesting.

I also had it assist in figuring out the loops to get char graphics onto the Raylib screen using a RenderTexture,
so test_raylib.c is about 20% Gemini as well.

That said, the rest of the project (gameplay, Raylib integration), will all be human done, by me.  
Now that the frustration is out of the way there's no need for Gemini beyond that point.

At the end of the day, the project's total AI contribution will be something closer to 5%.  
I know what I'm doing with Raylib and C.

For that reason AI commit requests will kindly be asked to be just as careful as me.  
Do not Pull Request if it's not thoroughly tested, and already flexible.  I will reject Gemini Bombs.  
Use AI responsibly, and be honest!

# Dependencies
Most dependencies are pulled with `git submodule update --recursive` in here, but some are either no-brainers, or too big to deal with:

- CMake
- Git
- LLVM-MOS (much too large to submodule into this project, no point!)

