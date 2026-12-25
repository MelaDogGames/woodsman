# Description
A framework and game source code for the C64 game Woodsman, which cross compiles to PC, using LLVM-MOS and Raylib repositories.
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

That said, the rest of the project (gameplay, Raylib integration), will all be human done, by me.  
Now that the frustration is out of the way there's no need for Gemini beyond that point.

At the end of the day, the project's total AI contribution will be something closer to 30% in the code.  ART WILL NOT BE DONE WITH AI.

For that reason AI commit requests will kindly be asked to be just as careful as me.  
Do not Pull Request if it's not thoroughly tested, and already flexible.  I will reject Gemini Bombs.  
Use AI responsibly, and be honest!

# Dependencies
Most dependencies are pulled with `git submodule update --recursive` in here, but some are either no-brainers, or too big to deal with:

- CMake
- Git
- LLVM-MOS-SDK (much too large to submodule into this project, no point!  MUST be the SDK or header files will be missing.)

