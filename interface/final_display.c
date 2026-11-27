#include "final_display.h"
#include <SDL2/SDL.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void load_words(const char *filename, FoundWords words[MAX_WORDS], int *count) {
  FILE *f = fopen(filename, "r");
  *count = 0;
  if (!f) {
    perror("Erreur ouverture fichier result.txt");
    return;
  }

  // Format : "(r1,c1)(r2,c2) notFound (r1,c1)(r2,c2) ..." : on garde les mots trouvés
  char token[64];
  while (*count < MAX_WORDS && fscanf(f, "%63s", token) == 1) {
    int r1, c1, r2, c2;
    if (sscanf(token, "(%d,%d)(%d,%d)", &r1, &c1, &r2, &c2) == 4) {
      words[*count].start_row = r1;
      words[*count].start_col = c1;
      words[*count].end_row = r2;
      words[*count].end_col = c2;
      (*count)++;
    }
  }

  fclose(f);
}

// Centre de la lettre (row, col) de la grille ; renvoie 0 si elle n'existe pas
static int letter_center(WordList grid_letters, int row, int col, int *x, int *y, int *h) {
  if (row < 0 || row >= grid_letters.word_count) return 0;
  if (col < 0 || col >= grid_letters.words[row].letter_count) return 0;
  Letter l = grid_letters.words[row].letters[col];
  *x = (l.x0 + l.x1) / 2;
  *y = (l.y0 + l.y1) / 2;
  *h = l.y1 - l.y0;
  return 1;
}

// Distance du point (px, py) au segment (x0, y0) - (x1, y1)
static double distance_segment(double px, double py, double x0, double y0, double x1, double y1) {
  double dx = x1 - x0, dy = y1 - y0;
  double len2 = dx * dx + dy * dy;
  double t = len2 > 0 ? ((px - x0) * dx + (py - y0) * dy) / len2 : 0;
  if (t < 0) t = 0;
  if (t > 1) t = 1;
  return hypot(px - (x0 + t * dx), py - (y0 + t * dy));
}

SDL_Surface *highlight_words(SDL_Surface *image, WordList grid_letters,
                             FoundWords words[MAX_WORDS], int count) {
  SDL_Surface *result = SDL_ConvertSurfaceFormat(image, SDL_PIXELFORMAT_RGBA8888, 0);
  if (!result) return NULL;

  static const Uint8 colors[6][3] = {
      {230, 40, 40}, {40, 120, 230}, {30, 170, 60}, {230, 140, 20}, {160, 50, 200}, {20, 170, 170}};
  Uint32 *pixels = (Uint32 *)result->pixels;
  int pitch = result->pitch / 4;

  for (int i = 0; i < count; i++) {
    int x0, y0, h0, x1, y1, h1;
    if (!letter_center(grid_letters, words[i].start_row, words[i].start_col, &x0, &y0, &h0) ||
        !letter_center(grid_letters, words[i].end_row, words[i].end_col, &x1, &y1, &h1)) {
      continue;
    }

    // Bande arrondie qui relie la première et la dernière lettre du mot
    double radius = 0.8 * (h0 > h1 ? h0 : h1);
    const Uint8 *c = colors[i % 6];
    int min_x = (int)fmax(0, fmin(x0, x1) - radius), max_x = (int)fmin(result->w - 1, fmax(x0, x1) + radius);
    int min_y = (int)fmax(0, fmin(y0, y1) - radius), max_y = (int)fmin(result->h - 1, fmax(y0, y1) + radius);

    for (int y = min_y; y <= max_y; y++) {
      for (int x = min_x; x <= max_x; x++) {
        double d = distance_segment(x, y, x0, y0, x1, y1);
        if (d > radius) continue;

        // bord de la bande en couleur pleine, intérieur transparent
        double alpha = (d > radius - 2) ? 1.0 : 0.35;
        Uint8 r, g, b, a;
        SDL_GetRGBA(pixels[y * pitch + x], result->format, &r, &g, &b, &a);
        r = (Uint8)(r * (1 - alpha) + c[0] * alpha);
        g = (Uint8)(g * (1 - alpha) + c[1] * alpha);
        b = (Uint8)(b * (1 - alpha) + c[2] * alpha);
        pixels[y * pitch + x] = SDL_MapRGBA(result->format, r, g, b, 255);
      }
    }
  }

  return result;
}
