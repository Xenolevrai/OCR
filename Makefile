CC=gcc
CFLAGS=-Wall -Wextra -g -std=c11 $(shell sdl2-config --cflags)
LDFLAGS = $(shell sdl2-config --libs) -lSDL2_ttf -lSDL2_image -lm


SRC = main.c algorithmic/splitting.c interface/button.c interface/displayGrid.c interface/final_display.c algorithmic/grid_detection.c Neural_network/NeuralImage/neuron_predict.c algorithmic/algorithm.c
OBJ=${SRC:.c=.o}
EXEC = main

.PHONY: clean all train test

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

all: $(EXEC)

$(EXEC): $(OBJ)
		$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

# Reseau de neurones : entrainement (ecrit image_weight.txt) et tests
train:
	$(MAKE) -C Neural_network/NeuralImage train

test:
	$(MAKE) -C Neural_network/NeuralImage test

clean:
	rm -f *.bmp *.png
	rm -f algorithmic/words/*.bmp
	rm -f algorithmic/grid/*.bmp
	rm -f algorithmic/*.txt
	rm -f $(OBJ) $(EXEC)
	rm -rf *.bmp *.png *letters
	$(MAKE) -C Neural_network/NeuralImage clean
