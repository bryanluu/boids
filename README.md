# boids
This project simulates a flock of 'boids', or digital birds (or fish). Inspired by this [Boids lab](https://people.ece.cornell.edu/land/courses/ece4760/labs/s2021/Boids/Boids.html) from Cornell University.

![boids](https://user-images.githubusercontent.com/5415113/155014473-d556ddf3-7005-4e55-9ca3-7e104557f23b.gif)

The project was implemented in C for SDL, then translated to work with an Arduino-driven Adafruit 32x32 RGB LED Matrix. See code below for details on each implementation.

## C Project
Runs in a window, full screen, or as a screensaver on Linux.

### Dependencies
- `clang` or `gcc`, and `make`
- SDL 2.0.18 or newer: `sudo apt-get install libsdl2-dev`
- For the screensaver, [xfce4-screensaver](https://docs.xfce.org/apps/xfce4-screensaver/start): `sudo apt-get install xfce4-screensaver`

### Run
- Run `make` at the root, then `bin/boids` to open a window
- Press `F` to toggle full screen, and `Esc` or `Q` to quit
- `bin/boids --help` lists the options, such as `--count 60`, `--fps 30` or `--trails`

A boid's color shows its bearing, so boids flying the same way match, and a flock shimmers as it turns. Groups swoop towards and away from the screen, and nearer ones look bigger, brighter and faster. Each boid has its own pace and sociability, and groups drift between swarming and scattering, so flocks keep forming and dissolving. Every minute or so a red predator comes by and scatters them.

### Screensaver
These steps are for the Xfce desktop, and were tested on Linux Mint 22.3 with xfce4-screensaver 4.18.

1. Run `make install` to copy the program to `~/.local/bin`
2. Link it into a folder that xfce4-screensaver runs programs from, as it ignores all others:
   ```
   sudo mkdir -p /usr/libexec/xscreensaver
   sudo ln -s ~/.local/bin/boids /usr/libexec/xscreensaver/boids
   ```
3. Save this as `~/.local/share/applications/screensavers/boids.desktop`:
   ```
   [Desktop Entry]
   Type=Application
   Name=Boids
   Exec=/usr/libexec/xscreensaver/boids --root
   StartupNotify=false
   Terminal=false
   Categories=Screensaver;
   OnlyShowIn=XFCE;
   ```
4. Choose it as the only screensaver:
   ```
   xfconf-query -c xfce4-screensaver -n -p /saver/mode -t int -s 2
   xfconf-query -c xfce4-screensaver -n -p /saver/themes/list -a -t string -s screensavers-boids
   ```
5. Turn off other screensavers and lockers, such as XScreenSaver and light-locker, under Session and Startup. Then log out and back in.

Preview it at any time with `xfce4-screensaver-command --activate`, which also locks the screen if locking is on. Set the delay and locking in `xfce4-screensaver-preferences`. In the Power Manager, have the display turn off later than the screensaver starts, or you won't see it.

- Press a key or move the mouse well across the screen to get the password box, as small movements are ignored.
- The boids pause while the password box is up or the display is off.
- If you get locked out, run this over SSH: `pkill -x xfce4-screensav; pkill -KILL -x boids`. It unlocks the desktop, which then won't lock until you log in again.

`boids --root` also works with [XScreenSaver](https://www.jwz.org/xscreensaver/). But when the computer is busy, its password box can miss the Shift key and refuse the right password.

### Config
Flight parameters are in [`boids.h`](src/c/boids.h), and sizes and colors are at the top of [`main.c`](src/c/main.c).

## Arduino + Adafruit Matrix
I used an [Arduino Metro M0 Express](https://www.adafruit.com/product/3505) paired with an [Adafruit 32x32 RGB LED matrix](https://www.adafruit.com/product/1484), see their respective sites for setup information.

The result of a simulation of 15 boids with some color dynamics:
![boids_matrix](https://user-images.githubusercontent.com/5415113/163721409-c5a7093c-6ee5-40fc-a2da-c90d15486f74.gif)
