#ifndef DISPLAY_GRID
#define DISPLAY_GRID
#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <dirent.h>
#include <math.h>

#define HOUGH_ANGLE_MIN -90
#define HOUGH_ANGLE_MAX 90

struct ImageFile {
  char *name;
  SDL_Texture *texture;
  int w, h;
};

// Function to initialize TTF (for text)
TTF_Font *intializeFont();

// Function to load image files names
struct ImageFile *tableauOfImages(size_t *count, DIR *directory);

// management of actions of the image browser
int event_image_window(char **selection, size_t count,
                       struct ImageFile *imageFiles, const int margin,
                       int item_spacing);

// Function to convert a relative path to an absolute path
void relativeToAbsolute(char **relativePath);

// Function to open a new window to select an image
char *openImageBrowser(TTF_Font *font);

// Function to upload the image
SDL_Surface *loadImage(const char *file);

// Function to delete color
void grayToBlackWhite(SDL_Surface *image, float minimum, Uint32 *pixels,
                      int totalPixels);

// Function to change color to shades of  gray before delete color
void imageToGray(SDL_Surface *image, Uint32 *pixels, int totalPixels);

// Function to centralize image pretreatment ("return" because too many
// treatment. so easier)
SDL_Surface *pretreatment(SDL_Surface *image);

// Function to display image
void displayImage(SDL_Renderer *renderer, SDL_Surface *image, Button *button);

// Function to rotate the grid
void rotateImage(SDL_Renderer *renderer, SDL_Surface *image, Button *button,
                 int angle);

double find_skew_angle(SDL_Surface *surface);

SDL_Surface *rotate_surface(SDL_Surface *src, double angle_deg);

// Rotation de 90° dans le sens horaire
SDL_Surface *rotate_90(SDL_Surface *src);

SDL_Surface* process_image(SDL_Surface *original_img);
#endif
