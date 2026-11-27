#include "grid_detection.h"
#include <SDL2/SDL_image.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <math.h>

// --- Structures internes ---

typedef struct {
    int x, y, w, h;
    int center_x, center_y;
    bool valid; 
} Blob;

typedef struct {
    Blob *blobs;
    size_t count;
    size_t capacity;
} BlobArray;

// --- Utilitaires ---

void init_blob_array(BlobArray *list) {
    list->count = 0;
    list->capacity = 100;
    list->blobs = malloc(sizeof(Blob) * list->capacity);
}

void add_blob_to_array(BlobArray *list, Blob b) {
    if (list->count >= list->capacity) {
        list->capacity *= 2;
        list->blobs = realloc(list->blobs, sizeof(Blob) * list->capacity);
    }
    list->blobs[list->count++] = b;
}

void free_blob_array(BlobArray *list) {
    free(list->blobs);
    list->count = 0;
}

void init_word_list(WordList *list) {
    list->word_count = 0;
    list->capacity = 10;
    list->words = malloc(sizeof(Word) * list->capacity);
}

void add_word_to_list(WordList *list, Word word) {
    if (list->word_count >= list->capacity) {
        list->capacity *= 2;
        list->words = realloc(list->words, sizeof(Word) * list->capacity);
    }
    list->words[list->word_count++] = word;
}

void free_word_list(WordList *list) {
    if (!list->words) return;
    for (int i = 0; i < list->word_count; i++) {
        free(list->words[i].letters);
    }
    free(list->words);
    list->word_count = 0;
}

Letter blob_to_letter(Blob b) {
    Letter l;
    l.x0 = b.x;
    l.y0 = b.y;
    l.x1 = b.x + b.w;
    l.y1 = b.y + b.h;
    return l;
}

// --- NOUVEAU : Fonction de Nettoyage d'Image (Despeckle) ---
// Supprime les pixels noirs isolés (bruit) avant la détection
void clean_image_noise(Uint32 *pixels, int w, int h, SDL_PixelFormat *fmt) {
    // On fait une copie pour ne pas influencer le calcul en cours de route
    bool *keep_mask = malloc(w * h * sizeof(bool));
    
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            Uint8 r, g, b, a;
            SDL_GetRGBA(pixels[y * w + x], fmt, &r, &g, &b, &a);
            
            // Si pixel blanc, on s'en fiche
            if (r > 150) {
                keep_mask[y * w + x] = false; 
                continue;
            }

            // Si pixel noir, on compte ses voisins noirs (8-connexité)
            int neighbors = 0;
            for (int dy = -1; dy <= 1; dy++) {
                for (int dx = -1; dx <= 1; dx++) {
                    if (dx == 0 && dy == 0) continue;
                    int nx = x + dx;
                    int ny = y + dy;
                    if (nx >= 0 && nx < w && ny >= 0 && ny < h) {
                        Uint8 nr, ng, nb, na;
                        SDL_GetRGBA(pixels[ny * w + nx], fmt, &nr, &ng, &nb, &na);
                        if (nr < 150) neighbors++;
                    }
                }
            }

            // Si moins de 2 voisins, c'est du bruit (point isolé ou pixel orphelin)
            if (neighbors < 2) keep_mask[y * w + x] = false; // A supprimer
            else keep_mask[y * w + x] = true; // A garder
        }
    }

    // Application du nettoyage
    for (int i = 0; i < w * h; i++) {
        if (!keep_mask[i]) {
            // On le met en blanc
            pixels[i] = SDL_MapRGBA(fmt, 255, 255, 255, 255);
        }
    }
    free(keep_mask);
}

// --- Etape 1: Flood Fill ---

void flood_fill(Uint32 *pixels, int w, int h, bool *visited, int x, int y, Blob *blob) {
    int capacity = 20000;
    int *stack_x = malloc(capacity * sizeof(int));
    int *stack_y = malloc(capacity * sizeof(int));
    int sp = 0;

    stack_x[sp] = x;
    stack_y[sp] = y;
    sp++;
    visited[y * w + x] = true;

    int min_x = x, max_x = x, min_y = y, max_y = y;

    while (sp > 0) {
        sp--;
        int cx = stack_x[sp];
        int cy = stack_y[sp];

        if (cx < min_x) min_x = cx;
        if (cx > max_x) max_x = cx;
        if (cy < min_y) min_y = cy;
        if (cy > max_y) max_y = cy;

        int dx[] = {1, -1, 0, 0};
        int dy[] = {0, 0, 1, -1};

        for (int i = 0; i < 4; i++) {
            int nx = cx + dx[i];
            int ny = cy + dy[i];

            if (nx >= 0 && nx < w && ny >= 0 && ny < h) {
                if (!visited[ny * w + nx]) {
                    Uint8 r, g, b, a;
                    SDL_GetRGBA(pixels[ny * w + nx], SDL_AllocFormat(SDL_PIXELFORMAT_RGBA8888), &r, &g, &b, &a);
                    
                    if (r < 150) { 
                        if (sp < capacity - 1) {
                            visited[ny * w + nx] = true;
                            stack_x[sp] = nx;
                            stack_y[sp] = ny;
                            sp++;
                        }
                    }
                }
            }
        }
    }

    blob->x = min_x;
    blob->y = min_y;
    blob->w = max_x - min_x + 1;
    blob->h = max_y - min_y + 1;
    blob->center_x = min_x + blob->w / 2;
    blob->center_y = min_y + blob->h / 2;
    blob->valid = true;

    free(stack_x);
    free(stack_y);
}

// --- Etape 2: Fusion Sécurisée ---

void merge_fragmented_blobs(BlobArray *list) {
    int merge_threshold = 4; 
    int huge_threshold = 60; 

    for (size_t i = 0; i < list->count; i++) {
        if (!list->blobs[i].valid) continue;

        for (size_t j = i + 1; j < list->count; j++) {
            if (!list->blobs[j].valid) continue;

            Blob *b1 = &list->blobs[i];
            Blob *b2 = &list->blobs[j];

            if (b1->w > huge_threshold || b1->h > huge_threshold) continue;
            if (b2->w > huge_threshold || b2->h > huge_threshold) continue;

            int y_diff = abs(b1->center_y - b2->center_y);
            if (y_diff > (b1->h / 2) + 5 && y_diff > (b2->h / 2) + 5) continue;

            int dist_x = 0;
            if (b2->x > b1->x + b1->w) dist_x = b2->x - (b1->x + b1->w);
            else if (b1->x > b2->x + b2->w) dist_x = b1->x - (b2->x + b2->w);

            if (dist_x < merge_threshold) {
                bool b1_is_big = (b1->w > 8 && b1->h > 10);
                bool b2_is_big = (b2->w > 8 && b2->h > 10);
                if (b1_is_big && b2_is_big) continue;

                // Un I (fin et aussi haut que son voisin) est une lettre entiere, pas un morceau
                int h_max = (b1->h > b2->h) ? b1->h : b2->h;
                bool b1_is_i = (b1->h * 3 > h_max * 2 && b1->w * 3 < b1->h);
                bool b2_is_i = (b2->h * 3 > h_max * 2 && b2->w * 3 < b2->h);
                if (b1_is_i || b2_is_i) continue;

                int new_x = (b1->x < b2->x) ? b1->x : b2->x;
                int new_y = (b1->y < b2->y) ? b1->y : b2->y;
                int max_x = ((b1->x + b1->w) > (b2->x + b2->w)) ? (b1->x + b1->w) : (b2->x + b2->w);
                int max_y = ((b1->y + b1->h) > (b2->y + b2->h)) ? (b1->y + b1->h) : (b2->y + b2->h);

                b1->x = new_x;
                b1->y = new_y;
                b1->w = max_x - new_x;
                b1->h = max_y - new_y;
                b1->center_x = b1->x + b1->w / 2;
                b1->center_y = b1->y + b1->h / 2;

                b2->valid = false;
                j = i; 
            }
        }
    }
}

// --- Etape 3: Découpage et Validation (Correction Bruit vs "I") ---

void split_and_add_final(BlobArray *final_list, Blob b) {
    if (!b.valid) return;

    bool is_valid_char = false;

    // Règle 1 : Lettre normale
    if (b.w >= 3 && b.h >= 3) is_valid_char = true;

    // Règle 2 : Lettre fine verticale (Ex: I, l, 1)
    // CORRECTION ICI : On autorise les objets fins SEULEMENT s'ils sont assez hauts
    // Un point de bruit fait souvent 2x2 ou 2x3. Un I fait plutôt 2x6 ou 1x5.
    if (b.w >= 1 && b.h >= 5) is_valid_char = true;

    // Exception : Si c'est vraiment petit (ex: 2x4), ça peut être un I abimé
    // MAIS il faut que ce soit plus haut que large (ratio vertical)
    if (b.w <= 3 && b.h >= 4 && b.h > b.w) is_valid_char = true;

    // Si c'est petit et carré (ex: 2x2, 3x3), c'est du bruit -> On rejette
    if (b.w <= 3 && b.h <= 3) is_valid_char = false;

    // Règle 3 : Rejet des bordures immenses
    if (b.w > 60 || b.h > 60) is_valid_char = false; 

    if (!is_valid_char) return;

    // Découpage "AA"
    float ratio = (float)b.w / (float)b.h;
    if (ratio > 1.55 && b.w > 15) {
        int estimated_chars = (int)(ratio + 0.5); 
        if (estimated_chars < 2) estimated_chars = 2;

        int new_w = b.w / estimated_chars;

        for (int i = 0; i < estimated_chars; i++) {
            Blob split_blob = b;
            split_blob.x = b.x + (i * new_w);
            split_blob.w = new_w; 
            split_blob.center_x = split_blob.x + split_blob.w / 2;
            add_blob_to_array(final_list, split_blob);
        }
    } else {
        add_blob_to_array(final_list, b);
    }
}

// --- Etape 5: Lettres collées ---
// Deux lettres collées par un petit bout (empattement) forment un blob bien plus large que la lettre
// médiane, avec une colonne presque vide vers le milieu. Elles se touchent en haut ou en bas :
// la colonne doit être vide au centre (sinon c'est la barre d'un H).
void split_touching(BlobArray *out, Blob b, Uint32 *pixels, int img_w, SDL_PixelFormat *fmt, int median_w) {
    if (b.w * 2 > median_w * 3 && b.h >= 8) {
        int best_x = -1, best_ink = b.h;
        int center = b.x + b.w / 2;
        for (int x = b.x + b.w / 4; x < b.x + b.w * 3 / 4; x++) {
            int ink = 0, ink_middle = 0;
            for (int y = b.y; y < b.y + b.h; y++) {
                Uint8 r, g, bl, a;
                SDL_GetRGBA(pixels[y * img_w + x], fmt, &r, &g, &bl, &a);
                if (r < 150) {
                    ink++;
                    if (y >= b.y + b.h / 5 && y < b.y + b.h - b.h / 5) ink_middle++;
                }
            }
            // à égalité, on coupe près du centre
            if (ink_middle == 0 && (ink < best_ink || (ink == best_ink && abs(x - center) < abs(best_x - center)))) {
                best_ink = ink;
                best_x = x;
            }
        }
        if (best_x >= 0 && best_ink * 8 <= b.h) {
            Blob left = b, right = b;
            left.w = best_x - b.x;
            right.x = best_x + 1;
            right.w = b.x + b.w - right.x;
            left.center_x = left.x + left.w / 2;
            right.center_x = right.x + right.w / 2;
            split_touching(out, left, pixels, img_w, fmt, median_w);
            split_touching(out, right, pixels, img_w, fmt, median_w);
            return;
        }
    }
    add_blob_to_array(out, b);
}

// --- Pipeline Principal ---

int compare_int(const void *a, const void *b) {
    return *(const int *)a - *(const int *)b;
}

int median_blob_height(BlobArray *list) {
    if (list->count == 0) return 0;
    int *heights = malloc(list->count * sizeof(int));
    for (size_t i = 0; i < list->count; i++) heights[i] = list->blobs[i].h;
    qsort(heights, list->count, sizeof(int), compare_int);
    int median = heights[list->count / 2];
    free(heights);
    return median;
}

int median_blob_width(BlobArray *list) {
    if (list->count == 0) return 0;
    int *widths = malloc(list->count * sizeof(int));
    for (size_t i = 0; i < list->count; i++) widths[i] = list->blobs[i].w;
    qsort(widths, list->count, sizeof(int), compare_int);
    int median = widths[list->count / 2];
    free(widths);
    return median;
}

// --- Etape 4: Suppression du bruit (blobs bien plus petits ou plus grands que les lettres) ---
void remove_small_blobs(BlobArray *list) {
    if (list->count < 5) return;
    size_t total = list->count;

    // 1. trop petit : bruit
    int median = median_blob_height(list);
    size_t kept = 0;
    for (size_t i = 0; i < list->count; i++) {
        if (list->blobs[i].h * 2 >= median) list->blobs[kept++] = list->blobs[i];
    }
    list->count = kept;

    // 2. trop grand (morceau de trait de la grille, titre, dessin...), avec la médiane sans le bruit
    median = median_blob_height(list);
    kept = 0;
    for (size_t i = 0; i < list->count; i++) {
        if (list->blobs[i].h * 5 <= median * 8) list->blobs[kept++] = list->blobs[i];
    }
    list->count = kept;
    printf("Bruit : %zu blobs enleves sur %zu (hauteur mediane %d)\n", total - kept, total, median);
}

BlobArray get_all_blobs(SDL_Surface *surface) {
    BlobArray raw_list;
    init_blob_array(&raw_list);

    int w = surface->w;
    int h = surface->h;
    bool *visited = calloc(w * h, sizeof(bool));
    
    SDL_Surface *fmt_surf = SDL_ConvertSurfaceFormat(surface, SDL_PIXELFORMAT_RGBA8888, 0);
    Uint32 *pixels = (Uint32 *)fmt_surf->pixels;

    // NOUVEAU : On nettoie l'image avant de chercher les blobs
    // Cela supprime physiquement les petits points noirs isolés
    clean_image_noise(pixels, w, h, fmt_surf->format);

    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            if (visited[y * w + x]) continue;
            
            Uint8 r, g, b, a;
            SDL_GetRGBA(pixels[y * w + x], fmt_surf->format, &r, &g, &b, &a);

            if (r < 150) { 
                Blob b_struct;
                flood_fill(pixels, w, h, visited, x, y, &b_struct);
                if (b_struct.w > 0 && b_struct.h > 0) {
                    add_blob_to_array(&raw_list, b_struct);
                }
            }
        }
    }

    merge_fragmented_blobs(&raw_list);

    BlobArray final_list;
    init_blob_array(&final_list);

    for (size_t i = 0; i < raw_list.count; i++) {
        split_and_add_final(&final_list, raw_list.blobs[i]);
    }
    remove_small_blobs(&final_list);

    BlobArray separated;
    init_blob_array(&separated);
    int median_w = median_blob_width(&final_list);
    for (size_t i = 0; i < final_list.count; i++) {
        split_touching(&separated, final_list.blobs[i], pixels, w, fmt_surf->format, median_w);
    }
    free_blob_array(&final_list);
    final_list = separated;

    SDL_FreeSurface(fmt_surf);
    free(visited);
    free_blob_array(&raw_list);

    return final_list;
}

// --- Tris et Sauvegarde (Inchangé) ---

int compare_blobs_y(const void *a, const void *b) {
    Blob *ba = (Blob *)a;
    Blob *bb = (Blob *)b;
    return ba->center_y - bb->center_y;
}

int compare_blobs_x(const void *a, const void *b) {
    Blob *ba = (Blob *)a;
    Blob *bb = (Blob *)b;
    return ba->center_x - bb->center_x;
}

WordList structure_blobs_into_words(Blob *blobs, int count) {
    WordList wlist;
    init_word_list(&wlist);
    
    if (count == 0) return wlist;

    qsort(blobs, count, sizeof(Blob), compare_blobs_y);

    Word current_line;
    current_line.letter_count = 0;
    current_line.capacity = 10;
    current_line.letters = malloc(sizeof(Letter) * current_line.capacity);

    int current_y = blobs[0].center_y;
    int line_threshold = (blobs[0].h / 2 > 5) ? blobs[0].h / 2 : 10;
    
    for (int i = 0; i < count; i++) {
        if (abs(blobs[i].center_y - current_y) > line_threshold) {
            if (current_line.letter_count > 0) {
                add_word_to_list(&wlist, current_line);
            }
            
            current_line.letter_count = 0;
            current_line.capacity = 10;
            current_line.letters = malloc(sizeof(Letter) * current_line.capacity);
            current_y = blobs[i].center_y;
            line_threshold = (blobs[i].h / 2 > 5) ? blobs[i].h / 2 : 10;
        }

        if (current_line.letter_count >= current_line.capacity) {
            current_line.capacity *= 2;
            current_line.letters = realloc(current_line.letters, sizeof(Letter) * current_line.capacity);
        }
        current_line.letters[current_line.letter_count++] = blob_to_letter(blobs[i]);
    }
    
    if (current_line.letter_count > 0) {
        add_word_to_list(&wlist, current_line);
    } else {
        free(current_line.letters);
    }
    
    for(int i=0; i<wlist.word_count; i++) {
         for(int j=0; j<wlist.words[i].letter_count-1; j++) {
             for(int k=0; k<wlist.words[i].letter_count-j-1; k++) {
                 if(wlist.words[i].letters[k].x0 > wlist.words[i].letters[k+1].x0) {
                     Letter temp = wlist.words[i].letters[k];
                     wlist.words[i].letters[k] = wlist.words[i].letters[k+1];
                     wlist.words[i].letters[k+1] = temp;
                 }
             }
         }
    }

    return wlist;
}

void save_debug_image(SDL_Surface *src, Blob *blobs, int count, const char *filename) {
    if (!src || count == 0) return;

    SDL_Surface *copy = SDL_ConvertSurface(src, src->format, 0);
    Uint32 green = SDL_MapRGB(copy->format, 0, 255, 0);

    for (int i = 0; i < count; i++) {
        SDL_Rect r = {blobs[i].x, blobs[i].y, blobs[i].w, blobs[i].h};
        
        SDL_Rect top = {r.x, r.y, r.w, 2};
        SDL_Rect bot = {r.x, r.y + r.h - 2, r.w, 2};
        SDL_Rect left = {r.x, r.y, 2, r.h};
        SDL_Rect rig = {r.x + r.w - 2, r.y, 2, r.h};
        
        SDL_FillRect(copy, &top, green);
        SDL_FillRect(copy, &bot, green);
        SDL_FillRect(copy, &left, green);
        SDL_FillRect(copy, &rig, green);
    }
    
    char path[256];
    snprintf(path, sizeof(path), "algorithmic/%s", filename);
    SDL_SaveBMP(copy, path);
    SDL_FreeSurface(copy);
    printf("Image sauvegardee : %s\n", path);
}

// --- Decoupage en zones ---

#define MAX_ZONES 64

int compare_blobs_left(const void *a, const void *b) {
    return ((Blob *)a)->x - ((Blob *)b)->x;
}

int compare_blobs_top(const void *a, const void *b) {
    return ((Blob *)a)->y - ((Blob *)b)->y;
}

void zone_bounds(BlobArray *zone, int *x0, int *y0, int *x1, int *y1) {
    *x0 = *y0 = 1 << 30;
    *x1 = *y1 = -1;
    for (size_t i = 0; i < zone->count; i++) {
        Blob *b = &zone->blobs[i];
        if (b->x < *x0) *x0 = b->x;
        if (b->y < *y0) *y0 = b->y;
        if (b->x + b->w > *x1) *x1 = b->x + b->w;
        if (b->y + b->h > *y1) *y1 = b->y + b->h;
    }
}

// Plus grand vide entre les blobs sur un axe (blobs tries par x ou par y). Renvoie l'indice ou couper.
size_t biggest_gap(Blob *blobs, size_t count, bool axis_x, int *gap_out) {
    int end = axis_x ? blobs[0].x + blobs[0].w : blobs[0].y + blobs[0].h;
    size_t cut = 0;
    *gap_out = 0;
    for (size_t i = 1; i < count; i++) {
        int start = axis_x ? blobs[i].x : blobs[i].y;
        if (start - end > *gap_out) {
            *gap_out = start - end;
            cut = i;
        }
        int e = axis_x ? blobs[i].x + blobs[i].w : blobs[i].y + blobs[i].h;
        if (e > end) end = e;
    }
    return cut;
}

// Coupe recursivement les blobs la ou il y a le plus grand vide (en x ou en y), tant qu'il depasse min_gap
void xy_cut(Blob *blobs, size_t count, int min_gap, BlobArray *zones, int *nb_zones) {
    if (count == 0) return;

    int gap_x, gap_y;
    qsort(blobs, count, sizeof(Blob), compare_blobs_top);
    size_t cut_y = biggest_gap(blobs, count, false, &gap_y);
    qsort(blobs, count, sizeof(Blob), compare_blobs_left);
    size_t cut_x = biggest_gap(blobs, count, true, &gap_x);

    if ((gap_x <= min_gap && gap_y <= min_gap) || *nb_zones >= MAX_ZONES - 1) {
        init_blob_array(&zones[*nb_zones]);
        for (size_t i = 0; i < count; i++) add_blob_to_array(&zones[*nb_zones], blobs[i]);
        (*nb_zones)++;
        return;
    }

    size_t cut = cut_x;
    if (gap_y > gap_x) {
        qsort(blobs, count, sizeof(Blob), compare_blobs_top);
        cut = cut_y;
    }
    xy_cut(blobs, cut, min_gap, zones, nb_zones);
    xy_cut(blobs + cut, count - cut, min_gap, zones, nb_zones);
}

static int cached_min_gap = 0;
static BlobArray cached_grid_blobs = {NULL, 0, 0};
static BlobArray cached_list_blobs = {NULL, 0, 0};
static bool detection_done = false;

void perform_global_detection(SDL_Surface *surface) {
    if (detection_done) {
        free(cached_grid_blobs.blobs);
        free(cached_list_blobs.blobs);
        cached_grid_blobs.count = 0;
        cached_list_blobs.count = 0;
    }

    BlobArray all_blobs = get_all_blobs(surface);
    
    if (all_blobs.count == 0) {
        detection_done = true;
        return;
    }

    // Decoupage de la page en zones (grille, liste, titre...) separees par de grands vides
    int min_gap = median_blob_height(&all_blobs) * 3 / 2;
    cached_min_gap = min_gap;
    BlobArray zones[MAX_ZONES];
    int nb_zones = 0;
    xy_cut(all_blobs.blobs, all_blobs.count, min_gap, zones, &nb_zones);

    // La grille est la zone qui a le plus de lettres
    int g = 0;
    for (int i = 1; i < nb_zones; i++) {
        if (zones[i].count > zones[g].count) g = i;
    }
    int gx0, gy0, gx1, gy1;
    zone_bounds(&zones[g], &gx0, &gy0, &gx1, &gy1);

    // La liste est du cote de la grille (gauche, droite, haut, bas) qui a le plus de lettres
    int side[MAX_ZONES];
    size_t side_count[4] = {0, 0, 0, 0};
    for (int i = 0; i < nb_zones; i++) {
        int x0, y0, x1, y1;
        zone_bounds(&zones[i], &x0, &y0, &x1, &y1);
        if (i == g) side[i] = -1;
        else if (x1 <= gx0) side[i] = 0;
        else if (x0 >= gx1) side[i] = 1;
        else if (y1 <= gy0) side[i] = 2;
        else if (y0 >= gy1) side[i] = 3;
        else side[i] = -1;
        if (side[i] >= 0) side_count[side[i]] += zones[i].count;
    }
    int list_side = 0;
    for (int s = 1; s < 4; s++) {
        if (side_count[s] > side_count[list_side]) list_side = s;
    }

    init_blob_array(&cached_list_blobs);
    for (int i = 0; i < nb_zones; i++) {
        if (side[i] == list_side) {
            for (size_t j = 0; j < zones[i].count; j++) add_blob_to_array(&cached_list_blobs, zones[i].blobs[j]);
        }
        if (i != g) free_blob_array(&zones[i]);
    }
    cached_grid_blobs = zones[g];
    printf("Zones : %d, grille %zu lettres, liste %zu lettres\n", nb_zones, cached_grid_blobs.count, cached_list_blobs.count);

    save_debug_image(surface, cached_grid_blobs.blobs, cached_grid_blobs.count, "grid.bmp");
    if (cached_list_blobs.count > 0) {
        save_debug_image(surface, cached_list_blobs.blobs, cached_list_blobs.count, "list.bmp");
    }

    free(all_blobs.blobs);
    detection_done = true;
}

WordList detect_grid_structure(SDL_Surface *surface) {
    perform_global_detection(surface);
    WordList list = structure_blobs_into_words(cached_grid_blobs.blobs, cached_grid_blobs.count);

    // Toutes les lignes d'une grille ont la meme longueur : une ligne bien plus courte est du bruit
    int max_len = 0;
    for (int i = 0; i < list.word_count; i++) {
        if (list.words[i].letter_count > max_len) max_len = list.words[i].letter_count;
    }
    int kept = 0;
    for (int i = 0; i < list.word_count; i++) {
        if (list.words[i].letter_count * 2 >= max_len) list.words[kept++] = list.words[i];
        else free(list.words[i].letters);
    }
    list.word_count = kept;
    return list;
}

WordList detect_list_structure(SDL_Surface *surface) {
    if (!detection_done) {
        perform_global_detection(surface);
    }
    WordList lines = structure_blobs_into_words(cached_list_blobs.blobs, cached_list_blobs.count);

    // Une ligne peut contenir plusieurs mots (liste en colonnes) : on coupe aux grands espaces
    WordList wlist;
    init_word_list(&wlist);
    for (int i = 0; i < lines.word_count; i++) {
        Word *line = &lines.words[i];
        int start = 0;
        for (int j = 1; j <= line->letter_count; j++) {
            if (j < line->letter_count && line->letters[j].x0 - line->letters[j - 1].x1 <= cached_min_gap) continue;
            Word w;
            w.letter_count = j - start;
            w.capacity = w.letter_count;
            w.letters = malloc(sizeof(Letter) * w.capacity);
            memcpy(w.letters, line->letters + start, sizeof(Letter) * w.letter_count);
            add_word_to_list(&wlist, w);
            start = j;
        }
    }
    free_word_list(&lines);
    return wlist;
}
