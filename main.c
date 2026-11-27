#include "algorithmic/algorithm.h"
#include "algorithmic/grid_detection.h"
#include "algorithmic/splitting.h"
#include "interface/button.h"
#include "interface/displayGrid.h"
#include "interface/final_display.h"
#include "Neural_network/NeuralImage/neural.h" // INDISPENSABLE
#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <SDL2/SDL_image.h>
#include <err.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h> // Pour mkdir

// --- VARIABLES GLOBALES ---
FoundWords words[MAX_WORDS];
int count = 0;

SDL_Surface *wordGrid = NULL;
SDL_Surface *solvedGrid = NULL; // image avec les mots surlignés, après résolution

// Variable globale pour le réseau de neurones
Network global_net;

// --- INITIALISATION ---
void initialize(SDL_Window **window, SDL_Renderer **renderer, SDL_Texture **texture) {
  if (SDL_Init(SDL_INIT_VIDEO) != 0) errx(EXIT_FAILURE, "error initialization");

  *window = SDL_CreateWindow("Word Search Solver", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                             800, 600, SDL_WINDOW_RESIZABLE);
  if (*window == NULL) errx(EXIT_FAILURE, "error window creation");

  *renderer = SDL_CreateRenderer(*window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
  if (*renderer == NULL) errx(EXIT_FAILURE, "error renderer");

  *texture = SDL_CreateTexture(*renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_TARGET, 800, 600);
  if (*texture == NULL) errx(EXIT_FAILURE, "error texture");
}

void terminate(SDL_Window *window, SDL_Renderer *renderer, SDL_Texture *texture, TTF_Font *font) {
  if (font) TTF_CloseFont(font);
  TTF_Quit();

  liberer_poids(&global_net);

  if (wordGrid) SDL_FreeSurface(wordGrid);
  if (solvedGrid) SDL_FreeSurface(solvedGrid);
  SDL_DestroyWindow(window);
  SDL_DestroyRenderer(renderer);
  SDL_DestroyTexture(texture);
  SDL_Quit();
}

// --- FONCTION DE GENERATION DE TEXTE ---
void generate_text_from_images(WordList list, int is_grid, const char *output_file) {
    FILE *f = fopen(output_file, "w");
    if (!f) return;

    const char *folder = is_grid ? "grid_letters" : "list_letters";
    char img_path[256];

    for (int i = 0; i < list.word_count; i++) {
        for (int j = 0; j < list.words[i].letter_count; j++) {
            snprintf(img_path, sizeof(img_path), "%s/letter_%d_%d.bmp", folder, i, j);
            char c = give_letter(&global_net, img_path);
            fputc(c, f);
        }
        fputc('\n', f);
    }
    fclose(f);
}

// --- CHARGEMENT D'UNE NOUVELLE IMAGE ---
void open_image(const char *path) {
    SDL_Surface *tmp = IMG_Load(path);
    if (!tmp) {
        printf("Impossible d'ouvrir l'image %s : %s\n", path, IMG_GetError());
        return;
    }
    if (wordGrid) SDL_FreeSurface(wordGrid);
    if (solvedGrid) SDL_FreeSurface(solvedGrid);
    wordGrid = process_image(tmp);
    solvedGrid = NULL;
    count = 0;
    SDL_FreeSurface(tmp);
}

// --- GESTION DES EVENEMENTS ---
int event_handler(SDL_Window *window, SDL_Renderer *renderer,
                  SDL_Texture **texture, Button *dragDrop, Button *rotation,
                  Button *downloads, Button *resolution, TTF_Font *font) {
  SDL_Event event;
  int mouseX, mouseY;
  while (SDL_PollEvent(&event)) {
    switch (event.type) {
    case SDL_QUIT:
      return 0;

    case SDL_DROPFILE:
      SDL_GetMouseState(&mouseX, &mouseY);
      if (isInsideRect(dragDrop, mouseX, mouseY) || wordGrid == NULL) {
        char *droppedFile = event.drop.file;
        open_image(droppedFile);
        SDL_free(droppedFile);
      }
      return 1;

    case SDL_WINDOWEVENT:
      if (event.window.event == SDL_WINDOWEVENT_RESIZED) {
        int windowWidth, windowHeight;
        SDL_GetWindowSize(window, &windowWidth, &windowHeight);
        float coefX = (float)windowWidth / 800;
        float coefY = (float)windowHeight / 600;

        if (*texture != NULL) { SDL_DestroyTexture(*texture); *texture = NULL; }
        *texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA8888,
                                     SDL_TEXTUREACCESS_TARGET, windowWidth, windowHeight);

        recalculateButton(renderer, *texture, dragDrop, coefX, coefY);
        recalculateButton(renderer, *texture, rotation, coefX, coefY);
        recalculateButton(renderer, *texture, downloads, coefX, coefY);
        recalculateButton(renderer, *texture, resolution, coefX, coefY);
      }
      return 1;

    case SDL_MOUSEBUTTONDOWN:
      SDL_GetMouseState(&mouseX, &mouseY);

      // Rotation
      // On tourne vraiment l'image (pas seulement l'affichage) pour que la résolution en tienne compte
      if (isInsideRect(rotation, mouseX, mouseY) && wordGrid != NULL) {
        SDL_Surface *rotated = rotate_90(wordGrid);
        if (rotated) {
            SDL_FreeSurface(wordGrid);
            wordGrid = rotated;
            if (solvedGrid) SDL_FreeSurface(solvedGrid);
            solvedGrid = NULL;
            count = 0;
        }
      }

      // Upload Fichier
      if (isInsideRect(downloads, mouseX, mouseY)) {
        char *selectedImage = openImageBrowser(font);
        if (selectedImage) {
            open_image(selectedImage);
            free(selectedImage);
        }
      }

      // Résolution
      if (isInsideRect(resolution, mouseX, mouseY) && wordGrid != NULL) {
          system("mkdir -p results");
            // 1. Détection
            WordList grid_pos_letters = detect_grid_structure(wordGrid);
            WordList list_pos_letters = detect_list_structure(wordGrid);

            // 2. Sauvegarde des lettres
            save_letters(wordGrid, grid_pos_letters, 1);
            save_letters(wordGrid, list_pos_letters, 0);

            // 3. OCR (Images -> Texte)
            generate_text_from_images(grid_pos_letters, 1, "algorithmic/grid.txt");
            generate_text_from_images(list_pos_letters, 0, "algorithmic/list.txt");

            free_word_list(&list_pos_letters);

            // 4. Algorithme de recherche de mots
            char *result = solver("algorithmic/grid.txt", "algorithmic/list.txt");

            if (result) {
                printf("Resultat Solver : %s\n", result);

                FILE *fres = fopen("algorithmic/result.txt", "w");
                if (fres) {
                    fprintf(fres, "%s", result);
                    fclose(fres);
                }
                free(result);

                // 5. Surlignage des mots trouvés sur l'image, à la position réelle des lettres
                load_words("algorithmic/result.txt", words, &count);
                printf("%d mot(s) trouve(s)\n", count);
                if (solvedGrid) SDL_FreeSurface(solvedGrid);
                solvedGrid = highlight_words(wordGrid, grid_pos_letters, words, count);

                if (solvedGrid && SDL_SaveBMP(solvedGrid, "results/solved_grid.bmp") == 0)
                    printf("Result file saved in results/solved_grid.bmp\n");
            }
            free_word_list(&grid_pos_letters);
      }
      break;

    default:
      return 1;
    }
  }
  return 1;
}

int main() {
  SDL_Window *window = NULL;
  SDL_Renderer *renderer = NULL;
  SDL_Texture *texture = NULL;
  initialize(&window, &renderer, &texture);

  if (TTF_Init() == -1) errx(EXIT_FAILURE, "Initialisation failed");
  TTF_Font *font = TTF_OpenFont("Arial.ttf", 19);
  if (!font) font = TTF_OpenFont("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", 19);

  // --- CHARGEMENT DU RESEAU DE NEURONES ---
  allouer_poids(&global_net);
  if (!charger_poids(&global_net, "image_weight.txt")) {
      errx(EXIT_FAILURE, "'image_weight.txt' introuvable ou invalide : lance 'make train'");
  }
  printf("Reseau de neurones charge.\n");

  Button dragDrop = createButton(renderer, texture, 10, 100, 400, 470, 139, 140, 139, 100);
  Button rotation = createButton(renderer, texture, 505, 300, 200, 50, 139, 140, 139, 255);
  Button downloads = createButton(renderer, texture, 505, 200, 200, 50, 139, 140, 139, 255);
  Button resolution = createButton(renderer, texture, 505, 400, 200, 50, 139, 140, 139, 255);

  int running = 1;

  struct stat st = {0};
  if (stat("algorithmic", &st) == -1) { mkdir("algorithmic", 0700); }

  while (running) {
    running = event_handler(window, renderer, &texture, &dragDrop, &rotation,
                            &downloads, &resolution, font);

    SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
    SDL_RenderClear(renderer);

    if (wordGrid != NULL) {
        displayImage(renderer, solvedGrid ? solvedGrid : wordGrid, &dragDrop);
    } else {
        drawButton(renderer, NULL, &dragDrop);
        drawTextOnButton(renderer, font, &dragDrop, "DragDrop");
    }

    drawButton(renderer, NULL, &rotation);
    drawTextOnButton(renderer, font, &rotation, "Rotate");
    drawButton(renderer, NULL, &downloads);
    drawTextOnButton(renderer, font, &downloads, "File Upload");
    drawButton(renderer, NULL, &resolution);
    drawTextOnButton(renderer, font, &resolution, "Solve the grid");

    SDL_RenderPresent(renderer);

  }

  terminate(window, renderer, texture, font);
  return EXIT_SUCCESS;
}
