#ifndef ACTION_AREA
#define ACTION_AREA

#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
typedef struct {
  SDL_Rect rect; // button area
  SDL_Rect originalRect;
  SDL_Color color;
} Button;

// Function to display the button
void drawButton(SDL_Renderer *renderer, SDL_Texture *texture, Button *button);

// Text centered and black
void drawTextOnButton(SDL_Renderer *renderer, TTF_Font *font, Button *button,
                      const char *text);

// Function to know if the mouse is on the button
int isInsideRect(Button *button, int x, int y);

// Function to initialize and draw a button
Button createButton(SDL_Renderer *renderer, SDL_Texture *texture, int x, int y,
                    int w, int h, int r, int g, int b, int a);

// Function to recalculate the size of the button when the window is resized and
// redisplay them
void recalculateButton(SDL_Renderer *renderer, SDL_Texture *texture,
                       Button *button, float coefX, float coefY);
#endif
