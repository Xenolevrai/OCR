// Usage : ./neuron_test [dossier_lettres fichier_poids]  (les 2 arguments ajoutent une mesure de precision)
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include "neural.h"

static int echecs = 0;
#define VERIFIE(cond, msg) do { if (cond) printf("[OK]    %s\n", msg); \
                                else { printf("[ECHEC] %s\n", msg); echecs++; } } while (0)

static void put_u16(unsigned char *p, unsigned int v) { p[0] = v; p[1] = v >> 8; }
static void put_u32(unsigned char *p, unsigned int v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }

// 32 bits comme SDL_SaveBMP
static int ecrire_bmp(const char *path, const unsigned char *gris, int w, int h, int bpp, int haut_en_bas) {
    unsigned int taille_entete = bpp == 32 ? 108 : 40;
    unsigned int palette = bpp == 8 ? 256 * 4 : 0;
    unsigned int offset = 14 + taille_entete + palette;
    unsigned int ligne = (w * bpp + 31) / 32 * 4;
    unsigned int taille = offset + ligne * h;
    unsigned char *buf = calloc(taille, 1);

    buf[0] = 'B'; buf[1] = 'M';
    put_u32(buf + 2, taille);
    put_u32(buf + 10, offset);
    put_u32(buf + 14, taille_entete);
    put_u32(buf + 18, w);
    put_u32(buf + 22, haut_en_bas ? (unsigned int)-h : (unsigned int)h);
    put_u16(buf + 26, 1);
    put_u16(buf + 28, bpp);
    put_u32(buf + 30, bpp == 32 ? 3 : 0);
    if (bpp == 8) {
        put_u32(buf + 46, 256);
        for (int i = 0; i < 256; i++) buf[54 + 4 * i] = buf[55 + 4 * i] = buf[56 + 4 * i] = i;
    }
    if (bpp == 32) {
        put_u32(buf + 54, 0xFF000000); put_u32(buf + 58, 0x00FF0000);
        put_u32(buf + 62, 0x0000FF00); put_u32(buf + 66, 0x000000FF);
    }

    for (int y = 0; y < h; y++) {
        unsigned char *p = buf + offset + (haut_en_bas ? y : h - 1 - y) * ligne;
        for (int x = 0; x < w; x++) {
            unsigned char v = gris[y * w + x];
            if (bpp == 8) p[x] = v;
            else if (bpp == 24) p[3 * x] = p[3 * x + 1] = p[3 * x + 2] = v;
            else put_u32(p + 4 * x, (v << 24) | (v << 16) | (v << 8) | 0xFF);
        }
    }

    FILE *f = fopen(path, "wb");
    int ok = f && fwrite(buf, 1, taille, f) == taille;
    if (f) fclose(f);
    free(buf);
    return ok;
}

static void test_formats_bmp(void) {
    int w = 13, h = 17;
    unsigned char gris[13 * 17];
    for (int i = 0; i < w * h; i++) gris[i] = 255;
    for (int y = 2; y < 15; y++) gris[y * w + 3] = gris[y * w + 4] = 40;
    for (int x = 3; x < 11; x++) gris[14 * w + x] = 0;

    double e8[NB_ENTREES], e24[NB_ENTREES], e32[NB_ENTREES], e32b[NB_ENTREES];
    int ok = ecrire_bmp("test_8.bmp", gris, w, h, 8, 0) && ecrire_bmp("test_24.bmp", gris, w, h, 24, 0)
          && ecrire_bmp("test_32.bmp", gris, w, h, 32, 0) && ecrire_bmp("test_32b.bmp", gris, w, h, 32, 1);
    VERIFIE(ok, "ecriture des BMP de test");
    VERIFIE(load_bmp_to_input("test_8.bmp", e8) && load_bmp_to_input("test_24.bmp", e24)
            && load_bmp_to_input("test_32.bmp", e32) && load_bmp_to_input("test_32b.bmp", e32b),
            "lecture des BMP 8, 24 et 32 bits");
    VERIFIE(memcmp(e8, e24, sizeof(e8)) == 0 && memcmp(e24, e32, sizeof(e8)) == 0,
            "meme image en 8/24/32 bits -> meme entree du reseau");
    VERIFIE(memcmp(e32, e32b, sizeof(e8)) == 0, "BMP stocke de haut en bas -> meme entree");

    double encre = 0.0;
    for (int i = 0; i < NB_ENTREES; i++) encre += e24[i];
    VERIFIE(encre > 10.0, "la lettre est bien presente dans l'entree");
    VERIFIE(e24[4 * TAILLE_IMAGE + 8] > 0.5 && e24[4 * TAILLE_IMAGE + 7] == 0.0, "lettre recadree et centree");

    FILE *f = fopen("test_faux.bmp", "wb");
    fputs("ceci n'est pas un bmp", f);
    fclose(f);
    VERIFIE(!load_bmp_to_input("test_faux.bmp", e8), "fichier invalide refuse");
    VERIFIE(!load_bmp_to_input("fichier_inexistant.bmp", e8), "fichier absent refuse");

    remove("test_8.bmp"); remove("test_24.bmp"); remove("test_32.bmp"); remove("test_32b.bmp"); remove("test_faux.bmp");
}

static int poids_identiques(Network *a, Network *b) {
    for (int i = 0; i < NB_ENTREES; i++)
        if (memcmp(a->W_entree_cache[i], b->W_entree_cache[i], NB_CACHES * sizeof(double))) return 0;
    for (int j = 0; j < NB_CACHES; j++)
        if (memcmp(a->W_cache_sortie[j], b->W_cache_sortie[j], NB_SORTIES * sizeof(double))) return 0;
    return !memcmp(a->B_cache, b->B_cache, NB_CACHES * sizeof(double))
        && !memcmp(a->B_sortie, b->B_sortie, NB_SORTIES * sizeof(double));
}

static void test_poids(void) {
    Network a, b;
    allouer_poids(&a);
    allouer_poids(&b);
    srand(1);
    for (int i = 0; i < NB_ENTREES; i++)
        for (int j = 0; j < NB_CACHES; j++) a.W_entree_cache[i][j] = (rand() - RAND_MAX / 2) / 3e7;
    for (int j = 0; j < NB_CACHES; j++) {
        a.B_cache[j] = 1.0 / (j + 3);
        for (int k = 0; k < NB_SORTIES; k++) a.W_cache_sortie[j][k] = -1e-300 * k + j;
    }
    for (int k = 0; k < NB_SORTIES; k++) a.B_sortie[k] = 0.1 * k;

    VERIFIE(sauvegarder_poids(&a, "test_poids.txt"), "sauvegarde des poids");
    VERIFIE(charger_poids(&b, "test_poids.txt"), "chargement des poids");
    VERIFIE(poids_identiques(&a, &b), "poids identiques au bit pres apres sauvegarde/chargement");

    FILE *f = fopen("test_poids.txt", "r+");
    fputs("XXX", f);
    fclose(f);
    VERIFIE(!charger_poids(&b, "test_poids.txt"), "fichier de poids abime refuse");
    remove("test_poids.txt");

    double entree[NB_ENTREES] = {0}, cache[NB_CACHES], sortie[NB_SORTIES], somme = 0.0;
    entree[300] = 1.0;
    model(&a, entree, cache, sortie);
    for (int k = 0; k < NB_SORTIES; k++) somme += sortie[k];
    VERIFIE(somme > 0.999999 && somme < 1.000001, "les sorties softmax somment a 1");

    liberer_poids(&a);
    liberer_poids(&b);
}

static void mesure_precision(const char *dossier, const char *poids) {
    Network net;
    allouer_poids(&net);
    if (!charger_poids(&net, poids)) {
        printf("Impossible de charger %s : lance d'abord ./neuron_train\n", poids);
        echecs++;
        liberer_poids(&net);
        return;
    }
    int total = 0, bons = 0;
    char chemin[800];
    for (char c = 'A'; c <= 'Z'; c++) {
        char dir_lettre[512];
        snprintf(dir_lettre, sizeof(dir_lettre), "%s/%c", dossier, c);
        DIR *dir = opendir(dir_lettre);
        if (!dir) continue;
        struct dirent *e;
        while ((e = readdir(dir)) != NULL) {
            if (e->d_name[0] == '.') continue;
            snprintf(chemin, sizeof(chemin), "%s/%s", dir_lettre, e->d_name);
            total++;
            char p = give_letter(&net, chemin);
            if (p == c) bons++;
            else printf("  %s -> reconnu '%c'\n", chemin, p);
        }
        closedir(dir);
    }
    printf("Precision sur %s : %d / %d (%.1f%%)\n", dossier, bons, total, total ? 100.0 * bons / total : 0.0);
    liberer_poids(&net);
}

int main(int argc, char **argv) {
    test_formats_bmp();
    test_poids();
    if (argc > 2) mesure_precision(argv[1], argv[2]);
    printf(echecs ? "\n%d test(s) en echec\n" : "\nTous les tests passent.\n", echecs);
    return echecs != 0;
}
