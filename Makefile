CC      = cl65
CFLAGS  = -C nes.cfg -t nes -O -Cl -I .
B0FLAGS = $(CFLAGS) --code-name BANK0 --rodata-name RODATA0
B1FLAGS = $(CFLAGS) --code-name BANK1 --rodata-name RODATA1
B2FLAGS = $(CFLAGS) --code-name BANK2 --rodata-name RODATA2
OUT     = build/Blockenheld.nes
CHR     = assets/tiles.chr

OBJ = src/main.o src/screens.o src/sfx.o src/bot.o src/mode4p.o src/engine.o crt0.o

all: $(OUT)

$(CHR) src/splash_logo_map.h: tools/convert_apotris_chr.py assets/gallia_belgica_systems.png
	python3 tools/convert_apotris_chr.py

src/main.o: src/main.c src/game.h src/apotris_port.h neslib.h
	$(CC) -c $(CFLAGS) src/main.c -o $@

src/screens.o: src/screens.c src/game.h src/splash_logo_map.h neslib.h
	$(CC) -c $(B0FLAGS) src/screens.c -o $@

src/sfx.o: src/sfx.c src/sfx.h
	$(CC) -c $(B0FLAGS) src/sfx.c -o $@

src/bot.o: src/bot.c src/game.h neslib.h
	$(CC) -c $(B1FLAGS) src/bot.c -o $@

src/mode4p.o: src/mode4p.c src/game.h neslib.h
	$(CC) -c $(B1FLAGS) src/mode4p.c -o $@

src/engine.o: src/engine.c src/game.h neslib.h
	$(CC) -c $(B2FLAGS) src/engine.c -o $@

crt0.o: crt0.s $(CHR) neslib.sinc display.sinc famitone2.sinc
	$(CC) -c $(CFLAGS) crt0.s -o $@

$(OUT): $(OBJ) nes.cfg
	mkdir -p build
	$(CC) -o $(OUT) $(CFLAGS) $(OBJ)

clean:
	rm -f $(OBJ) $(OUT) build/*.map

.PHONY: all clean
