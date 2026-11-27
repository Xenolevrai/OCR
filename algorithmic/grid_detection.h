#ifndef GRID_DETECTION_H
#define GRID_DETECTION_H

#include <SDL2/SDL.h>

// --- Structures de Données ---

// Représente une lettre détectée (coordonnées)
typedef struct {
    int x0, y0; // Coin haut-gauche
    int x1, y1; // Coin bas-droite (exclusif ou inclusif, ici on utilisera width/height pour calculer)
} Letter;

// Représente un "mot" (une ligne de la grille ou un mot de la liste)
typedef struct {
    Letter *letters;
    int letter_count;
    int capacity; // Pour l'allocation dynamique interne
} Word;

// La liste complète des éléments détectés
typedef struct {
    Word *words;
    int word_count;
    int capacity;
} WordList;

// --- Prototypes des Fonctions ---

// Détecte la grille principale et retourne une liste structurée (lignes de la grille)
// Effet de bord : Crée "grid.bmp" avec des cadres verts
WordList detect_grid_structure(SDL_Surface *surface);

// Détecte la liste des mots à trouver
// Effet de bord : Crée "list.bmp" avec des cadres verts
WordList detect_list_structure(SDL_Surface *surface);

// Utilitaires pour la gestion mémoire (à utiliser dans le main ou ailleurs)
void free_word_list(WordList *list);

#endif
