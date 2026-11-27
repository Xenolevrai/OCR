#define _XOPEN_SOURCE 700 
#include <stdlib.h> 
#include "button.h" 
#include "displayGrid.h" 
#include "../algorithmic/grid_detection.h"
#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <SDL2/SDL_ttf.h>
#include <dirent.h>
#include <err.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#define HOUGH_ANGLE_STEP 0.1
#define DEG_TO_RAD (M_PI / 180.0)

// --- FONCTIONS UTILITAIRES MANQUANTES (Ajoutées pour corriger les erreurs) ---

// Récupère la valeur de gris d'un pixel (pour Hough)
Uint8 get_gray(SDL_Surface *surface, int x, int y) {
    if (x < 0 || x >= surface->w || y < 0 || y >= surface->h) return 0;
    
    int bpp = surface->format->BytesPerPixel;
    Uint8 *p = (Uint8 *)surface->pixels + y * surface->pitch + x * bpp;
    Uint32 pixel = 0;

    switch (bpp) {
        case 1: pixel = *p; break;
        case 2: pixel = *(Uint16 *)p; break;
        case 3: 
            if (SDL_BYTEORDER == SDL_BIG_ENDIAN) pixel = p[0] << 16 | p[1] << 8 | p[2];
            else pixel = p[0] | p[1] << 8 | p[2] << 16;
            break;
        case 4: pixel = *(Uint32 *)p; break;
        default: return 0;
    }

    Uint8 r, g, b, a;
    SDL_GetRGBA(pixel, surface->format, &r, &g, &b, &a);
    return (Uint8)(0.299 * r + 0.587 * g + 0.114 * b);
}

// Seuil automatique (methode d'Otsu) : separe au mieux les pixels clairs et foncés
int otsu_threshold(SDL_Surface *surface) {
    Uint32 *pixels = (Uint32 *)surface->pixels;
    int count = surface->w * surface->h;
    double hist[256] = {0};

    for (int i = 0; i < count; i++) {
        Uint8 r, g, b, a;
        SDL_GetRGBA(pixels[i], surface->format, &r, &g, &b, &a);
        hist[(Uint8)(0.299 * r + 0.587 * g + 0.114 * b)]++;
    }

    double total = 0;
    for (int t = 0; t < 256; t++) total += t * hist[t];

    double sum_b = 0, w_b = 0, best = 0;
    int threshold = 128;
    for (int t = 0; t < 256; t++) {
        w_b += hist[t];
        if (w_b == 0) continue;
        double w_f = count - w_b;
        if (w_f == 0) break;
        sum_b += t * hist[t];
        double m_b = sum_b / w_b;
        double m_f = (total - sum_b) / w_f;
        double between = w_b * w_f * (m_b - m_f) * (m_b - m_f);
        if (between > best) {
            best = between;
            threshold = t + 1;
        }
    }
    return threshold;
}

// Binarisation simple (Noir et Blanc)
void binarize(SDL_Surface *surface, int threshold) {
    Uint32 *pixels = (Uint32 *)surface->pixels;
    int count = surface->w * surface->h;

    SDL_LockSurface(surface);
    for (int i = 0; i < count; i++) {
        Uint8 r, g, b, a;
        SDL_GetRGBA(pixels[i], surface->format, &r, &g, &b, &a);
        Uint8 gray = (Uint8)(0.299 * r + 0.587 * g + 0.114 * b);
        
        if (gray < threshold) {
            pixels[i] = SDL_MapRGBA(surface->format, 0, 0, 0, a); // Noir
        } else {
            pixels[i] = SDL_MapRGBA(surface->format, 255, 255, 255, a); // Blanc
        }
    }
    SDL_UnlockSurface(surface);
}

// ================== GESTION DU NAVIGATEUR D'IMAGES ==================

struct ImageFile *tableauOfImages(size_t *count, DIR *directory) {
  struct ImageFile *imageFiles = malloc(sizeof(struct ImageFile));
  struct dirent *entry;
  while ((entry = readdir(directory)) != NULL) {
    if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
      continue;
    }
    *count += 1;
    imageFiles = realloc(imageFiles, (*count) * sizeof(struct ImageFile));
    struct ImageFile file;
    size_t len = strlen(entry->d_name);
    file.name = malloc(len + 1);
    strcpy(file.name, entry->d_name);
    file.texture = NULL;
    file.w = 0;
    file.h = 0;
    imageFiles[(*count) - 1] = file;
  }
  closedir(directory);
  return imageFiles;
}

int event_image_window(char **selection, size_t count,
                       struct ImageFile *imageFiles, const int margin,
                       int item_spacing) {
  SDL_Event event;
  while (SDL_PollEvent(&event)) {
    switch (event.type) {
    case SDL_QUIT:
      return 0;
    case SDL_MOUSEBUTTONDOWN:
      if (event.button.button == SDL_BUTTON_LEFT) {
        int clic_x = event.button.x;
        int clic_y = event.button.y;
        int previous_ele = margin;
        for (size_t i = 0; i < count; ++i) {
          SDL_Rect r;
          r.x = margin;
          r.y = previous_ele;
          r.w = imageFiles[i].w;
          r.h = imageFiles[i].h;
          if (clic_x >= r.x && clic_x <= (r.x + r.w) && clic_y >= r.y &&
              clic_y <= (r.y + r.h)) {
            size_t len = strlen(imageFiles[i].name);
            *selection = malloc((len + 1) * sizeof(char));
            strcpy(*selection, imageFiles[i].name);
            return 0;
          }
          previous_ele += imageFiles[i].h + item_spacing;
        }
      }
      return 1;
    default:
      return 1;
    }
  }
  return 1;
}

void relativeToAbsolute(char **relativePath) {
  char *dossier = "./images";
  char absolutePath[256];
  if (realpath(dossier, absolutePath)) {
      strcat(absolutePath, "/");
      int len = strlen(absolutePath) + strlen(*relativePath) + 1;
      char *newPath = malloc(len * sizeof(char));
      strcpy(newPath, absolutePath);
      strcat(newPath, *relativePath);
      free(*relativePath);
      *relativePath = newPath;
  }
}

char *openImageBrowser(TTF_Font *font) {
  SDL_Window *window = SDL_CreateWindow(
      "Select an image", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 400,
      600, SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE);
  if (window == NULL) errx(EXIT_FAILURE, "error window initialization");

  SDL_Renderer *renderer = SDL_CreateRenderer(
      window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
  if (renderer == NULL) errx(EXIT_FAILURE, "error renderer initialization");

  char *nameDirectory = "images";
  DIR *directory = opendir(nameDirectory);
  if (directory == NULL) {
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    // On ne plante pas, on retourne NULL si pas d'images
    printf("Dossier images introuvable\n");
    return NULL; 
  }

  size_t count = 0;
  struct ImageFile *imageFiles = tableauOfImages(&count, directory);
  SDL_Color colorText = {0, 0, 0, 255};
  
  for (size_t i = 0; i < count; ++i) {
    SDL_Surface *surfaceSelection =
        TTF_RenderUTF8_Blended(font, imageFiles[i].name, colorText);
    if (surfaceSelection) {
        imageFiles[i].texture = SDL_CreateTextureFromSurface(renderer, surfaceSelection);
        imageFiles[i].w = surfaceSelection->w;
        imageFiles[i].h = surfaceSelection->h;
        SDL_FreeSurface(surfaceSelection);
    }
  }

  const int margin = 8;
  int item_spacing = 6;
  int running = 1;
  char *result = NULL;

  while (running) {
    running = event_image_window(&result, count, imageFiles, margin, item_spacing);
    SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
    SDL_RenderClear(renderer);

    int y = margin;
    for (size_t i = 0; i < count; ++i) {
      if (imageFiles[i].texture) {
          SDL_Rect dst = {margin, y, imageFiles[i].w, imageFiles[i].h};
          SDL_RenderCopy(renderer, imageFiles[i].texture, NULL, &dst);
          y += imageFiles[i].h + item_spacing;
      }
    }
    SDL_RenderPresent(renderer);
  }

  for (size_t i = 0; i < count; ++i) {
    if (imageFiles[i].texture) SDL_DestroyTexture(imageFiles[i].texture);
    free(imageFiles[i].name);
  }
  free(imageFiles);
  SDL_DestroyWindow(window);
  SDL_DestroyRenderer(renderer);

  if (result) relativeToAbsolute(&result);
  return result;
}

// ================== TRAITEMENT D'IMAGE (Hough, Rotation, Preprocess) ==================

SDL_Surface *loadImage(const char *file) {
  SDL_Surface *surface = IMG_Load(file);
  if (surface == NULL) errx(EXIT_FAILURE, "error loadImage");
  return surface;
}

typedef struct { int *acc; int n_ang; int n_rho; double r_max; } Hough;

void hough_vote(SDL_Surface *s, Hough *h_acc) {
    if (SDL_MUSTLOCK(s)) SDL_LockSurface(s);
    int w = s->w, h = s->h;
    double *cos_t = malloc(h_acc->n_ang * sizeof(double));
    double *sin_t = malloc(h_acc->n_ang * sizeof(double));
    
    for(int t=0; t<h_acc->n_ang; t++) {
        double rad = (t * HOUGH_ANGLE_STEP) * DEG_TO_RAD;
        cos_t[t] = cos(rad); sin_t[t] = sin(rad);
    }

    for(int y=0; y<h; y+=2) { // Optimisation: saut de 2 pixels
        for(int x=0; x<w; x+=2) {
            // Ici on utilise get_gray qu'on a défini plus haut
            if(get_gray(s, x, y) < 128) { // Si pixel noir
                for(int t=0; t<h_acc->n_ang; t++) {
                    double r = x * cos_t[t] + y * sin_t[t];
                    int r_idx = (int)((r + h_acc->r_max) / (2 * h_acc->r_max) * h_acc->n_rho);
                    if(r_idx >=0 && r_idx < h_acc->n_rho) h_acc->acc[r_idx * h_acc->n_ang + t]++;
                }
            }
        }
    }
    free(cos_t); free(sin_t);
    if (SDL_MUSTLOCK(s)) SDL_UnlockSurface(s);
}

double find_skew_angle(SDL_Surface *s) {
    if(!s) return 0.0;
    Hough ha;
    ha.r_max = sqrt(s->w*s->w + s->h*s->h);
    ha.n_ang = (int)(180.0 / HOUGH_ANGLE_STEP);
    ha.n_rho = (int)(2 * ha.r_max);
    ha.acc = calloc(ha.n_ang * ha.n_rho, sizeof(int));

    hough_vote(s, &ha);

    int max_v = 0, best_t = 0;
    // Recherche de l'angle dominant entre 60 et 120 degrés (proche de 90)
    int t_start = (int)(60.0 / HOUGH_ANGLE_STEP);
    int t_end = (int)(120.0 / HOUGH_ANGLE_STEP);

    for(int t=t_start; t<t_end; t++) {
        for(int r=0; r<ha.n_rho; r++) {
            if(ha.acc[r*ha.n_ang + t] > max_v) {
                max_v = ha.acc[r*ha.n_ang + t];
                best_t = t;
            }
        }
    }
    free(ha.acc);
    // Ajustement pour trouver la déviation par rapport à la verticale
    return (best_t * HOUGH_ANGLE_STEP) - 90.0;
}

SDL_Surface *rotate_surface(SDL_Surface *src, double angle) {
    double rad = angle * DEG_TO_RAD;
    SDL_Surface *dst = SDL_CreateRGBSurfaceWithFormat(0, src->w, src->h, 32, SDL_PIXELFORMAT_RGBA8888);
    SDL_FillRect(dst, NULL, SDL_MapRGBA(dst->format, 255,255,255,255));

    if (SDL_MUSTLOCK(src)) SDL_LockSurface(src);
    if (SDL_MUSTLOCK(dst)) SDL_LockSurface(dst);

    int cx = src->w/2, cy = src->h/2;
    for(int y=0; y<src->h; y++) {
        for(int x=0; x<src->w; x++) {
            int sx = (int)(cos(rad)*(x-cx) + sin(rad)*(y-cy) + cx);
            int sy = (int)(-sin(rad)*(x-cx) + cos(rad)*(y-cy) + cy);
            if(sx>=0 && sx<src->w && sy>=0 && sy<src->h) {
                Uint32 *sp = (Uint32*)((Uint8*)src->pixels + sy*src->pitch) + sx;
                Uint32 *dp = (Uint32*)((Uint8*)dst->pixels + y*dst->pitch) + x;
                *dp = *sp;
            }
        }
    }
    if (SDL_MUSTLOCK(dst)) SDL_UnlockSurface(dst);
    if (SDL_MUSTLOCK(src)) SDL_UnlockSurface(src);
    return dst;
}

void rotateImage(SDL_Renderer *r, SDL_Surface *img, Button *b, int angle) {
    if(!img) return;
    SDL_Texture *t = SDL_CreateTextureFromSurface(r, img);
    // On garde les proportions de l'image, centrée dans la zone
    float scale = fminf((float)b->rect.w / img->w, (float)b->rect.h / img->h);
    SDL_Rect dst = {0, 0, (int)(img->w * scale), (int)(img->h * scale)};
    dst.x = b->rect.x + (b->rect.w - dst.w) / 2;
    dst.y = b->rect.y + (b->rect.h - dst.h) / 2;
    SDL_RenderCopyEx(r, t, NULL, &dst, angle, NULL, SDL_FLIP_NONE);
    SDL_DestroyTexture(t);
}

void displayImage(SDL_Renderer *r, SDL_Surface *img, Button *b) {
    rotateImage(r, img, b, 0);
}

// Rotation de 90° dans le sens horaire (la largeur et la hauteur sont échangées)
SDL_Surface *rotate_90(SDL_Surface *src) {
    SDL_Surface *img = SDL_ConvertSurfaceFormat(src, SDL_PIXELFORMAT_RGBA8888, 0);
    if (!img) return NULL;
    SDL_Surface *dst = SDL_CreateRGBSurfaceWithFormat(0, img->h, img->w, 32, SDL_PIXELFORMAT_RGBA8888);
    if (!dst) {
        SDL_FreeSurface(img);
        return NULL;
    }
    for (int y = 0; y < dst->h; y++) {
        for (int x = 0; x < dst->w; x++) {
            Uint32 *sp = (Uint32*)((Uint8*)img->pixels + (img->h - 1 - x) * img->pitch) + y;
            Uint32 *dp = (Uint32*)((Uint8*)dst->pixels + y * dst->pitch) + x;
            *dp = *sp;
        }
    }
    SDL_FreeSurface(img);
    return dst;
}

// ================== PROCESS IMAGE CORRIGÉ ==================
// Cette fonction prépare l'image pour le main.c (Conversion -> Binarisation -> Rotation)
// Elle NE FAIT PLUS la détection (car main.c s'en charge au moment du clic sur "Solve")

SDL_Surface* process_image(SDL_Surface *original) {
    if (!original) return NULL;

    printf("Processing image: Conversion...\n");
    // 1. Conversion en RGBA8888
    SDL_Surface *img = SDL_ConvertSurfaceFormat(original, SDL_PIXELFORMAT_RGBA8888, 0);

    // 1b. Mise à l'échelle : la détection utilise des tailles en pixels (lettres de 60 px max...),
    // donc on ramène les images trop grandes ou trop petites autour de 1100 px
    int max_side = (img->w > img->h) ? img->w : img->h;
    if (max_side > 1400 || max_side < 600) {
        double scale = 1100.0 / max_side;
        SDL_Surface *scaled = SDL_CreateRGBSurfaceWithFormat(0, (int)(img->w * scale), (int)(img->h * scale),
                                                             32, SDL_PIXELFORMAT_RGBA8888);
        if (scaled && SDL_SoftStretchLinear(img, NULL, scaled, NULL) == 0) {
            printf("Image redimensionnee : %dx%d -> %dx%d\n", img->w, img->h, scaled->w, scaled->h);
            SDL_FreeSurface(img);
            img = scaled;
        } else if (scaled) {
            SDL_FreeSurface(scaled);
        }
    }

    // 2. Binarisation (utilise la fonction définie plus haut)
    printf("Processing image: Binarization...\n");
    // seuil automatique, au moins 150 (valeur qui marchait pour les images de base)
    int threshold = otsu_threshold(img);
    if (threshold < 150) threshold = 150;
    printf("Seuil de binarisation : %d\n", threshold);
    binarize(img, threshold);

    // 3. Rotation Automatique
    printf("Processing image: Auto-Rotation...\n");
    double skew = find_skew_angle(img);
    printf("Correction rotation : %.2f degres\n", skew);
    
    SDL_Surface *rotated = NULL;
    // Si l'angle est significatif, on pivote
    if (fabs(skew) > 0.5) {
        rotated = rotate_surface(img, -skew);
        SDL_FreeSurface(img);
    } else {
        rotated = img;
    }

    // On retourne l'image propre. 
    // La détection (detect_grid_structure) sera appelée par main.c sur cette image retournée.
    return rotated;
}
