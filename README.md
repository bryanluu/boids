# boids
This project simulates a flock of 'boids', or digital birds (or fish). Inspired by this [Boids lab](https://people.ece.cornell.edu/land/courses/ece4760/labs/s2021/Boids/Boids.html) from Cornell University.

![A flock of colorful arrows forming swarms, and a red hawk scattering them](docs/boids.gif)

It is written in C with SDL, and runs in a window, full screen, or as a screensaver on Linux.

## Where it runs
| | Window or full screen | Screensaver |
|---|---|---|
| Linux Mint 22.3 Xfce | Tested | Tested |
| Linux Mint 21 or newer, Xfce edition | Should work | Should work |
| Ubuntu or Xubuntu 22.04 or newer | Should work | Should work, with Xfce |
| Debian 13 or newer | Should work | Should work, with Xfce |
| Fedora 40 or newer | Should work | Should work, with Xfce |
| Arch Linux, Manjaro | Should work | Should work, with Xfce |
| Other Linux desktops, such as Cinnamon, GNOME and KDE | Should work | Not with these steps |
| macOS, Windows | Not tested | No |

"Should work" means the distribution has new enough packages, but nobody has tried it yet. The screensaver needs an X11 session, not Wayland. On other X11 desktops, [XScreenSaver](#screensaver) may work instead.

It was tested on a 2009 iMac with a Core 2 Duo, 4 GB of memory and a GeForce 9400M, at 1920x1200. It used about 5% of the CPU there, so most computers since should manage. Without a working graphics driver it draws on the CPU, which is much slower.

## Dependencies
- `clang` or `gcc`, and `make`
- SDL 2.0.18 or newer, and the X11 libraries `libX11` and `libXext`
- For the screensaver, [xfce4-screensaver](https://docs.xfce.org/apps/xfce4-screensaver/start) 4.16 or newer

| | Install with |
|---|---|
| Mint, Ubuntu, Debian | `sudo apt install build-essential libsdl2-dev libxext-dev xfce4-screensaver` |
| Fedora | `sudo dnf install gcc make SDL2-devel libXext-devel xfce4-screensaver` |
| Arch, Manjaro | `sudo pacman -S base-devel sdl2-compat libxext xfce4-screensaver` |

## Run
- Run `make` at the root, then `bin/boids` to open a window
- Press `F` to toggle full screen, and `Esc` or `Q` to quit
- `bin/boids --help` lists the options, such as `--count 60`, `--fps 30` or `--trails`

A boid's color shows its bearing, so boids flying the same way match, and a flock shimmers as it turns. Groups swoop towards and away from the screen, and nearer ones look bigger, brighter and faster. Each boid has its own pace and sociability, and groups drift between swarming and scattering, so flocks keep forming and dissolving. Every minute or so a red hawk comes by and scatters them.

## Screensaver
These steps are for the Xfce desktop on X11. See [where it runs](#where-it-runs).

1. Run `make install`, which copies the program to `~/.local/bin` and adds "Boids" to the screensaver list
2. Run the `sudo` command it prints, once. xfce4-screensaver only runs programs from a few system folders, so this links to Boids from one of them
3. Choose "Boids" in `xfce4-screensaver-preferences`
4. Turn off other screensavers and lockers, such as XScreenSaver and light-locker, under Session and Startup. Then log out and back in.

Preview it at any time with `xfce4-screensaver-command --activate`, which also locks the screen if locking is on. The delay and locking are in the preferences too. In the Power Manager, have the display turn off later than the screensaver starts, or you won't see it.

- Press a key or move the mouse well across the screen to get the password box, as small movements are ignored.
- The boids pause while the password box is up or the display is off.
- If you get locked out, run this over SSH: `pkill -x xfce4-screensav; pkill -KILL -x boids`. It unlocks the desktop, which then won't lock until you log in again.

`boids --root` also works with [XScreenSaver](https://www.jwz.org/xscreensaver/). But when the computer is busy, its password box can miss the Shift key and refuse the right password.

To uninstall, choose another screensaver, then run `make uninstall` and the `sudo` command it prints.

## Config
Flight parameters are in [`boids.h`](src/boids.h), and sizes and colors are at the top of [`main.c`](src/main.c).

## License
[MIT](LICENSE)
