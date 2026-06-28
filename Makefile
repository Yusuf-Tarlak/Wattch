# Guc Izleyici - build (MinGW-w64 / gcc)
CC      := gcc
WINDRES := windres
SRC     := src/guc_izleyici.c
RC      := src/guc_izleyici.rc
RES     := build/res.o
OUT     := build/GucIzleyici.exe
CFLAGS  := -O2 -Wall -mwindows
LIBS    := -lgdi32 -lsetupapi

all: $(OUT)

$(OUT): $(SRC) $(RES) | build
	$(CC) $(SRC) $(RES) -o $(OUT) $(CFLAGS) $(LIBS)

$(RES): $(RC) src/app.ico | build
	$(WINDRES) $(RC) -o $(RES)

build:
	@mkdir -p build

run: all
	./$(OUT)

clean:
	@rm -rf build

.PHONY: all run clean
