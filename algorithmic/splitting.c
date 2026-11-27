#include "splitting.h"
#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h> // Nécessaire pour mkdir

void save_letters(SDL_Surface *image, WordList list, int is_grid) {
    // Sécurité : si l'image ou la liste est vide, on arrête
    if (!image || list.word_count == 0) return;

    // 1. Définition et création du dossier de sortie
    const char *folder = is_grid ? "grid_letters" : "list_letters";
    
    struct stat st = {0};
    if (stat(folder, &st) == -1) {
        mkdir(folder, 0700); // Crée le dossier avec les droits d'écriture
    }

    // 2. Parcours de tous les mots (blocs) et de toutes les lettres
    for (int i = 0; i < list.word_count; i++) {
        for (int j = 0; j < list.words[i].letter_count; j++) {
            
            Letter l = list.words[i].letters[j];
            
            // Calcul des dimensions de la lettre
            int w = l.x1 - l.x0;
            int h = l.y1 - l.y0;

            char filename[256];
            snprintf(filename, sizeof(filename), "%s/letter_%d_%d.bmp", folder, i, j);

            // On ignore les parasites trop petits (moins de 2 pixels), et on supprime l'ancienne image
            if (w < 2 || h < 2) { remove(filename); continue; }

            // 3. Création de la surface pour la lettre isolée
            // IMPORTANT : Utiliser SDL_CreateRGBSurfaceWithFormat pour garder le bon format de couleurs
            SDL_Surface *letter_surf = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_RGBA8888);
            
            if (!letter_surf) {
                printf("Erreur création surface lettre: %s\n", SDL_GetError());
                continue;
            }

            // On remplit d'abord de blanc (nettoyage)
            SDL_FillRect(letter_surf, NULL, SDL_MapRGBA(letter_surf->format, 255, 255, 255, 255));

            // 4. Copie des pixels de l'image originale vers la petite surface
            SDL_Rect src_rect = {l.x0, l.y0, w, h};
            SDL_Rect dst_rect = {0, 0, w, h};
            
            if (SDL_BlitSurface(image, &src_rect, letter_surf, &dst_rect) != 0) {
                printf("Erreur Blit sur lettre %d_%d: %s\n", i, j, SDL_GetError());
            }

            // 5. Sauvegarde du fichier
            // Le format est : dossier/letter_MotIndex_LettreIndex.bmp
            
            if (SDL_SaveBMP(letter_surf, filename) != 0) {
                printf("Erreur sauvegarde BMP %s: %s\n", filename, SDL_GetError());
            }

            // Libération de la mémoire de la petite surface
            SDL_FreeSurface(letter_surf);
        }
    }
}


void save_result(SDL_Renderer* renderer, WordList list)
{
    if (list.word_count == 0 || list.words[0].letter_count == 0)
    {
        fprintf(stderr, "Error WordList empty\n");
        return;
    }


    Letter first_letter = list.words[0].letters[0];
    int min_x = first_letter.x0;
    int min_y = first_letter.y0;
    int max_x = first_letter.x1;
    int max_y = first_letter.y1;

    for (int i = 0; i < list.word_count; i++)
    {
        for (int j = 0; j < list.words[i].letter_count; j++)
        {
            Letter l = list.words[i].letters[j];

            if (l.x0 < min_x) min_x = l.x0;
            if (l.y0 < min_y) min_y = l.y0;

            if (l.x1 > max_x) max_x = l.x1;
            if (l.y1 > max_y) max_y = l.y1;
        }
    }

    const int PADDING = 5;

    SDL_Rect grid_display_rect =
    {
        .x = min_x- PADDING,
        .y = min_y- PADDING,
        .w =(max_x - min_x) + (2 * PADDING),
        .h = (max_y - min_y) + (2 * PADDING)
    };

    if (grid_display_rect.x < 0)
    {
        grid_display_rect.w += grid_display_rect.x;
        grid_display_rect.x = 0;
    }
    if (grid_display_rect.y < 0)
    {
        grid_display_rect.h += grid_display_rect.y;
        grid_display_rect.y = 0;
    }

    int w = grid_display_rect.w;
    int h = grid_display_rect.h;


    if (w <= 0 || h <= 0)
    {
        fprintf(stderr, "Error grid dimension\n");
        return;
    }

    SDL_Surface *surface = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
    if (!surface) {
        fprintf(stderr, "Error creating the surface %s\n", SDL_GetError());
        return;
    }

    if (SDL_RenderReadPixels(renderer, &grid_display_rect, surface->format->format, surface->pixels, surface->pitch) != 0)
    {
        fprintf(stderr, "Error pixels reading %s\n", SDL_GetError());
        SDL_FreeSurface(surface);
        return;
    }

    const char* filename = "results/output.bmp";

    if (SDL_SaveBMP(surface, filename) != 0)
    {
        fprintf(stderr, "Error saving the image %s\n", SDL_GetError());
    }

    if (grid_display_rect.x < 0) grid_display_rect.x = 0;
    if (grid_display_rect.y < 0) grid_display_rect.y = 0;

    SDL_FreeSurface(surface);
}
