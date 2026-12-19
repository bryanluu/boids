#ifndef BOIDS_H
#define BOIDS_H

#include "vector.h"

// The world is always WORLD_HEIGHT units tall and as wide as the screen's
// aspect ratio needs, so the flock behaves the same at any resolution.
#define WORLD_HEIGHT 2000.0
#define WORLD_DEPTH 255.0 // 0 is far away, WORLD_DEPTH is right at the screen

// Tunable parameters. Factors are per "tick", a 60th of a second.
#define TICKS_PER_SECOND 60.0
#define MIN_SPEED 4.0 // min speed of a boid
#define MAX_SPEED 8.0 // max speed of a boid
#define PANIC_SPEED 14.0 // max speed of a boid fleeing the predator
#define MAX_DEPTH_SPEED 1.0 // max speed towards or away from the screen
#define MARGIN 220.0 // margins at which to start turning
#define DEPTH_MARGIN 40.0 // same, for the depth axis
#define TURN_FACTOR 0.25 // how quickly do boids avoid edges?
#define PROTECTED_RANGE 95.0 // the range at which boids avoid others
#define AVOID_FACTOR 0.004 // how quickly do boids avoid each other?
#define VISIBLE_RANGE 280.0 // follow others within this range
#define MATCHING_FACTOR 0.04 // how quickly boids should follow flock?
#define CENTERING_FACTOR 0.0004 // how closely do boids follow flock?
#define FLUTTER_FACTOR 0.06 // how much do boids flutter between depths?
#define WANDER_FACTOR 0.16 // how much do boids stray from a straight line?
#define BOIDS_PER_GROUP 10 // boids only follow others of their own group
#define MIN_GROUPS 2
#define MAX_GROUPS 7
#define HUE_FLOCK_FACTOR 0.03 // how quickly do boids take their flock's hue?
#define HUE_HEADING_FACTOR 0.012 // how quickly does heading change the hue?

// The predator visits now and then, chases the flock, and leaves
#define PREDATOR_SPEED 10.0
#define PREDATOR_TURN 0.035 // how quickly does it turn to its target?
#define PREDATOR_RANGE 420.0 // boids within this range flee
#define PREDATOR_FACTOR 1.1 // how hard do boids flee?
#define PREDATOR_STAY 14.0 // seconds it hunts for
#define PREDATOR_MIN_WAIT 45.0 // seconds between visits
#define PREDATOR_MAX_WAIT 100.0

#define TRAIL_LENGTH 18 // points remembered per boid
#define TRAIL_INTERVAL (1.0 / 30) // seconds between points

#define MAX_BOIDS 2000

struct boid
{
  Vector3D position;
  Vector3D velocity;
  int group; // which group does it fly with?
  double hueX, hueY; // smoothed heading, shared with neighbors, that shades the hue
  double panic; // 0 when calm, up to 1 when fleeing
  Vector3D trail[TRAIL_LENGTH]; // newest first
  int next; // next boid in the same grid cell, or -1
};

typedef struct boid Boid;

struct predator
{
  Vector3D position;
  Vector3D velocity;
  Vector3D trail[TRAIL_LENGTH];
  double timer; // seconds until it arrives, or until it leaves
  int active; // is it on screen?
};

typedef struct predator Predator;

struct flock
{
  Boid* boids;
  int count;
  int groups;
  double width; // world width
  double time; // seconds simulated
  double trailTimer;
  Predator predator;
  int* cells; // first boid in each grid cell, or -1
  int columns, rows;
};

typedef struct flock Flock;

int initFlock(Flock* flock, int count, double width);
void resizeFlock(Flock* flock, double width);
void updateFlock(Flock* flock, double seconds);
void freeFlock(Flock* flock);

#endif
