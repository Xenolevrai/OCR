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
