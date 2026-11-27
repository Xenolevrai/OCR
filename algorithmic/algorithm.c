#include "grid_detection.h"
#include <ctype.h>
#include <err.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void toUpperCase(char *word) {
  int i = 0;
  while (word[i] != '\0') {
    word[i] = toupper((unsigned char)word[i]);
    i++;
  }
}

void freeGrid(char **grid, int height) {
  for (int i = 0; i < height; i++) {
    free(grid[i]);
  }
  free(grid);
}

void freeList(char **wList, unsigned int wNb){
  for (unsigned int j = 0; j < wNb; j++) {
    free(wList[j]);
  }
  free(wList);
}

void check(int i, int j, char **grid, char *word, char *substring, int height,
           int width, int *x1, int *y1, int *found) {
  int directions[8][2] = {{0, 1},  {1, 1},   {1, 0},  {1, -1},
                          {0, -1}, {-1, -1}, {-1, 0}, {-1, 1}};
  int start_i = i;
  int start_j = j;
  int len = strlen(word);
  for (int k = 0; k < 8; k++) {
    int letter = 1;
    i = start_i;
    j = start_j;
    substring[0] = grid[i][j];
    substring[1] = '\0';
    while (i + directions[k][0] < height && i + directions[k][0] > -1 &&
           j + directions[k][1] < width && j + directions[k][1] > -1 &&
           letter < len) {
      i += directions[k][0];
      j += directions[k][1];
      if (grid[i][j] != word[letter]) {
        break;
      }
      int len = strlen(substring);
      substring[len] = grid[i][j];
      substring[len + 1] = '\0';
      letter += 1;
    }
    if (strcmp(substring, word) == 0) {
      *x1 = j;
      *y1 = i;
      *found = 1;
      break;
    }
  }
}

int findWord(char **grid, int width, int height, char *word, char **result,
             int *size) {
  toUpperCase(word);
  int len = strlen(word);
  if (len > width && len > height) {
    *result = realloc(*result, (*size + 10) * sizeof(char));
    char *pos = "notFound ";
    memcpy(*result + *size, pos, 9);
    *size += 9;
    (*result)[*size] = '\0';
    return 1;
  }
  if (len == 1) {
    for (int i = 0; i < height; i++) {
      for (int j = 0; j < width; j++) {
        if (grid[i][j] == word[0]) {
          char buffer[50];
          int len = sprintf(buffer, "(%d,%d)(%d,%d) ", i, j, i, j);
          *result = realloc(*result, *size + len + 1);
          memcpy(*result + *size, buffer, len);
          *size += len;
          (*result)[*size] = '\0';
          return 1;
        }
      }
    }
    *result = realloc(*result, (*size + 10) * sizeof(char));
    char *pos = "notFound ";
    memcpy(*result + *size, pos, 9);
    *size += 9;
    (*result)[*size] = '\0';
    return 1;
  }
  int x0 = 0;
  int y0 = 0;
  int x1 = 0;
  int y1 = 0;
  int found = 0;
  char *substring = malloc((len + 1) * sizeof(char));
  for (int i = 0; i < height; i++) {
    for (int j = 0; j < width; j++) {
      if (grid[i][j] == word[0]) {
        substring[0] = grid[i][j];
        substring[1] = '\0';
        check(i, j, grid, word, substring, height, width, &x1, &y1, &found);
        if (found) {
          x0 = j;
          y0 = i;
          free(substring);
          char buffer[50];
          int len = sprintf(buffer, "(%d,%d)(%d,%d) ", y0, x0, y1, x1);
          *result = realloc(*result, *size + len + 1);
          memcpy(*result + *size, buffer, len);
          *size += len;
          (*result)[*size] = '\0';
          return 1;
        }
      }
    }
  }
  free(substring);
  *result = realloc(*result, (*size + 10) * sizeof(char));
  char *pos = "notFound ";
  memcpy(*result + *size, pos, 9);
  *size += 9;
  (*result)[*size] = '\0';
  return 1;
}

char *wordsPosition(char **grid, int rows, int cols, char **wordList) {
  int i = 0;
  int sizeRes = 0;
  char *result = malloc(sizeof(char));
  result[0] = '\0';
  while (wordList[i] != NULL) {
    findWord(grid, rows, cols, wordList[i], &result, &sizeRes);
    i++;
  }
  return result;
}

char **gridCreation(char *fileGrid, unsigned int *height){
  FILE *file = fopen(fileGrid, "r");
  if (file == NULL) {
    errx(EXIT_FAILURE, "error file grid openning");
  }
  char buffer[1024];
  char **grid = malloc(5 * sizeof(char *));
  int line = 0;

  size_t width = 0;

  while (fgets(buffer, sizeof(buffer), file)) {
    buffer[strcspn(buffer, "\r\n")] = '\0';
    if (line > 4) {
      grid = realloc(grid, (line + 1) * sizeof(char *));
    }
    grid[line] = malloc(strlen(buffer) + 1);
    strcpy(grid[line], buffer);
    if (strlen(buffer) > width) {
      width = strlen(buffer);
    }
    line++;
  }

  // If a line is shorter (letter not detected), we complete it with '?'
  // so that every line has the same width
  for (int l = 0; l < line; l++) {
    size_t len = strlen(grid[l]);
    if (len < width) {
      grid[l] = realloc(grid[l], width + 1);
      memset(grid[l] + len, '?', width - len);
      grid[l][width] = '\0';
    }
  }

  *height = line;
  fclose(file);
  return grid;
}

char **listCreation(char *fileList, unsigned int *wNb){
  FILE *file = fopen(fileList, "r");
  if (file == NULL) {
    errx(EXIT_FAILURE, "error file list openning");
  }

  char buffer[1024];
  char **wList = malloc(sizeof(char *));

  while (fgets(buffer, sizeof(buffer), file)) {
    buffer[strcspn(buffer, "\r\n")] = '\0';
    wList = realloc(wList, (*wNb + 1) * sizeof(char *));
    wList[*wNb] = malloc(strlen(buffer) + 1);
    strcpy(wList[*wNb], buffer);
    *wNb += 1;
  }
  wList = realloc(wList, (*wNb + 1) * sizeof(char *));
  wList[*wNb] = NULL;

  fclose(file);
  return wList;
}

char *solver(char *fileGrid, char *fileList) {

  unsigned int height = 0;
  unsigned int wNb = 0;
  char **grid = gridCreation(fileGrid, &height);
  char **wList = listCreation(fileList, &wNb);

  // Nothing detected : empty result
  if (height == 0) {
    freeList(wList, wNb);
    freeGrid(grid, height);
    char *empty = malloc(1);
    empty[0] = '\0';
    return empty;
  }

  int width = strlen(grid[0]);

  char *result = wordsPosition(grid, width, height, wList);

  freeList(wList, wNb);
  freeGrid(grid, height);

  return result;
}
