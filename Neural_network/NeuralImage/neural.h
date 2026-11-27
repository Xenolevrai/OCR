#ifndef NEURAL_H
#define NEURAL_H

#define NB_ENTREES 784
#define NB_CACHES 128
#define NB_SORTIES 26

#define TAILLE_IMAGE 28
#define TAILLE_LETTRE 20

typedef struct {
    double **W_entree_cache;
    double *B_cache;
    double **W_cache_sortie;
    double *B_sortie;
} Network;

void allouer_poids(Network *net);
void liberer_poids(Network *net);
int charger_poids(Network *net, const char *path);
int sauvegarder_poids(Network *net, const char *path);

int load_bmp_to_input(const char *path, double *entree);
void preparer_entree(const double *encre, int w, int h, double *entree);

double sigmoide(double x);
void model(Network *net, double *entree, double *cache, double *sortie);
int argmax(double *arr, int n);

char give_letter(Network *net, char *path);

#endif
