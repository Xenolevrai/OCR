CC = gcc
CFLAGS = -Wall -Wextra -O2 -std=c11 -D_DEFAULT_SOURCE
LDFLAGS = -lm

POIDS = ../../image_weight.txt
EPOCHS = 60

# Polices pour generer des lettres : Arial du projet, polices du systeme et celles mises dans polices/
POLICES = $(filter-out %Italic.ttf %Oblique.ttf %BoldItalic.ttf %BoldOblique.ttf, \
          ../../Arial.ttf $(wildcard /usr/share/fonts/truetype/*/*.ttf) $(wildcard polices/*.ttf polices/*.TTF))

all: neuron_train neuron_test generate_letters

neuron_train: neuron_train.o neuron_predict.o
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

neuron_test: neuron_test.o neuron_predict.o
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

generate_letters: generate_letters.c
	$(CC) $(CFLAGS) $(shell sdl2-config --cflags) -o $@ $< $(shell sdl2-config --libs) -lSDL2_ttf -lm

%.o: %.c neural.h
	$(CC) $(CFLAGS) -c $< -o $@

# Lettres generees a partir des polices
letter_polices: generate_letters
	rm -rf letter_polices
	./generate_letters letter_polices $(POLICES)

# Entraine le reseau sur les vraies lettres (letter/) et les lettres generees
train: neuron_train letter_polices
	./neuron_train $(POIDS) $(EPOCHS) letter letter_polices

test: neuron_test
	./neuron_test letter $(POIDS)

clean:
	rm -f *.o neuron_train neuron_test generate_letters
	rm -rf letter_polices

.PHONY: all train test clean letter_polices
