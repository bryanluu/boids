#ifndef CHECK_H
#define CHECK_H

#include <SDL2/SDL.h>

int pictureIsWrong(SDL_Renderer* rend, SDL_Texture* pictures, SDL_FPoint white);
int timesRestarted(void);
void restart(char* argv[], int times);

#endif
