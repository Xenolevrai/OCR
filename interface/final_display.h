#ifndef FINAL_DISPLAY_H
#define FINAL_DISPLAY_H

#define MAX_ROWS 100
#define MAX_COLS 100
#define MAX_WORDS 100

#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <SDL2/SDL_ttf.h>
#include "button.h"
// Struct representing a found word
typedef struct FoundWords {
  int start_row;
  int start_col;
  int end_row;
  int end_col;
} FoundWords;

// Load the resolved grid
void load_grid(SDL_Renderer *renderer, const char *filename,
               char grid[MAX_ROWS][MAX_COLS], int *rows, int *cols,
               int cell_size);

// Load the words
void load_words(const char *filename, FoundWords words[MAX_WORDS], int *count);

char *extract_word_from_grid(const FoundWords *word, char grid[MAX_ROWS][MAX_COLS]);
// Display the final grid with found words outlined in red and save the image
void display_found_words(SDL_Renderer *renderer, FoundWords words[MAX_WORDS],
                         int count, int cell_size, int rows, int cols,char grid[MAX_ROWS][MAX_COLS], Button *dragDrop);

#endif
