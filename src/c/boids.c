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
    How big do things look at this depth? 1 is life size, right at the screen
 */
double perspective(double depth)
{
    return CAMERA_DISTANCE / (CAMERA_DISTANCE + WORLD_DEPTH - depth);
}

/*
    How far past the edges of the screen can be seen at this depth?
 */
static double sideRoom(double size, double depth)
{
    return size / 2 * (1 / perspective(depth) - 1);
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
    boid->nose = heading;
    zero(&boid->wander);
    boid->panic = 0;
    boid->pace = randomBetween(1 - PACE_SPREAD, 1 + PACE_SPREAD);
    boid->social = randomBetween(1 - SOCIAL_SPREAD, 1 + SOCIAL_SPREAD);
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
    flock->groupCount = (int)clamp(count / BOIDS_PER_GROUP, MIN_GROUPS, MAX_GROUPS);
    for (int i = 0; i < flock->groupCount; i++)
    {
        flock->groups[i].period = randomBetween(MOOD_MIN_PERIOD, MOOD_MAX_PERIOD);
        flock->groups[i].phase = randomBetween(0, TWO_PI);
        flock->groups[i].mood = 0;
    }
    for (int i = 0; i < count; i++)
    {
        placeBoid(&flock->boids[i], width);
        flock->boids[i].group = i % flock->groupCount;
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
    int columns = (int)(width / perspective(0) / VISIBLE_RANGE) + 1;
    int rows = (int)(WORLD_HEIGHT / perspective(0) / VISIBLE_RANGE) + 1;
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
    return (int)clamp((x + sideRoom(flock->width, 0)) / VISIBLE_RANGE, 0, flock->columns - 1);
}

static int cellRow(Flock* flock, double y)
{
    return (int)clamp((y + sideRoom(WORLD_HEIGHT, 0)) / VISIBLE_RANGE, 0, flock->rows - 1);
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
    double sideX = sideRoom(width, boid->position.z);
    double sideY = sideRoom(WORLD_HEIGHT, boid->position.z);
    if (boid->position.x < MARGIN - sideX)
        boid->velocity.x += turn;
    if (boid->position.x > width - MARGIN + sideX)
        boid->velocity.x -= turn;
    if (boid->position.y < MARGIN - sideY)
        boid->velocity.y += turn;
    if (boid->position.y > WORLD_HEIGHT - MARGIN + sideY)
        boid->velocity.y -= turn;
}

/*
    Ensure Boid speed remains within range
 */
static void constrainSpeed(Boid* boid)
{
    double speed = hypot(boid->velocity.x, boid->velocity.y);
    double min = MIN_SPEED * boid->pace;
    double max = MAX_SPEED * boid->pace;
    max += (PANIC_SPEED - max) * boid->panic;
    if (speed < 1e-6)
    {
        boid->velocity.x = MIN_SPEED;
        boid->velocity.y = 0;
    }
    else if (speed > max || speed < min)
    {
        double wanted = speed > max ? max : min;
        boid->velocity.x *= wanted / speed;
        boid->velocity.y *= wanted / speed;
    }
    boid->velocity.z = clamp(boid->velocity.z, -MAX_DEPTH_SPEED, MAX_DEPTH_SPEED);
}

/*
    Turn no more than MAX_TURN from the old course, rather than flip around
 */
static void constrainTurn(Boid* boid, Vector3D old, double ticks)
{
    double vx = boid->velocity.x, vy = boid->velocity.y;
    double turn = atan2(old.x * vy - old.y * vx, old.x * vx + old.y * vy);
    double most = MAX_TURN * ticks;
    if (fabs(turn) <= most)
        return;
    double angle = atan2(old.y, old.x) + (turn > 0 ? most : -most);
    double speed = hypot(vx, vy);
    boid->velocity.x = speed * cos(angle);
    boid->velocity.y = speed * sin(angle);
}

/*
    Ease the nose towards where this velocity leads on screen. That is not quite
    the velocity itself, as things also spread out when they come closer
 */
static double followNose(double nose, Vector3D position, Vector3D velocity, double width, double ticks)
{
    double here = perspective(position.z);
    double there = perspective(clamp(position.z + velocity.z, 0, WORLD_DEPTH));
    double x = position.x - width / 2, y = position.y - WORLD_HEIGHT / 2;
    double dx = (x + velocity.x) * there - x * here;
    double dy = (y + velocity.y) * there - y * here;
    double turn = remainder(atan2(dy, dx) - nose, TWO_PI);
    double most = MAX_TURN * ticks;
    turn *= 1 - pow(1 - NOSE_FACTOR, ticks);
    return remainder(nose + clamp(turn, -most, most), TWO_PI);
}

/*
    Constrain Boid to always stay within the world
 */
static void constrainPosition(Boid* boid, double width)
{
    boid->position.z = clamp(boid->position.z, 0, WORLD_DEPTH);
    double sideX = sideRoom(width, boid->position.z);
    double sideY = sideRoom(WORLD_HEIGHT, boid->position.z);
    boid->position.x = clamp(boid->position.x, -sideX, width + sideX);
    boid->position.y = clamp(boid->position.y, -sideY, WORLD_HEIGHT + sideY);
}

/*
    Avoid neighboring boids, and match and follow those of the same group
 */
static void flyWithFlock(Flock* flock, Boid* boid, double ticks)
{
    Vector3D closeness, avgPosition, avgVelocity;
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
                {
                    // push harder the closer it is, from nothing at the edge
                    double push = 1 - sqrt(squared) / PROTECTED_RANGE;
                    closeness = add(closeness, multiply(diff, push));
                }
                if (other->group != boid->group)
                    continue;
                avgPosition = add(avgPosition, other->position);
                avgVelocity = add(avgVelocity, other->velocity);
                neighbors++;
            }
        }
    }

    boid->velocity = add(boid->velocity, multiply(closeness, AVOID_FACTOR * ticks));
    if (neighbors > 0)
    {
        double follow = boid->social * flock->groups[boid->group].mood * ticks;
        avgPosition = multiply(avgPosition, 1.0 / neighbors);
        avgVelocity = multiply(avgVelocity, 1.0 / neighbors);
        boid->velocity = add(boid->velocity, multiply(sub(avgVelocity, boid->velocity), MATCHING_FACTOR * follow));
        boid->velocity = add(boid->velocity, multiply(sub(avgPosition, boid->position), CENTERING_FACTOR * follow));
    }
}

/*
    Drift to a new random value, smoothly rather than in jumps
 */
static double drift(double value, double keep)
{
    // sqrt(3) and sqrt(1 - keep^2) hold the spread at 1, at any frame rate
    return value * keep + randomBetween(-1, 1) * sqrt(3 * (1 - keep * keep));
}

/*
    Stray a little, sideways and between depths, for nice effect
 */
static void flutter(Flock* flock, Boid* boid, double ticks)
{
    double keep = exp(-ticks / (WANDER_TIME * TICKS_PER_SECOND));
    double loose = 1 - flock->groups[boid->group].mood;
    double wander = WANDER_FACTOR * (1 + (LOOSE_WANDER - 1) * loose);
    boid->wander.x = drift(boid->wander.x, keep);
    boid->wander.y = drift(boid->wander.y, keep);
    boid->wander.z = drift(boid->wander.z, keep);
    boid->velocity.x += boid->wander.x * wander * ticks;
    boid->velocity.y += boid->wander.y * wander * ticks;
    boid->velocity.z += boid->wander.z * FLUTTER_FACTOR * ticks;
}

/*
    Let groups drift between swarming and scattering, each in its own time,
    and now and then have a boid join another group
 */
static void updateMoods(Flock* flock, double seconds)
{
    double settled = clamp(flock->time / SETTLE_TIME, 0, 1);
    for (int i = 0; i < flock->groupCount; i++)
    {
        Group* group = &flock->groups[i];
        // the second, slower wave keeps it from repeating exactly
        double angle = TWO_PI * flock->time / group->period + group->phase;
        double wave = 0.5 + 0.4 * sin(angle) + 0.35 * sin(0.37 * angle + group->phase);
        group->mood = clamp(wave, 0, 1) * settled;
    }
    for (int i = 0; i < flock->count; i++)
        if (randomBetween(0, SWITCH_PERIOD) < seconds)
            flock->boids[i].group = rand() % flock->groupCount;
}

/*
    Swoop towards and away from the screen, each group in its own time
 */
static void swoop(Flock* flock, Boid* boid, double ticks)
{
    double phase = boid->group * 2.4; // spreads the groups out evenly enough
    double period = SWOOP_PERIOD * (1 + 0.13 * boid->group);
    double target = WORLD_DEPTH * (0.5 + 0.42 * sin(TWO_PI * flock->time / period + phase));
    boid->velocity.z += (target - boid->position.z) * SWOOP_FACTOR * ticks;
    boid->velocity.z -= boid->velocity.z * SWOOP_DAMPING * ticks;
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
        double dz = boid->position.z - predator->position.z;
        double dist = sqrt(dx * dx + dy * dy + dz * dz) + 1e-6;
        if (dist < PREDATOR_RANGE)
        {
            fear = 1 - dist / PREDATOR_RANGE;
            boid->velocity.x += dx / dist * fear * PREDATOR_FACTOR * ticks;
            boid->velocity.y += dy / dist * fear * PREDATOR_FACTOR * ticks;
            boid->velocity.z += dz / dist * fear * PREDATOR_FACTOR * ticks;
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
        predator->nose = left ? 0 : TWO_PI / 2;
        resetTrail(predator->trail, predator->position);
    }

    if (predator->timer > 0)
    {
        double best = INFINITY, dx = 0, dy = 0, dz = 0;
        for (int i = 0; i < flock->count; i++)
        {
            double x = flock->boids[i].position.x - predator->position.x;
            double y = flock->boids[i].position.y - predator->position.y;
            double z = flock->boids[i].position.z - predator->position.z;
            if (x * x + y * y + z * z < best)
            {
                best = x * x + y * y + z * z;
                dx = x;
                dy = y;
                dz = z;
            }
        }
        double dist = sqrt(dx * dx + dy * dy + dz * dz) + 1e-6;
        predator->velocity.x += (dx / dist * PREDATOR_SPEED - predator->velocity.x) * PREDATOR_TURN * ticks;
        predator->velocity.y += (dy / dist * PREDATOR_SPEED - predator->velocity.y) * PREDATOR_TURN * ticks;
        predator->velocity.z += (dz / dist * PREDATOR_SPEED - predator->velocity.z) * PREDATOR_TURN * ticks;
    }
    else
        predator->velocity.z = 0;
    double speed = hypot(predator->velocity.x, predator->velocity.y);
    if (speed < 0.1 * PREDATOR_SPEED)
    {
        predator->velocity.x = PREDATOR_SPEED;
        speed = PREDATOR_SPEED;
    }
    predator->velocity = multiply(predator->velocity, PREDATOR_SPEED / speed);
    predator->position = add(predator->position, multiply(predator->velocity, ticks));
    predator->position.z = clamp(predator->position.z, 0, WORLD_DEPTH);
    predator->nose = followNose(predator->nose, predator->position, predator->velocity, flock->width, ticks);

    // once its time is up it flies straight on, and is gone when out of sight
    double outX = 600 + sideRoom(flock->width, predator->position.z);
    double outY = 600 + sideRoom(WORLD_HEIGHT, predator->position.z);
    if (predator->timer <= 0 && (predator->position.x < -outX || predator->position.x > flock->width + outX
        || predator->position.y < -outY || predator->position.y > WORLD_HEIGHT + outY))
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

    updateMoods(flock, seconds);
    updatePredator(flock, seconds, ticks);
    fillGrid(flock);
    for (int i = 0; i < flock->count; i++)
    {
        Boid* boid = &flock->boids[i];
        Vector3D old = boid->velocity;
        flyWithFlock(flock, boid, ticks);
        fleePredator(boid, &flock->predator, ticks);
        avoidEdges(boid, flock->width, ticks);
        flutter(flock, boid, ticks);
        swoop(flock, boid, ticks);
        constrainSpeed(boid);
        constrainTurn(boid, old, ticks);
    }
    // move only after everyone has decided, so the grid stays correct
    for (int i = 0; i < flock->count; i++)
    {
        Boid* boid = &flock->boids[i];
        boid->position = add(boid->position, multiply(boid->velocity, ticks));
        constrainPosition(boid, flock->width);
        boid->nose = followNose(boid->nose, boid->position, boid->velocity, flock->width, ticks);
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
