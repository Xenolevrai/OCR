#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <dirent.h>
#include "neural.h"

#define TAUX_APPRENTISSAGE 0.05
#define EPOCHS 60
#define DECALAGE_MAX 2
#define UNE_SUR_VALIDATION 5

void init_poids(Network *net) {
    double range_in = sqrt(6.0 / (NB_ENTREES + NB_CACHES));
    double range_out = sqrt(6.0 / (NB_CACHES + NB_SORTIES));

    for (int i = 0; i < NB_ENTREES; i++)
        for (int j = 0; j < NB_CACHES; j++)
            net->W_entree_cache[i][j] = ((double)rand() / RAND_MAX) * 2 * range_in - range_in;

    for (int j = 0; j < NB_CACHES; j++) {
        net->B_cache[j] = 0;
        for (int k = 0; k < NB_SORTIES; k++)
            net->W_cache_sortie[j][k] = ((double)rand() / RAND_MAX) * 2 * range_out - range_out;
    }

    for (int k = 0; k < NB_SORTIES; k++)
        net->B_sortie[k] = 0;
}

void copier_poids(Network *dst, Network *src) {
    for (int i = 0; i < NB_ENTREES; i++)
        memcpy(dst->W_entree_cache[i], src->W_entree_cache[i], NB_CACHES * sizeof(double));
    memcpy(dst->B_cache, src->B_cache, NB_CACHES * sizeof(double));
    for (int j = 0; j < NB_CACHES; j++)
        memcpy(dst->W_cache_sortie[j], src->W_cache_sortie[j], NB_SORTIES * sizeof(double));
    memcpy(dst->B_sortie, src->B_sortie, NB_SORTIES * sizeof(double));
}

double gradients(Network *net, double *entree, double *cible, double taux) {
    double cache[NB_CACHES];
    double sortie[NB_SORTIES];

    model(net, entree, cache, sortie);

    double perte = 0.0;
    double delta_out[NB_SORTIES];
    for (int k = 0; k < NB_SORTIES; k++) {
        delta_out[k] = cible[k] - sortie[k];
        if (cible[k] > 0) perte -= log(sortie[k] + 1e-12);
    }

    double delta_cache[NB_CACHES];
    for (int j = 0; j < NB_CACHES; j++) {
        double s = 0.0;
        for (int k = 0; k < NB_SORTIES; k++)
            s += delta_out[k] * net->W_cache_sortie[j][k];
        delta_cache[j] = s * cache[j] * (1.0 - cache[j]);
    }

    for (int j = 0; j < NB_CACHES; j++)
        for (int k = 0; k < NB_SORTIES; k++)
            net->W_cache_sortie[j][k] += taux * delta_out[k] * cache[j];

    for (int k = 0; k < NB_SORTIES; k++)
        net->B_sortie[k] += taux * delta_out[k];

    for (int i = 0; i < NB_ENTREES; i++) {
        if (entree[i] == 0.0) continue; // pixel vide
        for (int j = 0; j < NB_CACHES; j++)
            net->W_entree_cache[i][j] += taux * delta_cache[j] * entree[i];
    }

    for (int j = 0; j < NB_CACHES; j++)
        net->B_cache[j] += taux * delta_cache[j];

    return perte;
}

#define MAX_DOSSIERS 8

typedef struct {
    char path[512];
    int letter_index;
    int dossier;
    float entree[NB_ENTREES]; // en float pour tenir en memoire avec beaucoup d'images
} TrainingSample;

typedef struct {
    TrainingSample *data;
    int nb;
    int capacite;
} Dataset;

void ajouter(Dataset *d, TrainingSample *s) {
    if (d->nb >= d->capacite) {
        d->capacite = d->capacite ? d->capacite * 2 : 1024;
        d->data = realloc(d->data, d->capacite * sizeof(TrainingSample));
    }
    d->data[d->nb++] = *s;
}

// Charge dossier/A/*.bmp ... dossier/Z/*.bmp, 1 image sur 5 de chaque lettre va dans val
int load_dataset_folder(const char *base_folder, int num, Dataset *train, Dataset *val) {
    char path_lettre[256];
    double entree[NB_ENTREES];
    struct dirent *entry;
    int total = 0;

    for (char c = 'A'; c <= 'Z'; c++) {
        snprintf(path_lettre, sizeof(path_lettre), "%s/%c", base_folder, c);
        DIR *dir = opendir(path_lettre);
        if (!dir) {
            printf("Attention : pas de dossier %s\n", path_lettre);
            continue;
        }

        int n_lettre = 0;
        while ((entry = readdir(dir)) != NULL) {
            if (entry->d_name[0] == '.') continue;
            TrainingSample s;
            snprintf(s.path, sizeof(s.path), "%s/%s", path_lettre, entry->d_name);
            s.letter_index = c - 'A';
            s.dossier = num;
            if (!load_bmp_to_input(s.path, entree)) {
                printf("Image ignoree (illisible) : %s\n", s.path);
                continue;
            }
            for (int i = 0; i < NB_ENTREES; i++) s.entree[i] = entree[i];

            if (n_lettre % UNE_SUR_VALIDATION == UNE_SUR_VALIDATION - 1) ajouter(val, &s);
            else ajouter(train, &s);
            n_lettre++;
            total++;
        }
        closedir(dir);
    }
    return total;
}

void shuffle_data(TrainingSample **array, int n) {
    for (int i = n - 1; i > 0; i--) {
        int j = rand() % (i + 1);
        TrainingSample *temp = array[i];
        array[i] = array[j];
        array[j] = temp;
    }
}

void decaler(const float *src, double *dst, int dx, int dy) {
    for (int y = 0; y < TAILLE_IMAGE; y++)
        for (int x = 0; x < TAILLE_IMAGE; x++) {
            int sx = x - dx, sy = y - dy;
            dst[y * TAILLE_IMAGE + x] = (sx >= 0 && sx < TAILLE_IMAGE && sy >= 0 && sy < TAILLE_IMAGE)
                ? src[sy * TAILLE_IMAGE + sx] : 0.0;
        }
}

// trait plus epais : chaque pixel prend le max de lui-meme, son voisin de droite et celui du dessous
void epaissir(double *img) {
    for (int y = TAILLE_IMAGE - 1; y >= 0; y--)
        for (int x = TAILLE_IMAGE - 1; x >= 0; x--) {
            double v = img[y * TAILLE_IMAGE + x];
            if (x > 0 && img[y * TAILLE_IMAGE + x - 1] > v) v = img[y * TAILLE_IMAGE + x - 1];
            if (y > 0 && img[(y - 1) * TAILLE_IMAGE + x] > v) v = img[(y - 1) * TAILLE_IMAGE + x];
            img[y * TAILLE_IMAGE + x] = v;
        }
}

// precision (en %) sur les images du dossier num, ou de tous les dossiers si num < 0
double precision(Network *net, Dataset *d, int num, int afficher_erreurs) {
    double entree[NB_ENTREES], cache[NB_CACHES], sortie[NB_SORTIES];
    int bons = 0, n = 0;
    for (int i = 0; i < d->nb; i++) {
        if (num >= 0 && d->data[i].dossier != num) continue;
        decaler(d->data[i].entree, entree, 0, 0);
        model(net, entree, cache, sortie);
        int p = argmax(sortie, NB_SORTIES);
        n++;
        if (p == d->data[i].letter_index) bons++;
        else if (afficher_erreurs)
            printf("  %s -> reconnu '%c' (%.0f%%)\n", d->data[i].path, 'A' + p, 100 * sortie[p]);
    }
    return n ? 100.0 * bons / n : 100.0;
}

int main(int argc, char **argv) {
    const char *poids_path = argc > 1 ? argv[1] : "../../image_weight.txt";
    int epochs = argc > 2 ? atoi(argv[2]) : EPOCHS;
    int nb_dossiers = argc > 3 ? argc - 3 : 1;
    const char *defaut[] = {"letter"};
    const char **dossiers = argc > 3 ? (const char **)argv + 3 : defaut;
    if (epochs <= 0 || nb_dossiers > MAX_DOSSIERS) {
        fprintf(stderr, "Usage : %s [fichier_poids] [epochs] [dossier1 dossier2 ...]\n", argv[0]);
        return 1;
    }

    Dataset train = {NULL, 0, 0}, val = {NULL, 0, 0};
    for (int d = 0; d < nb_dossiers; d++)
        printf("%s : %d images\n", dossiers[d], load_dataset_folder(dossiers[d], d, &train, &val));
    printf("Total : %d apprentissage, %d validation.\n", train.nb, val.nb);
    if (train.nb == 0) {
        free(train.data);
        free(val.data);
        return 1;
    }

    srand(time(NULL));
    Network net, meilleur;
    allouer_poids(&net);
    allouer_poids(&meilleur);
    init_poids(&net);
    copier_poids(&meilleur, &net);

    TrainingSample **ordre = malloc(train.nb * sizeof(TrainingSample*));
    for (int i = 0; i < train.nb; i++) ordre[i] = &train.data[i];

    double entree[NB_ENTREES];
    double cible[NB_SORTIES];
    double meilleure_precision = -1.0;

    for (int e = 0; e < epochs; e++) {
        double taux = TAUX_APPRENTISSAGE / (1.0 + 4.0 * e / epochs);
        double perte = 0.0;
        shuffle_data(ordre, train.nb);
        for (int i = 0; i < train.nb; i++) {
            decaler(ordre[i]->entree, entree, rand() % (2 * DECALAGE_MAX + 1) - DECALAGE_MAX,
                    rand() % (2 * DECALAGE_MAX + 1) - DECALAGE_MAX);
            if (rand() % 3 == 0) epaissir(entree);
            memset(cible, 0, sizeof(cible));
            cible[ordre[i]->letter_index] = 1.0;
            perte += gradients(&net, entree, cible, taux);
        }

        // on garde le meilleur reseau : moyenne des precisions de validation de chaque dossier
        double p_val = 0.0;
        for (int d = 0; d < nb_dossiers; d++) p_val += precision(&net, val.nb ? &val : &train, d, 0);
        p_val /= nb_dossiers;
        if (p_val > meilleure_precision) {
            meilleure_precision = p_val;
            copier_poids(&meilleur, &net);
        }
        printf("Epoch %3d / %d  perte %.4f  validation %.2f%%\n", e + 1, epochs, perte / train.nb, p_val);
    }

    printf("\nMeilleur reseau :\n");
    for (int d = 0; d < nb_dossiers; d++)
        printf("  %s : apprentissage %.1f%%, validation %.1f%%\n", dossiers[d],
               precision(&meilleur, &train, d, 0), precision(&meilleur, &val, d, 0));
    printf("Erreurs en validation :\n");
    precision(&meilleur, &val, -1, 1);

    int ok = sauvegarder_poids(&meilleur, poids_path);
    printf(ok ? "Poids sauvegardes dans %s\n" : "ERREUR : impossible d'ecrire %s\n", poids_path);

    free(ordre);
    free(train.data);
    free(val.data);
    liberer_poids(&net);
    liberer_poids(&meilleur);
    return ok ? 0 : 1;
}
