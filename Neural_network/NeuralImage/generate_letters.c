// Usage : ./generate_letters dossier_sortie police1.ttf [police2.ttf ...]
// Cree dossier_sortie/A/*.bmp ... dossier_sortie/Z/*.bmp a partir des polices
#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static const int tailles[] = {12, 15, 18, 28, 40};
static const int angles[] = {-6, 0, 6};
static const double largeurs[] = {1.0, 0.7}; // 0.7 : lettre compressee (police condensee)

static int noir(SDL_Surface *s, int x, int y) {
    if (x < 0 || y < 0 || x >= s->w || y >= s->h) return 0;
    Uint8 r, g, b;
    SDL_GetRGB(((Uint32 *)s->pixels)[y * (s->pitch / 4) + x], s->format, &r, &g, &b);
    return (r + g + b) / 3 < 128;
}

// rotation, compression horizontale, binarisation, et epaississement si gras
static SDL_Surface *transformer(SDL_Surface *src, double angle_deg, double largeur, int gras) {
    double a = angle_deg * M_PI / 180.0, c = cos(a), s = sin(a);
    int w = (int)((fabs(src->w * c) + fabs(src->h * s)) * largeur) + 4;
    int h = (int)(fabs(src->w * s) + fabs(src->h * c)) + 4;
    SDL_Surface *dst = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_RGBA8888);
    if (!dst) return NULL;
    Uint32 blanc = SDL_MapRGB(dst->format, 255, 255, 255);
    Uint32 encre = SDL_MapRGB(dst->format, 0, 0, 0);
    Uint32 *p = dst->pixels;

    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            double dx = (x - w / 2.0) / largeur, dy = y - h / 2.0;
            int sx = (int)floor(c * dx + s * dy + src->w / 2.0);
            int sy = (int)floor(-s * dx + c * dy + src->h / 2.0);
            int n = noir(src, sx, sy);
            if (gras) n = n || noir(src, sx + 1, sy) || noir(src, sx, sy + 1);
            p[y * (dst->pitch / 4) + x] = n ? encre : blanc;
        }
    return dst;
}

int main(int argc, char **argv) {
    if (argc < 3) {
        fprintf(stderr, "Usage : %s dossier_sortie police1.ttf [police2.ttf ...]\n", argv[0]);
        return 1;
    }
    if (SDL_Init(0) != 0 || TTF_Init() != 0) {
        fprintf(stderr, "Erreur SDL : %s\n", SDL_GetError());
        return 1;
    }

    const char *sortie = argv[1];
    mkdir(sortie, 0755);
    char chemin[1024];
    for (char c = 'A'; c <= 'Z'; c++) {
        snprintf(chemin, sizeof(chemin), "%s/%c", sortie, c);
        mkdir(chemin, 0755);
    }

    int total = 0;
    SDL_Color c_noir = {0, 0, 0, 255}, c_blanc = {255, 255, 255, 255};
    for (int f = 2; f < argc; f++) {
        const char *nom = strrchr(argv[f], '/');
        nom = nom ? nom + 1 : argv[f];

        for (size_t t = 0; t < sizeof(tailles) / sizeof(tailles[0]); t++) {
            TTF_Font *police = TTF_OpenFont(argv[f], tailles[t]);
            if (!police) {
                printf("Police ignoree : %s\n", argv[f]);
                break;
            }
            for (char c = 'A'; c <= 'Z'; c++) {
                SDL_Surface *g = TTF_RenderGlyph_Shaded(police, c, c_noir, c_blanc);
                if (!g) continue;
                SDL_Surface *lettre = SDL_ConvertSurfaceFormat(g, SDL_PIXELFORMAT_RGBA8888, 0);
                SDL_FreeSurface(g);
                if (!lettre) continue;

                for (size_t a = 0; a < sizeof(angles) / sizeof(angles[0]); a++)
                    for (size_t l = 0; l < sizeof(largeurs) / sizeof(largeurs[0]); l++)
                        for (int gras = 0; gras <= 1; gras++) {
                            SDL_Surface *img = transformer(lettre, angles[a], largeurs[l], gras);
                            if (!img) continue;
                            snprintf(chemin, sizeof(chemin), "%s/%c/%s_%d_%d_%zu_%d.bmp",
                                     sortie, c, nom, tailles[t], angles[a], l, gras);
                            if (SDL_SaveBMP(img, chemin) == 0) total++;
                            SDL_FreeSurface(img);
                        }
                SDL_FreeSurface(lettre);
            }
            TTF_CloseFont(police);
        }
    }

    printf("%d images generees dans %s\n", total, sortie);
    TTF_Quit();
    SDL_Quit();
    return 0;
}
