#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "check.h"
#include "wake.h"

#define SQUARE 8 // pixels
#define TOLERANCE 16 // out of 255, as some screens have fewer colours
#define RESTARTED "BOIDS_RESTARTED" // passes the count on to the next start

static int matches(const Uint8* pixel, SDL_Color color)
{
    return abs(pixel[0] - color.r) <= TOLERANCE && abs(pixel[1] - color.g) <= TOLERANCE
        && abs(pixel[2] - color.b) <= TOLERANCE;
}

/*
    Does what we draw come out wrong?

    With the nouveau driver, a start sometimes goes wrong and nothing we draw
    arrives. SDL doesn't notice, and the screen shows whatever was in that
    memory before, such as somebody's open windows over the lock screen.

    So draw a plain square and one from the pictures, and read them back. The
    colours differ each time, so that old ones don't count. white is a solid
    spot in the pictures. Draw the whole frame after this, to cover them.
 */
int pictureIsWrong(SDL_Renderer* rend, SDL_Texture* pictures, SDL_FPoint white)
{
    static int turn;
    static const SDL_Color colors[] = {{224, 32, 96, 255}, {32, 96, 224, 255}, {96, 224, 32, 255}};
    SDL_Color plain = colors[turn], tinted = colors[(turn + 1) % 3];
    turn = (turn + 1) % 3;

    SDL_Rect left = {0, 0, SQUARE, SQUARE}, both = {0, 0, 2 * SQUARE, SQUARE};
    SDL_Vertex corners[4];
    int order[6] = {0, 1, 2, 2, 1, 3};
    for (int i = 0; i < 4; i++)
    {
        corners[i].position.x = i % 2 ? 2 * SQUARE : SQUARE;
        corners[i].position.y = i / 2 ? SQUARE : 0;
        corners[i].color = tinted;
        corners[i].tex_coord = white;
    }
    SDL_SetRenderDrawColor(rend, plain.r, plain.g, plain.b, 255);

    Uint8 pixels[SQUARE][2 * SQUARE][4];
    if (SDL_RenderFillRect(rend, &left) || SDL_RenderGeometry(rend, pictures, corners, 4, order, 6)
        || SDL_RenderReadPixels(rend, &both, SDL_PIXELFORMAT_RGBA32, pixels, sizeof(pixels[0])))
        return 0; // can't tell

    return !matches(pixels[SQUARE / 2][SQUARE / 2], plain) || !matches(pixels[SQUARE / 2][SQUARE * 3 / 2], tinted);
}

/*
    How many times we have started again in a row
 */
int timesRestarted(void)
{
    const char* times = getenv(RESTARTED);
    return times ? atoi(times) : 0;
}

/*
    Start the whole program again in this process, as the screensaver expects
    it to keep its number. Only making a new renderer has frozen the desktop
    with nouveau. Returns only if it failed
 */
void restart(char* argv[], int times)
{
    char text[16];
    snprintf(text, sizeof(text), "%d", times);
    setenv(RESTARTED, text, 1);
    stopResuming(); // the new start makes its own

    // let go of the display and the graphics card
    for (int fd = sysconf(_SC_OPEN_MAX) > 1024 ? 1023 : (int)sysconf(_SC_OPEN_MAX) - 1; fd > STDERR_FILENO; fd--)
        fcntl(fd, F_SETFD, FD_CLOEXEC);
    execv("/proc/self/exe", argv);
    perror("boids: can't start again");
}
