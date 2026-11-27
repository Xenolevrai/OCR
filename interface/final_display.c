#include "final_display.h"
#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <SDL2/SDL_ttf.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "button.h"

extern int offset_x;
extern int offset_y;

void load_grid(SDL_Renderer *renderer, const char *filename,
               char grid[MAX_ROWS][MAX_COLS], int *rows, int *cols,
               int cell_size) {
  FILE *f = fopen(filename, "r");
  if (!f) {
    return;
  }

  *rows = 0;
  *cols = 0;

  while (fscanf(f, "%s", grid[*rows]) == 1) {
    int len = strlen(grid[*rows]);
    if (len > *cols)
      *cols = len;
    (*rows)++;
  }

  fclose(f);

  SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
  for (int i = 0; i < *rows; i++) {
    for (int j = 0; j < *cols; j++) {
      SDL_Rect cell = {j * cell_size, i * cell_size, cell_size, cell_size};
      SDL_SetRenderDrawColor(renderer, 255, 255, 255, 100);
      SDL_RenderFillRect(renderer, &cell);
    }
  }
}

void load_words(const char *filename, FoundWords words[MAX_WORDS], int *count) {
  FILE *f = fopen(filename, "r");
  if (!f) {
    perror("Erreur ouverture fichier result.txt");
    *count = 0;
    return;
  }

  *count = 0;
   char buffer[4096];
    if (fgets(buffer, sizeof(buffer), f)) {
        char *p = buffer;
        int r1, c1, r2, c2;

        while (sscanf(p, "(%d,%d)(%d,%d)", &r1, &c1, &r2, &c2) == 4) {
            words[*count].start_row = r1;
            words[*count].start_col = c1;
            words[*count].end_row   = r2;
            words[*count].end_col   = c2;
            (*count)++;

            if (*count >= MAX_WORDS) break;

            // avancer le pointeur après ce bloc
            while (*p && *p != ' ') p++;
            while (*p == ' ') p++;   
            }
  }

  fclose(f);
}


char *extract_word_from_grid(const FoundWords *word, char grid[MAX_ROWS][MAX_COLS]) {
  int dr = word->end_row - word->start_row;
  int dc = word->end_col - word->start_col;

  int len = fmax(abs(dr), abs(dc)) + 1;
  if (len <= 0 || len > MAX_COLS) return NULL;

  char *result = malloc(len + 1);
  if (!result) return NULL;

  int step_r = (dr == 0) ? 0 : (dr / abs(dr));
  int step_c = (dc == 0) ? 0 : (dc / abs(dc));

  int r = word->start_row;
  int c = word->start_col;

  for (int i = 0; i < len; i++) {
    if (r < 0 || r >= MAX_ROWS || c < 0 || c >= MAX_COLS) {
      result[i] = '?'; // caractère invalide
    } else {
      result[i] = grid[r][c];
    }
    r += step_r;
    c += step_c;
  }

  result[len] = '\0';

  // Debug : afficher les coordonnées et le mot reconstruit
  printf("Coordonnées : (%d,%d) → (%d,%d) | Mot : %s\n",
         word->start_row, word->start_col, word->end_row, word->end_col, result);

  return result;
}


void display_found_words(SDL_Renderer *renderer, FoundWords words[MAX_WORDS],
                         int count, int cell_size, int rows, int cols,
                         char grid[MAX_ROWS][MAX_COLS], Button *dragDrop) {
    // Créer une surface transparente de la taille de la fenêtre
    int window_width, window_height;
    SDL_GetRendererOutputSize(renderer, &window_width, &window_height);

    SDL_Surface *rectSurface = SDL_CreateRGBSurfaceWithFormat(
        0, window_width, window_height, 32, SDL_PIXELFORMAT_RGBA8888);
    SDL_FillRect(rectSurface, NULL,
                 SDL_MapRGBA(rectSurface->format, 0, 0, 0, 0));

    SDL_Renderer *rectRenderer = SDL_CreateSoftwareRenderer(rectSurface);
    SDL_SetRenderDrawBlendMode(rectRenderer, SDL_BLENDMODE_BLEND);

    // Dessiner les rectangles sur la surface temporaire
    for (int i = 0; i < count; i++) {
        int dr = words[i].end_row - words[i].start_row;
        int dc = words[i].end_col - words[i].start_col;
        int step_r = (dr == 0) ? 0 : (dr / abs(dr));
        int step_c = (dc == 0) ? 0 : (dc / abs(dc));
        int len = fmax(abs(dr), abs(dc)) + 1;

        int r = words[i].start_row;
        int c = words[i].start_col;

        for (int j = 0; j < len; j++) {
            if (r >= 0 && r < rows && c >= 0 && c < cols) {
                SDL_Rect cell = {
                    offset_x + c * cell_size,
                    offset_y + r * cell_size,
                    cell_size,
                    cell_size
                };

                SDL_SetRenderDrawColor(rectRenderer, 255, 0, 0, 180);
                SDL_RenderFillRect(rectRenderer, &cell);

                SDL_SetRenderDrawColor(rectRenderer, 255, 0, 0, 255);
                SDL_RenderDrawRect(rectRenderer, &cell);
            }
            r += step_r;
            c += step_c;
        }

        char *found = extract_word_from_grid(&words[i], grid);
        if (found) {
            printf("Mot trouvé : %s\n", found);
            free(found);
        }
    }

    SDL_DestroyRenderer(rectRenderer);

    // Convertir la surface en texture et la superposer
    SDL_Texture *rectTexture = SDL_CreateTextureFromSurface(renderer, rectSurface);
    SDL_FreeSurface(rectSurface);

    SDL_RenderCopy(renderer, rectTexture, NULL, &dragDrop->rect); // superpose sur toute la fenêtre
    SDL_DestroyTexture(rectTexture);
}

