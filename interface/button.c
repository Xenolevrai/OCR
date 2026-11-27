#include "button.h"
#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <err.h>

// Function to display the button
void drawButton(SDL_Renderer *renderer, SDL_Texture *texture, Button *button) {

  int target = SDL_SetRenderTarget(renderer, texture);
  if (target < 0) {
    errx(EXIT_FAILURE, "error Target");
  }

  int setColor =
      SDL_SetRenderDrawColor(renderer, button->color.r, button->color.g,
                             button->color.b, button->color.a);
  if (setColor != 0) {
    errx(EXIT_FAILURE, "error setting color");
  }

  int drawing = SDL_RenderFillRect(renderer, &(button->rect));
  if (drawing != 0) {
    errx(EXIT_FAILURE, "error filling button");
  }

  SDL_SetRenderTarget(renderer, NULL);
}

// Text centered and black
void drawTextOnButton(SDL_Renderer *renderer, TTF_Font *font, Button *button,
                      const char *text) {
  SDL_Color black = {0, 0, 0, 255};
  SDL_Surface *textSurface = TTF_RenderText_Blended(font, text, black);
  if (!textSurface)
    return;

  SDL_Texture *textTexture =
      SDL_CreateTextureFromSurface(renderer, textSurface);
  SDL_FreeSurface(textSurface);
  if (!textTexture)
    return;

  int textW;
  int textH;
  SDL_QueryTexture(textTexture, NULL, NULL, &textW, &textH);

  // Define the position of the text
  SDL_Rect textRect;
  textRect.x = button->rect.x + (button->rect.w - textW) / 2;
  textRect.y = button->rect.y + (button->rect.h - textH) / 2;
  textRect.w = textW;
  textRect.h = textH;

  SDL_RenderCopy(renderer, textTexture, NULL, &textRect);
  SDL_DestroyTexture(textTexture);
}

// Function to know if the mouse is on the button
int isInsideRect(Button *button, int x, int y) {
  if (x >= button->rect.x && x <= (button->rect.x + button->rect.w) &&
      y >= button->rect.y && y <= (button->rect.y + button->rect.h)) {
    return 1;
  }
  return 0;
}

// Function to initialize and draw a button
Button createButton(SDL_Renderer *renderer, SDL_Texture *texture, int x, int y,
                    int w, int h, int r, int g, int b, int a) {
  Button button;
  button.rect.x = x;
  button.rect.y = y;
  button.rect.w = w;
  button.rect.h = h;
  button.color.r = r;
  button.color.g = g;
  button.color.b = b;
  button.color.a = a;
  button.originalRect = button.rect;
  drawButton(renderer, texture, &button);
  return button;
}

// Function to recalculate the size of the button when the window is resized and
// redisplay them
void recalculateButton(SDL_Renderer *renderer, SDL_Texture *texture,
                       Button *button, float coefX, float coefY) {
  button->rect.x = button->originalRect.x * coefX;
  button->rect.y = button->originalRect.y * coefY;
  button->rect.w = button->originalRect.w * coefX;
  button->rect.h = button->originalRect.h * coefY;
  drawButton(renderer, texture, button);
}
