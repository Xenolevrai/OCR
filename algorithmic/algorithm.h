#ifndef ALGORITHM
#define ALGORITHM

#include "grid_detection.h" 


// Function to capitalize all letters
void toUpperCase(char *word);

// Function to free the grid representation
void freeGrid(char **grid, int height);

// Function to explore the 8 potential directions
void check(int i, int j, char **grid, char *word, char *substring, int height,
           int width, int *x1, int *y1, int *found);

// Function to find a word in the grid
int findWord(char **grid, int width, int height, char *word, char **result,
             int *size);

// Function to find all the word in the grid
char *wordsPosition(char **grid, int rows, int cols, char **wordList);

// Function to convert text files into arrays
char *solver(const char *fileGrid, const char *fileList);



#endif
