#ifndef SPLITTING_H
#define SPLITTING_H

#include "grid_detection.h"
#include <SDL2/SDL.h>

void save_letters(SDL_Surface *image, WordList list, int is_grid);
void save_result(SDL_Renderer* renderer, WordList list);
#endif
