# Retro Chase: Synthwave Scene Rendered by a GLSL Fragment Shader (C++, SDL2, OpenGL)

![Synthwave scene with a red rocket crossing a neon sunset above a glowing grid road and a green retro sports car, drawn entirely by a GLSL shader](images/retro-chase-synthwave-rocket-sun.png)

**Retro Chase** is a retro-futuristic scene rendered **entirely by code, in real time**: a neon road, a retro sports car, a sky full of planets, moons, comets, a rocket and a UFO, wrapped in an old-TV style intro and outro. There are no video files, images, models or textures. Every pixel is calculated on the GPU by a single **GLSL fragment shader** while the program runs.

Built in **C++ with SDL2 and OpenGL 3.3 (core)** as a computer graphics project, using **signed distance functions** and procedural generation. The one rule was that the video must come from running the code itself, so a pre-rendered `.mp4` would not count.

**Running time: 70 seconds** = 5 s intro + 60 s video + 5 s outro.

## Gallery

<p align="center">
  <img src="images/retro-chase-synthwave-ufo-beam.png" alt="Synthwave scene with a UFO firing a tractor beam above a neon grid road, rendered by a GLSL shader" width="48%">
  <img src="images/retro-chase-synthwave-rocket-trail.png" alt="Retro rocket with a wobbling smoke trail crossing the sky in front of a striped retro sun" width="48%">
</p>

## What's in the scene

- **Intro and outro:** a glowing line of light stretches across the screen, flares, and opens up into the scene like an old TV switching on. The outro plays it in reverse, closing the picture back into a line and then to black.
- **Synthwave sky:** a gradient from deep purple to hot pink, a striped retro sun and a glowing horizon.
- **Starfield:** a dense field of tiny stars, each with its own brightness and twinkle speed, plus a few larger glowing stars and one big bright star with a long four-point sparkle.
- **Ringed planet:** shaded with soft lighting and bands. The rings pass behind the planet at the top and in front at the bottom, with soft bright patches orbiting around them.
- **Triangle portal:** a downward-pointing neon triangle with a spinning black hole inside, drawn with a spiral of light around a pitch-black centre.
- **Crescent moon and red moon:** a softly pulsing golden crescent between the sun and the planet, and a small red moon above the sun.
- **Two comets:** shooting stars at 8 s and 17 s, with a fading tail and a sparkling head that bursts at the end.
- **Retro rocket:** a 1950s-style rocket crossing the sky in front of the sun every 14 seconds, with a flickering flame and a wobbling smoke trail.
- **UFO:** a flying saucer with a glass dome, a little alien inside and chasing rim lights. It glides in, hovers and fires a tractor beam, then darts away. It first appears at 24 s and returns every 20 s.
- **Neon road:** an endless road in true perspective, with glowing edges, a dashed centre line and a neon grid that moves toward the camera.
- **Retro sports car:** an 80s-style neon green car seen from behind, with a sloped cabin, louvered rear window, tail lights, number plate and exhausts. It sways and vibrates gently on a soft shadow and green underglow.

## How it works

- **One full-screen triangle.** The vertex shader generates a single triangle covering the screen from `gl_VertexID`, so no vertex buffers are needed. The fragment shader then decides the colour of every pixel.
- **One master clock.** A single high-resolution timer (`uTime`) drives every animation, so the timing is identical on every run and on any machine.
- **Signed distance functions (SDFs).** The car, rocket, UFO, planet, moons and portal are built from simple shapes (rounded boxes, trapezoids, circles, ellipses, a triangle) combined with `min`, with anti-aliased edges.
- **Ground-plane projection.** Each screen pixel below the horizon is mapped to a point on a flat ground plane, which gives the road its perspective. Grid lines are anti-aliased with `fwidth` and fade out in the distance to avoid shimmering.
- **Procedural everything.** Stars come from a hash function, the sun's stripes from arithmetic, and the rings, spirals, comets and flames from sine waves, angles and falloff curves.
- **Intro and outro from one number.** A single progress value (0 = black, 1 = full scene) controls how far the line of light stretches and how far it opens, so the intro and outro are the same effect played forward and backward.

## Controls

- **Esc** closes the program early. It also closes itself after 70 seconds.

## Build and run (Windows)

1. Install [MSYS2](https://www.msys2.org/) and, in the **MSYS2 MINGW64** terminal, run:
   ```
   pacman -S mingw-w64-x86_64-gcc mingw-w64-x86_64-SDL2
   ```
2. Add `C:\msys64\mingw64\bin` to your Windows `PATH`.
3. The OpenGL loader files ([glad](https://glad.dav1d.de/), OpenGL 3.3 Core) are already in `include/` and `src/`.
4. From the project folder, build and run:
   ```
   g++ main.cpp src/glad.c -Iinclude -lmingw32 -lSDL2main -lSDL2 -lopengl32 -o retro_chase.exe
   .\retro_chase.exe
   ```

If Windows reports a missing `SDL2.dll`, copy it from `C:\msys64\mingw64\bin` next to the `.exe`.

The build above was written for Windows with MinGW. Other platforms are untested, but the code only uses SDL2 and OpenGL 3.3 core, so porting should mainly mean changing the compiler flags.

## Try changing it

Everything is plain code, so small edits show up right away. Edit `main.cpp`, save, rebuild and run:

| What to change | Where to look | Effect |
|---|---|---|
| Car size | `CAR_SCALE` in the shader | Bigger number, bigger car |
| Car colour | the `paint` line in `addCar` | Two RGB colours: dark bottom, bright top |
| Rocket and UFO size | `ROCKET_SCALE` and `UFO_SCALE` | Bigger number, bigger object |
| UFO timing | `START` and `PERIOD` in the UFO function | When it first appears, and how often |
| Running time | `DURATION` in the C++ code **and** `TOTAL` in the shader | Change both, or the outro will end at the wrong time |

## Requirements

- A GPU and driver that support OpenGL 3.3.
- Developed and tested on an Intel Core i5 (8th gen) laptop with integrated UHD 620 graphics, where it runs smoothly.

## Project structure

```
main.cpp      window, OpenGL setup, master clock, and the shader source
include/      glad headers
src/glad.c    glad loader
images/       screenshots used in this README
```

## Roadmap

- A soundtrack synthesized in code and synced to the scene
- An on-screen frame-time counter and adaptive resolution

## Author

Antwi-Agyei Nathan Papa

## License

MIT License

Released under the [MIT License](LICENSE).
