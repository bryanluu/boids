#ifndef BOIDS_H
#define BOIDS_H

#include "vector.h"

// The world is always WORLD_HEIGHT units tall and as wide as the screen's
// aspect ratio needs, so the flock behaves the same at any resolution. That is
// its size up close: it widens with distance, to fill the view at any depth.
#define WORLD_HEIGHT 2000.0
#define WORLD_DEPTH 1000.0 // 0 is far away, WORLD_DEPTH is right at the screen
#define CAMERA_DISTANCE 800.0 // from the eye to the screen, less is more 3D

// Tunable parameters. Factors are per "tick", a 60th of a second.
#define TICKS_PER_SECOND 60.0
#define MIN_SPEED 5.0 // min speed of a boid
#define MAX_SPEED 9.0 // max speed of a boid
#define PANIC_SPEED 15.0 // max speed of a boid fleeing the predator
#define MAX_DEPTH_SPEED 4.0 // max speed towards or away from the screen
#define MARGIN 220.0 // margins at which to start turning
#define TURN_FACTOR 0.25 // how quickly do boids avoid edges?
#define PROTECTED_RANGE 95.0 // the range at which boids avoid others
#define AVOID_FACTOR 0.012 // how quickly do boids avoid each other?
#define VISIBLE_RANGE 340.0 // follow others within this range
#define MATCHING_FACTOR 0.04 // how quickly boids should follow flock?
#define CENTERING_FACTOR 0.0004 // how closely do boids follow flock?
#define FLUTTER_FACTOR 0.0075 // how much do boids flutter between depths?
#define SWOOP_FACTOR 0.0004 // how quickly do groups head for a new depth?
#define SWOOP_DAMPING 0.02 // how quickly does depth speed settle?
#define SWOOP_PERIOD 24.0 // seconds for a group to go far away and come back
#define WANDER_FACTOR 0.01 // how much do boids stray from a straight line?
#define WANDER_TIME 0.75 // seconds for a boid to change its mind about where to stray
#define BOIDS_PER_GROUP 10 // boids only follow others of their own group
#define MIN_GROUPS 2
#define MAX_GROUPS 7
#define PACE_SPREAD 0.18 // how much do boids differ in speed?
#define SOCIAL_SPREAD 0.5 // how much do boids differ in following others?
#define MOOD_MIN_PERIOD 30.0 // seconds for a group to swarm, scatter and swarm again
#define MOOD_MAX_PERIOD 70.0
#define LOOSE_WANDER 3.0 // how much more do boids stray when their group is loose?
#define SWITCH_PERIOD 80.0 // seconds a boid stays in a group, on average
#define SETTLE_TIME 15.0 // seconds before boids first start to swarm
#define MAX_TURN 0.09 // how sharply can boids turn, in radians?
#define NOSE_FACTOR 0.15 // how quickly does a boid's nose follow its flight?

// The predator visits now and then, chases the flock, and leaves
#define PREDATOR_SPEED 10.0
#define PREDATOR_TURN 0.035 // how quickly does it turn to its target?
#define PREDATOR_RANGE 500.0 // boids within this range flee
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
  double pace; // how fast is it, compared to others?
  double social; // how much does it follow others?
  Vector3D wander; // which way it's straying, about -1 to 1 each way
  double nose; // which way it points on screen in radians, which sets its hue
  double panic; // 0 when calm, up to 1 when fleeing
  Vector3D trail[TRAIL_LENGTH]; // newest first
  int next; // next boid in the same grid cell, or -1
};

typedef struct boid Boid;

struct predator
{
  Vector3D position;
  Vector3D velocity;
  double nose;
  Vector3D trail[TRAIL_LENGTH];
  double timer; // seconds until it arrives, or until it leaves
  int active; // is it on screen?
};

typedef struct predator Predator;

struct group
{
  double period, phase; // of its mood
  double mood; // 0 when loose, up to 1 when swarming
};

typedef struct group Group;

struct flock
{
  Boid* boids;
  int count;
  Group groups[MAX_GROUPS];
  int groupCount;
  double width; // world width up close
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
double perspective(double depth);

#endif
