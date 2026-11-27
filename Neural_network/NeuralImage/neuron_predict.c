#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "neural.h"

// poids en texte : meme valeurs sur toutes les machines
#define ENTETE_POIDS "OCR_POIDS"
#define VERSION_POIDS 1
#define TAILLE_MAX_BMP 4096

double sigmoide(double x) {
    return 1.0 / (1.0 + exp(-x));
}

void allouer_poids(Network *net) {
    net->W_entree_cache = malloc(NB_ENTREES * sizeof(double*));
    for (int i = 0; i < NB_ENTREES; i++)
        net->W_entree_cache[i] = calloc(NB_CACHES, sizeof(double));
    net->B_cache = calloc(NB_CACHES, sizeof(double));
    net->W_cache_sortie = malloc(NB_CACHES * sizeof(double*));
    for (int j = 0; j < NB_CACHES; j++)
        net->W_cache_sortie[j] = calloc(NB_SORTIES, sizeof(double));
    net->B_sortie = calloc(NB_SORTIES, sizeof(double));
}

void liberer_poids(Network *net) {
    if (!net->W_entree_cache) return;
    for (int i = 0; i < NB_ENTREES; i++) free(net->W_entree_cache[i]);
    free(net->W_entree_cache);
    for (int j = 0; j < NB_CACHES; j++) free(net->W_cache_sortie[j]);
    free(net->W_cache_sortie);
    free(net->B_cache);
    free(net->B_sortie);
    net->W_entree_cache = NULL;
}

static int lire_tableau(FILE *f, double *t, int n) {
    for (int i = 0; i < n; i++)
        if (fscanf(f, "%lf", &t[i]) != 1 || !isfinite(t[i])) return 0;
    return 1;
}

static void ecrire_tableau(FILE *f, const double *t, int n) {
    for (int i = 0; i < n; i++)
        fprintf(f, "%.17g%c", t[i], (i == n - 1) ? '\n' : ' ');
}

int charger_poids(Network *net, const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) return 0;

    char entete[16];
    int version, nb_e, nb_c, nb_s;
    if (fscanf(f, "%15s %d %d %d %d", entete, &version, &nb_e, &nb_c, &nb_s) != 5
        || strcmp(entete, ENTETE_POIDS) != 0 || version != VERSION_POIDS
        || nb_e != NB_ENTREES || nb_c != NB_CACHES || nb_s != NB_SORTIES) {
        fprintf(stderr, "%s : fichier de poids invalide ou d'une autre version.\n", path);
        fclose(f);
        return 0;
    }

    int ok = 1;
    for (int i = 0; i < NB_ENTREES && ok; i++) ok = lire_tableau(f, net->W_entree_cache[i], NB_CACHES);
    ok = ok && lire_tableau(f, net->B_cache, NB_CACHES);
    for (int j = 0; j < NB_CACHES && ok; j++) ok = lire_tableau(f, net->W_cache_sortie[j], NB_SORTIES);
    ok = ok && lire_tableau(f, net->B_sortie, NB_SORTIES);
    fclose(f);

    if (!ok) fprintf(stderr, "%s : fichier de poids incomplet ou corrompu.\n", path);
    return ok;
}

int sauvegarder_poids(Network *net, const char *path) {
    FILE *f = fopen(path, "w");
    if (!f) return 0;
    fprintf(f, "%s %d\n%d %d %d\n", ENTETE_POIDS, VERSION_POIDS, NB_ENTREES, NB_CACHES, NB_SORTIES);
    for (int i = 0; i < NB_ENTREES; i++) ecrire_tableau(f, net->W_entree_cache[i], NB_CACHES);
    ecrire_tableau(f, net->B_cache, NB_CACHES);
    for (int j = 0; j < NB_CACHES; j++) ecrire_tableau(f, net->W_cache_sortie[j], NB_SORTIES);
    ecrire_tableau(f, net->B_sortie, NB_SORTIES);
    return fclose(f) == 0;
}

// lecture little-endian octet par octet

static unsigned int lire_u16(const unsigned char *p) {
    return p[0] | (p[1] << 8);
}

static unsigned int lire_u32(const unsigned char *p) {
    return p[0] | (p[1] << 8) | (p[2] << 16) | ((unsigned int)p[3] << 24);
}

static double canal(unsigned int pixel, unsigned int masque) {
    if (masque == 0) return 0.0;
    int decalage = 0;
    while (!((masque >> decalage) & 1)) decalage++;
    return (double)((pixel & masque) >> decalage) / (double)(masque >> decalage);
}

// encre : 0 = blanc, 1 = noir
static double *lire_bmp(const char *path, int *w_out, int *h_out) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long taille = ftell(f);
    rewind(f);
    if (taille < 54) { fclose(f); return NULL; }

    unsigned char *buf = malloc(taille);
    if (!buf || fread(buf, 1, taille, f) != (size_t)taille) { free(buf); fclose(f); return NULL; }
    fclose(f);

    unsigned int offset = lire_u32(buf + 10);
    unsigned int taille_entete = lire_u32(buf + 14);
    int w = (int)lire_u32(buf + 18);
    int h = (int)lire_u32(buf + 22); // h < 0 : image de haut en bas
    unsigned int bpp = lire_u16(buf + 28);
    unsigned int compression = lire_u32(buf + 30);
    int haut_en_bas = h < 0;
    if (h < 0) h = -h;

    size_t ligne = ((size_t)w * bpp + 31) / 32 * 4;
    int valide = buf[0] == 'B' && buf[1] == 'M' && taille_entete >= 40
        && w > 0 && h > 0 && w <= TAILLE_MAX_BMP && h <= TAILLE_MAX_BMP
        && (bpp == 8 || bpp == 24 || bpp == 32)
        && (compression == 0 || (compression == 3 && bpp == 32))
        && offset <= (unsigned long)taille && ligne * h <= (size_t)(taille - offset);

    // 32 bits de SDL_SaveBMP : masques des couleurs
    unsigned int m_r = 0x00FF0000, m_g = 0x0000FF00, m_b = 0x000000FF;
    if (valide && compression == 3) {
        valide = taille >= 66;
        if (valide) { m_r = lire_u32(buf + 54); m_g = lire_u32(buf + 58); m_b = lire_u32(buf + 62); }
    }

    // Palette pour le 8 bits
    const unsigned char *palette = buf + 14 + taille_entete;
    unsigned int nb_couleurs = 0;
    if (valide && bpp == 8) {
        nb_couleurs = lire_u32(buf + 46);
        if (nb_couleurs == 0 || nb_couleurs > 256) nb_couleurs = 256;
        valide = 14 + taille_entete + 4 * nb_couleurs <= (unsigned long)taille;
    }

    double *encre = valide ? malloc((size_t)w * h * sizeof(double)) : NULL;
    if (!encre) { free(buf); return NULL; }

    for (int y = 0; y < h; y++) {
        const unsigned char *p = buf + offset + (size_t)(haut_en_bas ? y : h - 1 - y) * ligne;
        for (int x = 0; x < w; x++) {
            double r = 1.0, g = 1.0, b = 1.0;
            if (bpp == 8) {
                unsigned int idx = p[x];
                if (idx < nb_couleurs) {
                    b = palette[4 * idx] / 255.0;
                    g = palette[4 * idx + 1] / 255.0;
                    r = palette[4 * idx + 2] / 255.0;
                }
            } else if (bpp == 24) {
                b = p[3 * x] / 255.0;
                g = p[3 * x + 1] / 255.0;
                r = p[3 * x + 2] / 255.0;
            } else {
                unsigned int pixel = lire_u32(p + 4 * x);
                r = canal(pixel, m_r);
                g = canal(pixel, m_g);
                b = canal(pixel, m_b);
            }
            encre[y * w + x] = 1.0 - (r + g + b) / 3.0;
        }
    }
    free(buf);
    *w_out = w;
    *h_out = h;
    return encre;
}

void preparer_entree(const double *encre, int w, int h, double *entree) {
    for (int i = 0; i < NB_ENTREES; i++) entree[i] = 0.0;

    // boite autour de la lettre
    int x0 = w, y0 = h, x1 = -1, y1 = -1;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
            if (encre[y * w + x] > 0.5) {
                if (x < x0) x0 = x;
                if (x > x1) x1 = x;
                if (y < y0) y0 = y;
                if (y > y1) y1 = y;
            }
    if (x1 < 0) return; // image vide

    // redimensionnement dans 20x20 centre
    int bw = x1 - x0 + 1, bh = y1 - y0 + 1;
    double ratio = (double)TAILLE_LETTRE / (bw > bh ? bw : bh);
    int new_w = (int)(bw * ratio + 0.5), new_h = (int)(bh * ratio + 0.5);
    if (new_w < 1) new_w = 1;
    if (new_h < 1) new_h = 1;
    int off_x = (TAILLE_IMAGE - new_w) / 2;
    int off_y = (TAILLE_IMAGE - new_h) / 2;

    for (int y = 0; y < new_h; y++) {
        int sy0 = y0 + y * bh / new_h, sy1 = y0 + (y + 1) * bh / new_h;
        if (sy1 <= sy0) sy1 = sy0 + 1;
        for (int x = 0; x < new_w; x++) {
            int sx0 = x0 + x * bw / new_w, sx1 = x0 + (x + 1) * bw / new_w;
            if (sx1 <= sx0) sx1 = sx0 + 1;
            double somme = 0.0;
            for (int sy = sy0; sy < sy1; sy++)
                for (int sx = sx0; sx < sx1; sx++)
                    somme += encre[sy * w + sx];
            entree[(y + off_y) * TAILLE_IMAGE + (x + off_x)] = somme / ((sy1 - sy0) * (sx1 - sx0));
        }
    }
}

int load_bmp_to_input(const char *path, double *entree) {
    int w, h;
    double *encre = lire_bmp(path, &w, &h);
    if (!encre) return 0;
    preparer_entree(encre, w, h, entree);
    free(encre);
    return 1;
}

void model(Network *net, double *entree, double *cache, double *sortie) {
    for (int j = 0; j < NB_CACHES; j++) {
        double s = 0.0;
        for (int i = 0; i < NB_ENTREES; i++) s += entree[i] * net->W_entree_cache[i][j];
        cache[j] = sigmoide(s + net->B_cache[j]);
    }

    // softmax
    double max = -INFINITY;
    for (int k = 0; k < NB_SORTIES; k++) {
        double s = 0.0;
        for (int j = 0; j < NB_CACHES; j++) s += cache[j] * net->W_cache_sortie[j][k];
        sortie[k] = s + net->B_sortie[k];
        if (sortie[k] > max) max = sortie[k];
    }
    double somme = 0.0;
    for (int k = 0; k < NB_SORTIES; k++) {
        sortie[k] = exp(sortie[k] - max);
        somme += sortie[k];
    }
    for (int k = 0; k < NB_SORTIES; k++) sortie[k] /= somme;
}

int argmax(double *arr, int n) {
    int idx = 0;
    for (int i = 1; i < n; i++) if (arr[i] > arr[idx]) idx = i;
    return idx;
}

char give_letter(Network *net, char *path) {
    double entree[NB_ENTREES];
    if (!load_bmp_to_input(path, entree)) return '?';
    double cache[NB_CACHES];
    double sortie[NB_SORTIES];
    model(net, entree, cache, sortie);
    return (char)('A' + argmax(sortie, NB_SORTIES));
}
