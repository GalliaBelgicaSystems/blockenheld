CC      = cl65
CFLAGS  = -C nes.cfg -t nes -Oisr -I .
OUT     = build/EverBlocksDuo.nes

SRC = src/main.c crt0.s
OBJ = src/main.o crt0.o

all: $(OUT)

%.o: %.c neslib.h
	$(CC) -c $(CFLAGS) $< -o $@

%.o: %.s *.sinc
	$(CC) -c $(CFLAGS) $< -o $@

$(OUT): $(OBJ) nes.cfg
	mkdir -p build
	$(CC) -o $(OUT) $(CFLAGS) $(OBJ)

clean:
	rm -f $(OBJ) $(OUT)
	rm -rf build
.PHONY: all clean
