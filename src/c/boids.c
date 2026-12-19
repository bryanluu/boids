#include <math.h>
#include <stdlib.h>
#include "boids.h"

#define TWO_PI 6.283185307179586

/*
    Random number between low and high
 */
static double randomBetween(double low, double high)
{
    return low + (high - low) * (rand() / (double)RAND_MAX);
}

static double clamp(double x, double low, double high)
{
    return x < low ? low : (x > high ? high : x);
}

/*
    Fill a trail with a single point, so it starts with no length
 */
static void resetTrail(Vector3D* trail, Vector3D position)
{
    for (int i = 0; i < TRAIL_LENGTH; i++)
        trail[i] = position;
}

static void pushTrail(Vector3D* trail, Vector3D position)
{
    for (int i = TRAIL_LENGTH - 1; i > 0; i--)
        trail[i] = trail[i - 1];
    trail[0] = position;
}

/*
    Place the given Boid somewhere randomly along the screen
 */
static void placeBoid(Boid* boid, double width)
{
    double heading = randomBetween(0, TWO_PI);
    double speed = randomBetween(MIN_SPEED, MAX_SPEED);

    boid->position.x = randomBetween(0, width);
    boid->position.y = randomBetween(0, WORLD_HEIGHT);
    boid->position.z = randomBetween(0, WORLD_DEPTH);
    boid->velocity.x = speed * cos(heading);
    boid->velocity.y = speed * sin(heading);
    boid->velocity.z = 0;
    boid->hueX = cos(heading);
    boid->hueY = sin(heading);
    boid->panic = 0;
    boid->next = -1;
    resetTrail(boid->trail, boid->position);
}

/*
    Create a flock. Returns zero on success else non-zero
 */
int initFlock(Flock* flock, int count, double width)
{
    flock->count = count;
    flock->time = 0;
    flock->trailTimer = 0;
    flock->cells = NULL;
    flock->columns = flock->rows = 0;
    flock->width = width;
    flock->boids = malloc(count * sizeof(Boid));
    if (!flock->boids)
        return 1;
    flock->groups = (int)clamp(count / BOIDS_PER_GROUP, MIN_GROUPS, MAX_GROUPS);
    for (int i = 0; i < count; i++)
    {
        placeBoid(&flock->boids[i], width);
        flock->boids[i].group = i % flock->groups;
    }

    flock->predator.active = 0;
    flock->predator.timer = randomBetween(PREDATOR_MIN_WAIT, PREDATOR_MAX_WAIT);

    resizeFlock(flock, width);
    return flock->cells == NULL;
}

/*
    Fit the flock to a new world width
 */
void resizeFlock(Flock* flock, double width)
{
    int columns = (int)(width / VISIBLE_RANGE) + 1;
    int rows = (int)(WORLD_HEIGHT / VISIBLE_RANGE) + 1;
    int* cells = realloc(flock->cells, columns * rows * sizeof(int));
    if (!cells)
        return; // keep the old size

    flock->cells = cells;
    flock->columns = columns;
    flock->rows = rows;
    flock->width = width;
}

void freeFlock(Flock* flock)
{
    free(flock->boids);
    free(flock->cells);
    flock->boids = NULL;
    flock->cells = NULL;
}

static int cellColumn(Flock* flock, double x)
{
    return (int)clamp(x / VISIBLE_RANGE, 0, flock->columns - 1);
}

static int cellRow(Flock* flock, double y)
{
    return (int)clamp(y / VISIBLE_RANGE, 0, flock->rows - 1);
}

/*
    Sort boids into grid cells, so each one only looks at those nearby
 */
static void fillGrid(Flock* flock)
{
    for (int i = 0; i < flock->columns * flock->rows; i++)
        flock->cells[i] = -1;
    for (int i = 0; i < flock->count; i++)
    {
        Boid* boid = &flock->boids[i];
        int cell = cellRow(flock, boid->position.y) * flock->columns + cellColumn(flock, boid->position.x);
        boid->next = flock->cells[cell];
        flock->cells[cell] = i;
    }
}

/*
    Make Boid avoid screen edges
 */
static void avoidEdges(Boid* boid, double width, double ticks)
{
    double turn = TURN_FACTOR * ticks;
    if (boid->position.x < MARGIN)
        boid->velocity.x += turn;
    if (boid->position.x > width - MARGIN)
        boid->velocity.x -= turn;
    if (boid->position.y < MARGIN)
        boid->velocity.y += turn;
    if (boid->position.y > WORLD_HEIGHT - MARGIN)
        boid->velocity.y -= turn;
    if (boid->position.z < DEPTH_MARGIN)
        boid->velocity.z += FLUTTER_FACTOR * ticks;
    if (boid->position.z > WORLD_DEPTH - DEPTH_MARGIN)
        boid->velocity.z -= FLUTTER_FACTOR * ticks;
}

/*
    Ensure Boid speed remains within range
 */
static void constrainSpeed(Boid* boid)
{
    double speed = hypot(boid->velocity.x, boid->velocity.y);
    double max = MAX_SPEED + (PANIC_SPEED - MAX_SPEED) * boid->panic;
    if (speed < 1e-6)
    {
        boid->velocity.x = MIN_SPEED;
        boid->velocity.y = 0;
    }
    else if (speed > max || speed < MIN_SPEED)
    {
        double wanted = speed > max ? max : MIN_SPEED;
        boid->velocity.x *= wanted / speed;
        boid->velocity.y *= wanted / speed;
    }
    boid->velocity.z = clamp(boid->velocity.z, -MAX_DEPTH_SPEED, MAX_DEPTH_SPEED);
}

/*
    Constrain Boid to always stay within the world
 */
static void constrainPosition(Boid* boid, double width)
{
    boid->position.x = clamp(boid->position.x, 0, width);
    boid->position.y = clamp(boid->position.y, 0, WORLD_HEIGHT);
    boid->position.z = clamp(boid->position.z, 0, WORLD_DEPTH);
}

/*
    Avoid neighboring boids, and match and follow those of the same group
 */
static void flyWithFlock(Flock* flock, Boid* boid, double ticks)
{
    Vector3D closeness, avgPosition, avgVelocity;
    double hueX = 0, hueY = 0;
    int neighbors = 0;
    zero(&closeness);
    zero(&avgPosition);
    zero(&avgVelocity);

    int column = cellColumn(flock, boid->position.x);
    int row = cellRow(flock, boid->position.y);
    for (int r = row - 1; r <= row + 1; r++)
    {
        for (int c = column - 1; c <= column + 1; c++)
        {
            if (r < 0 || c < 0 || r >= flock->rows || c >= flock->columns)
                continue;
            for (int i = flock->cells[r * flock->columns + c]; i >= 0; i = flock->boids[i].next)
            {
                Boid* other = &flock->boids[i];
                if (other == boid)
                    continue;
                Vector3D diff = sub(boid->position, other->position);
                double squared = dot(diff, diff);
                if (squared > VISIBLE_RANGE * VISIBLE_RANGE)
                    continue;
                if (squared < PROTECTED_RANGE * PROTECTED_RANGE)
                    closeness = add(closeness, diff);
                if (other->group != boid->group)
                    continue;
                avgPosition = add(avgPosition, other->position);
                avgVelocity = add(avgVelocity, other->velocity);
                hueX += other->hueX;
                hueY += other->hueY;
                neighbors++;
            }
        }
    }

    boid->velocity = add(boid->velocity, multiply(closeness, AVOID_FACTOR * ticks));
    if (neighbors > 0)
    {
        avgPosition = multiply(avgPosition, 1.0 / neighbors);
        avgVelocity = multiply(avgVelocity, 1.0 / neighbors);
        boid->velocity = add(boid->velocity, multiply(sub(avgVelocity, boid->velocity), MATCHING_FACTOR * ticks));
        boid->velocity = add(boid->velocity, multiply(sub(avgPosition, boid->position), CENTERING_FACTOR * ticks));
        boid->hueX += (hueX / neighbors - boid->hueX) * HUE_FLOCK_FACTOR * ticks;
        boid->hueY += (hueY / neighbors - boid->hueY) * HUE_FLOCK_FACTOR * ticks;
    }

    double speed = hypot(boid->velocity.x, boid->velocity.y) + 1e-6;
    boid->hueX += (boid->velocity.x / speed - boid->hueX) * HUE_HEADING_FACTOR * ticks;
    boid->hueY += (boid->velocity.y / speed - boid->hueY) * HUE_HEADING_FACTOR * ticks;
}

/*
    Stray a little, sideways and between depths, for nice effect
 */
static void flutter(Boid* boid, double ticks)
{
    double size = sqrt(ticks); // keeps the spread the same at any frame rate
    boid->velocity.x += randomBetween(-WANDER_FACTOR, WANDER_FACTOR) * size;
    boid->velocity.y += randomBetween(-WANDER_FACTOR, WANDER_FACTOR) * size;
    boid->velocity.z += randomBetween(-FLUTTER_FACTOR, FLUTTER_FACTOR) * size;
}

/*
    Flee from the predator, harder the closer it is
 */
static void fleePredator(Boid* boid, Predator* predator, double ticks)
{
    double fear = 0;
    if (predator->active)
    {
        double dx = boid->position.x - predator->position.x;
        double dy = boid->position.y - predator->position.y;
        double dist = hypot(dx, dy) + 1e-6;
        if (dist < PREDATOR_RANGE)
        {
            fear = 1 - dist / PREDATOR_RANGE;
            boid->velocity.x += dx / dist * fear * PREDATOR_FACTOR * ticks;
            boid->velocity.y += dy / dist * fear * PREDATOR_FACTOR * ticks;
        }
    }
    if (fear > boid->panic)
        boid->panic = fear;
    else
        boid->panic *= pow(0.975, ticks); // calm down slowly
}

/*
    Bring the predator in, steer it to the nearest boid, and send it off
 */
static void updatePredator(Flock* flock, double seconds, double ticks)
{
    Predator* predator = &flock->predator;
    predator->timer -= seconds;

    if (!predator->active)
    {
        if (predator->timer > 0)
            return;
        int left = rand() % 2;
        predator->active = 1;
        predator->timer = PREDATOR_STAY;
        predator->position.x = left ? -200 : flock->width + 200;
        predator->position.y = randomBetween(0.2, 0.8) * WORLD_HEIGHT;
        predator->position.z = WORLD_DEPTH;
        predator->velocity.x = left ? PREDATOR_SPEED : -PREDATOR_SPEED;
        predator->velocity.y = predator->velocity.z = 0;
        resetTrail(predator->trail, predator->position);
    }

    if (predator->timer > 0)
    {
        double best = INFINITY, dx = 0, dy = 0;
        for (int i = 0; i < flock->count; i++)
        {
            double x = flock->boids[i].position.x - predator->position.x;
            double y = flock->boids[i].position.y - predator->position.y;
            if (x * x + y * y < best)
            {
                best = x * x + y * y;
                dx = x;
                dy = y;
            }
        }
        double dist = sqrt(dx * dx + dy * dy) + 1e-6;
        predator->velocity.x += (dx / dist * PREDATOR_SPEED - predator->velocity.x) * PREDATOR_TURN * ticks;
        predator->velocity.y += (dy / dist * PREDATOR_SPEED - predator->velocity.y) * PREDATOR_TURN * ticks;
    }
    double speed = hypot(predator->velocity.x, predator->velocity.y);
    if (speed < 1e-6)
    {
        predator->velocity.x = PREDATOR_SPEED;
        speed = PREDATOR_SPEED;
    }
    predator->velocity = multiply(predator->velocity, PREDATOR_SPEED / speed);
    predator->position = add(predator->position, multiply(predator->velocity, ticks));

    // once its time is up it flies straight on, and is gone when out of sight
    double out = 600;
    if (predator->timer <= 0 && (predator->position.x < -out || predator->position.x > flock->width + out
        || predator->position.y < -out || predator->position.y > WORLD_HEIGHT + out))
    {
        predator->active = 0;
        predator->timer = randomBetween(PREDATOR_MIN_WAIT, PREDATOR_MAX_WAIT);
    }
}

/*
    Move the whole flock forward in time
 */
void updateFlock(Flock* flock, double seconds)
{
    double ticks = seconds * TICKS_PER_SECOND;
    flock->time += seconds;

    updatePredator(flock, seconds, ticks);
    fillGrid(flock);
    for (int i = 0; i < flock->count; i++)
    {
        Boid* boid = &flock->boids[i];
        flyWithFlock(flock, boid, ticks);
        fleePredator(boid, &flock->predator, ticks);
        avoidEdges(boid, flock->width, ticks);
        flutter(boid, ticks);
        constrainSpeed(boid);
    }
    // move only after everyone has decided, so the grid stays correct
    for (int i = 0; i < flock->count; i++)
    {
        Boid* boid = &flock->boids[i];
        boid->position = add(boid->position, multiply(boid->velocity, ticks));
        constrainPosition(boid, flock->width);
    }

    flock->trailTimer += seconds;
    if (flock->trailTimer >= TRAIL_INTERVAL * 0.99)
    {
        flock->trailTimer = fmod(flock->trailTimer, TRAIL_INTERVAL);
        for (int i = 0; i < flock->count; i++)
            pushTrail(flock->boids[i].trail, flock->boids[i].position);
        if (flock->predator.active)
            pushTrail(flock->predator.trail, flock->predator.position);
    }
}
