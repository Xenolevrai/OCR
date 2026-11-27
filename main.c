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
int cell_size = 40;
char grid[MAX_ROWS][MAX_COLS];
int rows = 0, cols = 0;
int offset_x = 0;
int offset_y = 0;
int needs_saving=0;

SDL_Surface *wordGrid = NULL;
int rotateAngle = 0;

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
        if (wordGrid) SDL_FreeSurface(wordGrid);

        SDL_Surface *tmp = IMG_Load(droppedFile);
        if (tmp) {
            wordGrid = process_image(tmp);
            SDL_FreeSurface(tmp);
            // Reset des variables
            count = 0;
            rows = 0; 
        }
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
      if (isInsideRect(rotation, mouseX, mouseY) && wordGrid != NULL) {
        rotateAngle = (rotateAngle + 90) % 360;
      }

      // Upload Fichier
      if (isInsideRect(downloads, mouseX, mouseY)) {
        char *selectedImage = openImageBrowser(font);
        if (selectedImage) {
            if (wordGrid) SDL_FreeSurface(wordGrid);
            SDL_Surface *tmp = IMG_Load(selectedImage);
            if (tmp) {
                wordGrid = process_image(tmp);
                SDL_FreeSurface(tmp);
                count = 0; // Reset
                rows = 0;
            }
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

            // 4. Nettoyage listes
            free_word_list(&list_pos_letters);
            free_word_list(&grid_pos_letters);

            // 5. Algorithme de recherche de mots
            char *result = solver("algorithmic/grid.txt", "algorithmic/list.txt");

            if (result) {
                printf("Resultat Solver : %s\n", result);
                
                // --- AJOUT : SAUVEGARDE DU FICHIER RESULT.TXT ---
                FILE *fres = fopen("algorithmic/result.txt", "w");
                if (fres) {
                    fprintf(fres, "%s", result);
                    fclose(fres);
                }
                
                // On met à jour la grille et les mots
                load_grid(renderer, "algorithmic/grid.txt", grid, &rows, &cols, cell_size);

                if (cols > 0) 
                {
                    cell_size = wordGrid->w / cols;
                }

                int cell_w = wordGrid->w / cols;
                int cell_h = wordGrid->h / rows;
                cell_size = (cell_w < cell_h) ? cell_w : cell_h;

                offset_x = dragDrop->rect.x + (dragDrop->rect.w - cell_size * cols) / 2;
                offset_y = dragDrop->rect.y + (dragDrop->rect.h - cell_size * rows) / 2;

                // --- AJOUT : CALCUL AUTOMATIQUE DE LA TAILLE DES CASES ---
                load_words("algorithmic/result.txt", words, &count);
		SDL_RenderSetClipRect(renderer, &dragDrop->rect);
                if (count > 0 && rows > 0) 
                { display_found_words(renderer, words, count, cell_size, rows, cols,grid, dragDrop); }
                SDL_RenderSetClipRect(renderer, NULL);
                SDL_RenderPresent(renderer);
                free(result);
                needs_saving=1;
            }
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
        rotateImage(renderer, wordGrid, &dragDrop, rotateAngle);
        if (count > 0 && rows > 0) {
            display_found_words(renderer, words, count, cell_size, rows, cols, grid, &dragDrop);
        }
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

    if(needs_saving)
    {
        WordList gris_pos_letters= detect_grid_structure(wordGrid);
        save_result(renderer,gris_pos_letters);
        if (rename("results/output.bmp", "results/solved_grid.bmp") == 0)
            printf("Result file saved in results/solved_grid.bmp\n");
        needs_saving=0;
        free_word_list(&gris_pos_letters);
    }


    SDL_RenderPresent(renderer);

  }

  terminate(window, renderer, texture, font);
  return EXIT_SUCCESS;
}
