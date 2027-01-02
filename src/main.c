#include <SDL2/SDL.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <time.h>
#include "boids.h"
#include "check.h"
#include "wake.h"
#include "window.h"

#define WINDOW_WIDTH 1280 // size of the preview window
#define WINDOW_HEIGHT 720
#define DEFAULT_BOIDS 120
#define DEFAULT_FPS 60
#define BOID_LENGTH 105.0 // world units, for a boid right at the screen
#define PREDATOR_LENGTH 270.0
#define PALETTE_PERIOD 240.0 // seconds for the colours to drift full circle
#define STATS_INTERVAL 5.0
#define VSYNC_FRAMES 10000 // frames before waiting for the display again, see below
#define SLOW_PRESENT 0.25 // seconds to show a frame that mean the display is asleep
#define CHECKED_START 120 // frames to check at first, each one
#define CHECK_INTERVAL 1.0 // seconds between checks after that
#define MAX_RESTARTS 3 // before drawing on the CPU instead
#define RESTARTS_FORGOTTEN 60.0 // seconds of good pictures that make up for earlier restarts
#define SOFTWARE_FPS 30 // at most, when that happens
#define ARROW_SIZE 64 // pixels in the picture of a boid
#define HAWK_SIZE 160 // pixels in the picture of the predator
#define TWO_PI 6.283185307179586

struct options
{
    int count, fps, trails, software, stats, fullscreen;
    double seconds; // quit after this long, 0 for never
    unsigned long window; // X window to draw in, 0 to open our own
    const char* screenshot;
};

typedef struct options Options;

// Turns world positions into pixels
struct view
{
  double width, scale; // world width, and pixels per world unit
};

typedef struct view View;

// Triangles waiting to be drawn together in a single call
struct batch
{
    SDL_Vertex* vertices;
    int* indices;
    int vertexCount, indexCount;
};

typedef struct batch Batch;

static void usage(FILE* out)
{
    fprintf(out,
        "Usage: boids [options]\n"
        "  --count N          number of boids, 1 to %d (default %d)\n"
        "  --fps N            frame rate limit, 5 to 120 (default %d)\n"
        "  --trails           draw faint trails behind the boids\n"
        "  --software         draw on the CPU instead of the graphics card\n"
        "  --fullscreen       fill the screen instead of opening a window\n"
        "  --stats            print frame times and CPU use every %.0f seconds\n"
        "  --seconds N        quit after N seconds\n"
        "  --seed N           repeat the same flight\n"
        "  --screenshot FILE  save the last frame as a BMP\n"
        "  --root             draw in the window XScreenSaver provides\n"
        "  --window-id ID     draw in an existing X window\n"
        "Keys: F toggles full screen, Esc or Q quits.\n",
        MAX_BOIDS, DEFAULT_BOIDS, DEFAULT_FPS, STATS_INTERVAL);
}

/*
    Read a whole number option, or quit with an error
 */
static long readNumber(const char* name, const char* text, long low, long high)
{
    char* end = NULL;
    long value = text ? strtol(text, &end, 0) : 0;
    if (!text || end == text || *end || value < low || value > high)
    {
        fprintf(stderr, "boids: %s needs a number from %ld to %ld\n", name, low, high);
        exit(2);
    }
    return value;
}

static Options readOptions(int argc, char* argv[])
{
    Options options = {DEFAULT_BOIDS, DEFAULT_FPS, 0, 0, 0, 0, 0, 0, NULL};
    unsigned seed = (unsigned)time(NULL);

    for (int i = 1; i < argc; i++)
    {
        const char* arg = argv[i];
        const char* value = i + 1 < argc ? argv[i + 1] : NULL;
        // XScreenSaver hacks traditionally take a single dash
        if (arg[0] == '-' && arg[1] == '-')
            arg++;

        if (!strcmp(arg, "-count"))
            options.count = readNumber("--count", value, 1, MAX_BOIDS), i++;
        else if (!strcmp(arg, "-fps"))
            options.fps = readNumber("--fps", value, 5, 120), i++;
        else if (!strcmp(arg, "-seconds"))
            options.seconds = readNumber("--seconds", value, 1, 1000000), i++;
        else if (!strcmp(arg, "-seed"))
            seed = readNumber("--seed", value, 0, 0x7fffffff), i++;
        else if (!strcmp(arg, "-window-id"))
            options.window = readNumber("--window-id", value, 1, 0xffffffffL), i++;
        else if (!strcmp(arg, "-screenshot") && value)
            options.screenshot = value, i++;
        else if (!strcmp(arg, "-trails"))
            options.trails = 1;
        else if (!strcmp(arg, "-software"))
            options.software = 1;
        else if (!strcmp(arg, "-fullscreen"))
            options.fullscreen = 1;
        else if (!strcmp(arg, "-stats"))
            options.stats = 1;
        else if (!strcmp(arg, "-root"))
        {
            const char* id = getenv("XSCREENSAVER_WINDOW");
            if (!id)
            {
                fprintf(stderr, "boids: --root only works when started by XScreenSaver\n");
                exit(2);
            }
            options.window = readNumber("XSCREENSAVER_WINDOW", id, 1, 0xffffffffL);
        }
        else if (!strcmp(arg, "-help"))
        {
            usage(stdout);
            exit(0);
        }
        else
        {
            fprintf(stderr, "boids: unknown option %s\n", argv[i]);
            usage(stderr);
            exit(2);
        }
    }
    srand(seed);
    return options;
}

/*
    Soft color from around the color wheel. Hue goes from 0 to 1
 */
static SDL_Color wheelColor(double hue, double brightness, double alpha)
{
    double channel[3];
    for (int i = 0; i < 3; i++)
        channel[i] = 255 * brightness * (0.6 + 0.4 * cos(TWO_PI * (hue - i / 3.0)));
    SDL_Color color = {(Uint8)channel[0], (Uint8)channel[1], (Uint8)channel[2], (Uint8)(255 * alpha)};
    return color;
}

/*
    Is this point in the arrow? u goes from tail to nose and v out from the
    middle, as the shape is the same on both sides
 */
static int inArrow(double u, double v)
{
    double edge = 0.36 * (0.95 - u) / 0.9; // wide at the tail, pointed at the nose
    double notch = 0.05 + 0.27 * (1 - v / 0.36); // cut out of the tail
    return v < edge && u > notch;
}

/*
    Is this point in the hawk? Same directions as the arrow
 */
static int inHawk(double u, double v)
{
    // one side of its outline, from beak to tail
    static const double outline[][2] = {
        {0.97, 0}, {0.90, 0.035}, {0.80, 0.045}, {0.74, 0.10}, {0.76, 0.23}, {0.69, 0.33}, {0.36, 0.49},
        {0.47, 0.33}, {0.45, 0.22}, {0.49, 0.11}, {0.40, 0.055}, {0.25, 0.04}, {0.05, 0.13}, {0.10, 0}};
    int corners = sizeof(outline) / sizeof(outline[0]);
    int inside = 0;
    // count the edges crossed on the way out of the shape
    for (int i = 0, j = corners - 1; i < corners; j = i++)
    {
        const double *a = outline[i], *b = outline[j];
        if ((a[1] > v) != (b[1] > v) && u < a[0] + (b[0] - a[0]) * (v - a[1]) / (b[1] - a[1]))
            inside = !inside;
    }
    return inside;
}

/*
    Draw a smooth white shape in a square of the surface
 */
static void drawShape(SDL_Surface* surface, int left, int size, int (*inShape)(double u, double v))
{
    for (int y = 0; y < size; y++)
    {
        Uint8* row = (Uint8*)surface->pixels + y * surface->pitch + 4 * left;
        for (int x = 0; x < size; x++)
        {
            // count how many of 8x8 points within the pixel are in the shape
            int inside = 0;
            for (int s = 0; s < 64; s++)
            {
                double u = (x + (s % 8 + 0.5) / 8) / size;
                double v = fabs((y + (s / 8 + 0.5) / 8) / size - 0.5);
                inside += inShape(u, v);
            }
            row[4 * x] = row[4 * x + 1] = row[4 * x + 2] = 255;
            row[4 * x + 3] = (Uint8)(inside * 255 / 64);
        }
    }
}

/*
    Draw the arrow and the hawk once, side by side, to be tinted and reused.
    Sharing a texture lets everything be drawn in one go, in order of depth
 */
static SDL_Texture* drawPictures(SDL_Renderer* rend)
{
    SDL_Surface* surface = SDL_CreateRGBSurfaceWithFormat(0, ARROW_SIZE + HAWK_SIZE, HAWK_SIZE, 32, SDL_PIXELFORMAT_RGBA32);
    if (!surface)
        return NULL;
    drawShape(surface, 0, ARROW_SIZE, inArrow);
    drawShape(surface, ARROW_SIZE, HAWK_SIZE, inHawk);
    SDL_Texture* texture = SDL_CreateTextureFromSurface(rend, surface);
    SDL_FreeSurface(surface);
    if (texture)
        SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
    return texture;
}

static void addVertex(Batch* batch, double x, double y, SDL_Color color, double u, double v)
{
    SDL_Vertex* vertex = &batch->vertices[batch->vertexCount++];
    vertex->position.x = (float)x;
    vertex->position.y = (float)y;
    vertex->color = color;
    vertex->tex_coord.x = (float)u;
    vertex->tex_coord.y = (float)v;
}

static void addQuad(Batch* batch, int a, int b, int c, int d)
{
    int corners[6] = {a, b, c, c, b, d};
    for (int i = 0; i < 6; i++)
        batch->indices[batch->indexCount++] = corners[i];
}

/*
    Find where a world position is on screen, in pixels. z becomes how big
    things look there, in pixels per world unit
 */
static Vector3D project(View* view, Vector3D position)
{
    double near = perspective(position.z);
    Vector3D result;
    result.x = (view->width / 2 + (position.x - view->width / 2) * near) * view->scale;
    result.y = (WORLD_HEIGHT / 2 + (position.y - WORLD_HEIGHT / 2) * near) * view->scale;
    result.z = near * view->scale;
    return result;
}

/*
    Add an arrow or a hawk pointing along the nose, shorter if it's flying
    towards or away from us
 */
static void addFlyer(Batch* batch, View* view, Vector3D position, Vector3D velocity, double nose, double size, int hawk, SDL_Color color)
{
    Vector3D here = project(view, position);
    double slant = hypot(velocity.x, velocity.y) / (length(velocity) + 1e-6);
    double ux = cos(nose) * size * here.z / 2;
    double uy = sin(nose) * size * here.z / 2;
    double dx = ux * slant, dy = uy * slant; // half the length, and ux, uy half the width
    double x = here.x, y = here.y;
    // where its picture is in the texture
    double split = ARROW_SIZE / (double)(ARROW_SIZE + HAWK_SIZE);
    double left = hawk ? split : 0, right = hawk ? 1 : split;
    double bottom = hawk ? 1 : ARROW_SIZE / (double)HAWK_SIZE;
    int first = batch->vertexCount;
    addVertex(batch, x - dx + uy, y - dy - ux, color, left, 0);
    addVertex(batch, x + dx + uy, y + dy - ux, color, right, 0);
    addVertex(batch, x - dx - uy, y - dy + ux, color, left, bottom);
    addVertex(batch, x + dx - uy, y + dy + ux, color, right, bottom);
    addQuad(batch, first, first + 1, first + 2, first + 3);
}

/*
    Add a ribbon through the trail that fades towards its end and its sides
 */
static void addTrail(Batch* batch, View* view, Vector3D position, Vector3D* trail, double width, SDL_Color color)
{
    SDL_Color clear = color;
    clear.a = 0;
    double nx = 0, ny = 0;
    int first = batch->vertexCount;
    for (int i = 0; i <= TRAIL_LENGTH; i++)
    {
        Vector3D here = project(view, i ? trail[i - 1] : position);
        Vector3D next = i < TRAIL_LENGTH ? project(view, trail[i]) : here;
        double dx = here.x - next.x, dy = here.y - next.y;
        double dist = hypot(dx, dy);
        if (dist > 1e-3) // otherwise keep the last direction
        {
            nx = -dy / dist;
            ny = dx / dist;
        }
        double life = 1 - i / (double)TRAIL_LENGTH;
        double half = width * here.z * (0.3 + 0.7 * life) / 2;
        double x = here.x, y = here.y;
        SDL_Color middle = color;
        middle.a = (Uint8)(color.a * life * life);
        addVertex(batch, x + nx * half, y + ny * half, clear, 0, 0);
        addVertex(batch, x, y, middle, 0, 0);
        addVertex(batch, x - nx * half, y - ny * half, clear, 0, 0);
        if (i)
        {
            int row = first + 3 * i;
            addQuad(batch, row - 3, row - 2, row, row + 1);
            addQuad(batch, row - 2, row - 1, row + 1, row + 2);
        }
    }
}

static int byDepth(const void* a, const void* b)
{
    double za = (*(Boid* const*)a)->position.z, zb = (*(Boid* const*)b)->position.z;
    return (za > zb) - (za < zb);
}

static int drawBatch(SDL_Renderer* rend, SDL_Texture* texture, Batch* batch)
{
    int ret = 0;
    if (batch->indexCount)
        ret = SDL_RenderGeometry(rend, texture, batch->vertices, batch->vertexCount, batch->indices, batch->indexCount);
    batch->vertexCount = batch->indexCount = 0;
    return ret;
}

/*
    Draw one frame. Returns zero on success else non-zero
 */
static int drawFlock(SDL_Renderer* rend, SDL_Texture* pictures, Flock* flock, Boid** order, Batch* batch, int trails, double scale)
{
    View view = {flock->width, scale};
    double drift = flock->time / PALETTE_PERIOD;
    Predator* predator = &flock->predator;
    SDL_Color predatorColor = {255, 56, 48, 255};
    int ret = 0;

    SDL_SetRenderDrawBlendMode(rend, SDL_BLENDMODE_BLEND); // trails need this to fade
    SDL_SetRenderDrawColor(rend, 4, 5, 14, 255);
    // Not SDL_RenderClear: with nouveau, each clear makes every later frame a
    // little slower, and after thousands of them the desktop can freeze
    SDL_RenderFillRect(rend, NULL);

    for (int i = 0; i < flock->count; i++)
        order[i] = &flock->boids[i];
    qsort(order, flock->count, sizeof(Boid*), byDepth); // far ones first

    for (int pass = trails ? 0 : 1; pass < 2; pass++)
    {
        for (int i = 0; i < flock->count; i++)
        {
            Boid* boid = order[i];
            double depth = boid->position.z / WORLD_DEPTH;
            double hue = boid->nose / TWO_PI + drift;
            double brightness = 0.35 + 0.65 * depth;
            brightness += (1 - brightness) * boid->panic;
            if (pass == 0)
                addTrail(batch, &view, boid->position, boid->trail, BOID_LENGTH * 0.3, wheelColor(hue, brightness, 0.3));
            else
                addFlyer(batch, &view, boid->position, boid->velocity, boid->nose, BOID_LENGTH, 0, wheelColor(hue, brightness, 1));
        }
        if (predator->active)
        {
            predatorColor.a = pass ? 255 : 80;
            if (pass == 0)
                addTrail(batch, &view, predator->position, predator->trail, PREDATOR_LENGTH * 0.3, predatorColor);
            else
                addFlyer(batch, &view, predator->position, predator->velocity, predator->nose, PREDATOR_LENGTH, 1, predatorColor);
        }
        ret |= drawBatch(rend, pass ? pictures : NULL, batch);
    }
    return ret;
}

static int saveScreenshot(SDL_Renderer* rend, int width, int height, const char* file)
{
    SDL_Surface* surface = SDL_CreateRGBSurfaceWithFormat(0, width, height, 32, SDL_PIXELFORMAT_ARGB8888);
    int ret = !surface
        || SDL_RenderReadPixels(rend, NULL, SDL_PIXELFORMAT_ARGB8888, surface->pixels, surface->pitch)
        || SDL_SaveBMP(surface, file);
    SDL_FreeSurface(surface);
    return ret;
}

/*
    Get ready to draw in the window. Returns zero on success else non-zero
 */
static int openRenderer(SDL_Window* win, int software, SDL_Renderer** rend, SDL_Texture** pictures)
{
    // prefer the graphics card, but carry on without it
    if (!software)
    {
        // With nouveau, starting with OpenGL sometimes sends the graphics card
        // broken commands, which garbles the screens. OpenGL ES may do so less often.
        // SDL uses another driver if this one doesn't work. See check.c too.
        SDL_SetHint(SDL_HINT_RENDER_DRIVER, "opengles2");
        *rend = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    }
    if (!*rend)
        *rend = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    if (*rend)
        *pictures = drawPictures(*rend);
    return !*pictures;
}

static double now(void)
{
    return SDL_GetPerformanceCounter() / (double)SDL_GetPerformanceFrequency();
}

static double cpuSeconds(void)
{
    struct rusage used;
    getrusage(RUSAGE_SELF, &used);
    return used.ru_utime.tv_sec + used.ru_stime.tv_sec + (used.ru_utime.tv_usec + used.ru_stime.tv_usec) / 1e6;
}

static int fail(const char* what)
{
    fprintf(stderr, "boids: %s: %s\n", what, SDL_GetError());
    SDL_Quit();
    return 1;
}

int main(int argc, char* argv[])
{
    prctl(PR_SET_NAME, "boids"); // it's "exe" after a restart, which pkill wouldn't find
    Options options = readOptions(argc, argv);
    int restarts = timesRestarted();
    if (restarts >= MAX_RESTARTS && !options.software)
    {
        options.software = 1;
        if (options.fps > SOFTWARE_FPS)
            options.fps = SOFTWARE_FPS;
    }

    SDL_SetHint(SDL_HINT_VIDEO_ALLOW_SCREENSAVER, "1"); // SDL blocks screensavers otherwise
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "linear");
    if (options.software)
        SDL_SetHint(SDL_HINT_FRAMEBUFFER_ACCELERATION, "0"); // or SDL shows the picture with OpenGL
    if (options.window)
    {
        SDL_SetHint(SDL_HINT_VIDEODRIVER, "x11");
        SDL_SetHint(SDL_HINT_VIDEO_FOREIGN_WINDOW_OPENGL, options.software ? "0" : "1");
        // Die at once when told to stop. SDL would wait for the next event, but
        // the window may be gone by then, and drawing in it can block forever.
        SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
        resumeOnWake();
    }

    // returns zero on success else non-zero
    if (SDL_Init(SDL_INIT_VIDEO) != 0)
        return fail("can't start SDL");

    SDL_Window* win;
    if (options.window)
    {
        unsigned long inside = openInside(options.window);
        win = inside ? SDL_CreateWindowFrom((void*)inside) : NULL;
    }
    else
        win = SDL_CreateWindow("Boids", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, WINDOW_WIDTH, WINDOW_HEIGHT,
            SDL_WINDOW_RESIZABLE | (options.fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0));
    if (!win)
        return fail("can't open a window");

    SDL_Renderer* rend = NULL;
    SDL_Texture* pictures = NULL;
    if (openRenderer(win, options.software, &rend, &pictures))
        return fail("can't draw in the window");

    int width, height;
    SDL_GetRendererOutputSize(rend, &width, &height);
    if (width < 1 || height < 1)
        return fail("the window has no size");

    Flock flock;
    Batch batch = {0};
    int shapes = options.count + 1; // the predator too
    Boid** order = malloc(options.count * sizeof(Boid*));
    batch.vertices = malloc(shapes * 3 * (TRAIL_LENGTH + 1) * sizeof(SDL_Vertex));
    batch.indices = malloc(shapes * 12 * TRAIL_LENGTH * sizeof(int));
    if (initFlock(&flock, options.count, WORLD_HEIGHT * width / height) || !order || !batch.vertices || !batch.indices)
    {
        SDL_SetError("out of memory");
        return fail("can't create the flock");
    }

    if (options.window || options.fullscreen)
        SDL_ShowCursor(SDL_DISABLE);
    if (options.stats)
    {
        SDL_RendererInfo info;
        SDL_GetRendererInfo(rend, &info);
        printf("%dx%d, %d boids, %s renderer\n", width, height, options.count, info.name);
        fflush(stdout);
    }

    double frame = 1.0 / options.fps;
    double start = now(), last = start, deadline = start;
    double statsStart = start, statsCpu = cpuSeconds(), work = 0, worst = 0, longest = 0;
    int frames = 0, unsynced = 0, slowFrames = 0, close = 0, status = 0;

    SDL_RendererInfo used;
    int checking = !SDL_GetRendererInfo(rend, &used) && !(used.flags & SDL_RENDERER_SOFTWARE);
    int checks = 0, wrong = 0;
    double lastCheck = 0;
    // the middle of the arrow
    SDL_FPoint white = {0.6f * ARROW_SIZE / (ARROW_SIZE + HAWK_SIZE), 0.5f * ARROW_SIZE / HAWK_SIZE};

    // animation loop
    while (!close)
    {
        SDL_Event event;
        while (SDL_PollEvent(&event))
        {
            if (event.type == SDL_QUIT)
                close = 1;
            else if (event.type == SDL_KEYDOWN && !options.window)
            {
                SDL_Keycode key = event.key.keysym.sym;
                if (key == SDLK_ESCAPE || key == SDLK_q)
                    close = 1;
                else if (key == SDLK_f && !event.key.repeat)
                {
                    options.fullscreen = !options.fullscreen;
                    SDL_SetWindowFullscreen(win, options.fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
                    SDL_ShowCursor(options.fullscreen ? SDL_DISABLE : SDL_ENABLE);
                }
            }
        }

        followParent();
        int w, h;
        SDL_GetRendererOutputSize(rend, &w, &h);
        if (w > 0 && h > 0 && (w != width || h != height))
        {
            width = w;
            height = h;
            resizeFlock(&flock, WORLD_HEIGHT * width / height);
        }

        double begin = now();
        double step = begin - last;
        last = begin;
        if (step > longest)
            longest = step;
        updateFlock(&flock, step > 0.1 ? 0.1 : step); // don't jump after a pause
        if (checking && (checks < CHECKED_START || begin - lastCheck >= CHECK_INTERVAL))
        {
            checks++;
            lastCheck = begin;
            if (pictureIsWrong(rend, pictures, white))
            {
                wrong = 1; // so don't show it
                break;
            }
        }
        if (drawFlock(rend, pictures, &flock, order, &batch, options.trails, height / WORLD_HEIGHT))
        {
            status = 1;
            fprintf(stderr, "boids: can't draw: %s\n", SDL_GetError());
            break;
        }
        double spent = now() - begin;
        work += spent;
        if (spent > worst)
            worst = spent;
        frames++;

        if (options.seconds && begin - start >= options.seconds)
        {
            close = 1;
            if (options.screenshot && saveScreenshot(rend, width, height, options.screenshot))
            {
                status = 1;
                fprintf(stderr, "boids: can't save the screenshot: %s\n", SDL_GetError());
            }
        }
        double shown = now();
        SDL_RenderPresent(rend);
        double time = now();

        // While the display sleeps, waiting for it allows only a frame a second,
        // which looks very slow over remote desktop. So stop waiting for a while,
        // then try again. One slow frame may just be us being paused.
        slowFrames = time - shown > SLOW_PRESENT ? slowFrames + 1 : 0;
        if (slowFrames == 2 && !unsynced)
        {
            SDL_RenderSetVSync(rend, 0);
            unsynced = VSYNC_FRAMES;
        }
        else if (unsynced && --unsynced == 0)
        {
            SDL_RenderSetVSync(rend, 1);
            slowFrames = 0;
        }

        if (options.stats && time - statsStart >= STATS_INTERVAL)
        {
            double cpu = cpuSeconds();
            struct rusage used;
            getrusage(RUSAGE_SELF, &used);
            printf("%.1f fps, work %.2f ms (worst %.2f), longest gap %.1f ms, cpu %.1f%%, peak memory %ld MB\n",
                frames / (time - statsStart), 1000 * work / frames, 1000 * worst, 1000 * longest,
                100 * (cpu - statsCpu) / (time - statsStart), used.ru_maxrss / 1024);
            fflush(stdout);
            statsStart = time;
            statsCpu = cpu;
            work = worst = longest = 0;
            frames = 0;
        }

        // wait for the next frame, and don't try to catch up if we're late
        deadline += frame;
        if (deadline < time)
            deadline = time;
        else
            SDL_Delay((Uint32)(1000 * (deadline - time)));
    }

    if (wrong)
    {
        restarts = now() - start >= RESTARTS_FORGOTTEN ? 1 : restarts + 1;
        fprintf(stderr, "boids: the picture is wrong, so starting again%s\n", restarts >= MAX_RESTARTS ? ", on the CPU" : "");
        restart(argv, restarts);
        status = 1;
    }

    freeFlock(&flock);
    free(order);
    free(batch.vertices);
    free(batch.indices);
    SDL_DestroyTexture(pictures);
    SDL_DestroyRenderer(rend);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return status;
}
