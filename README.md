# boids
This project simulates a flock of 'boids', or digital birds (or fish). Inspired by this [Boids lab](https://people.ece.cornell.edu/land/courses/ece4760/labs/s2021/Boids/Boids.html) from Cornell University.

![boids](https://user-images.githubusercontent.com/5415113/155014473-d556ddf3-7005-4e55-9ca3-7e104557f23b.gif)

The project was implemented in C for SDL, then translated to work with an Arduino-driven Adafruit 32x32 RGB LED Matrix. See code below for details on each implementation.

## C Project
Runs in a window, full screen, or as a screensaver on Linux.

### Dependencies
- `clang` or `gcc`, and `make`
- SDL 2.0.18 or newer: `sudo apt-get install libsdl2-dev`
- For the screensaver, [XScreenSaver](https://www.jwz.org/xscreensaver/): `sudo apt-get install xscreensaver`

### Run
- Run `make` at the root, then `bin/boids` to open a window
- Press `F` to toggle full screen, and `Esc` or `Q` to quit
- `bin/boids --help` lists the options, such as `--count 60`, `--fps 30` or `--trails`

A boid's color shows its bearing, so boids flying the same way match, and a flock shimmers as it turns. Groups swoop towards and away from the screen, and nearer ones look bigger, brighter and faster. Each boid has its own pace and sociability, and groups drift between swarming and scattering, so flocks keep forming and dissolving. Every minute or so a red predator comes by and scatters them.

### Screensaver
1. Run `make install` to copy the program to `~/.local/bin`
2. Run `xscreensaver-settings` once and close it, so that `~/.xscreensaver` exists
3. Add this as the first entry under `programs:` in `~/.xscreensaver`, with your own home folder:
   ```
     GL:   "Boids"  /home/you/.local/bin/boids --root   \n\
   ```
4. Choose "Boids" in `xscreensaver-settings`, or set `mode: one` and `selected: 0`

Preview it at any time with `xscreensaver-command -activate`.

### Config
Flight parameters are in [`boids.h`](src/c/boids.h), and sizes and colors are at the top of [`main.c`](src/c/main.c).

## Arduino + Adafruit Matrix
I used an [Arduino Metro M0 Express](https://www.adafruit.com/product/3505) paired with an [Adafruit 32x32 RGB LED matrix](https://www.adafruit.com/product/1484), see their respective sites for setup information.

The result of a simulation of 15 boids with some color dynamics:
![boids_matrix](https://user-images.githubusercontent.com/5415113/163721409-c5a7093c-6ee5-40fc-a2da-c90d15486f74.gif)
