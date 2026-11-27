#ifndef FINAL_DISPLAY_H
#define FINAL_DISPLAY_H

#define MAX_WORDS 100

#include <SDL2/SDL.h>
#include "../algorithmic/grid_detection.h"

// Struct representing a found word
typedef struct FoundWords {
  int start_row;
  int start_col;
  int end_row;
  int end_col;
} FoundWords;

// Load the positions of the found words (result.txt)
void load_words(const char *filename, FoundWords words[MAX_WORDS], int *count);

// Return a copy of the image with the found words highlighted,
// using the real position of the letters detected in the grid
SDL_Surface *highlight_words(SDL_Surface *image, WordList grid_letters,
                             FoundWords words[MAX_WORDS], int count);

#endif
