CC      = cl65
CFLAGS  = -C nes.cfg -t nes -O -Cl -I .
OUT     = build/EverBlocksDuo.nes
CHR     = assets/tiles.chr

SRC = src/main.c crt0.s
OBJ = src/main.o crt0.o

all: $(OUT)

$(CHR) src/splash_logo_map.h: tools/convert_apotris_chr.py assets/gallia_belgica_systems.png
	python3 tools/convert_apotris_chr.py

src/main.o: src/main.c src/apotris_port.h src/sfx.h src/bot.h src/splash_logo_map.h neslib.h
	$(CC) -c $(CFLAGS) src/main.c -o $@

crt0.o: crt0.s $(CHR) neslib.sinc display.sinc famitone2.sinc
	$(CC) -c $(CFLAGS) crt0.s -o $@

$(OUT): $(OBJ) nes.cfg
	mkdir -p build
	$(CC) -o $(OUT) $(CFLAGS) $(OBJ)

clean:
	rm -f $(OBJ) $(OUT) build/*.map

.PHONY: all clean
