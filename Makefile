# Guc Izleyici - build (MinGW-w64 / gcc)
# Hem Windows (native mingw32-make) hem Unix/MSYS2 uzerinde calisir.
CC      := gcc
WINDRES := windres
SRC     := src/guc_izleyici.c
RC      := src/guc_izleyici.rc
RES     := build/res.o
OUT     := build/GucIzleyici.exe
CFLAGS  := -O2 -Wall -mwindows
LIBS    := -lgdi32 -lsetupapi -liphlpapi

ifeq ($(OS),Windows_NT)
    MKDIR_BUILD := if not exist build mkdir build
    CLEAN       := if exist build rmdir /s /q build
    RUN         := $(OUT)
else
    MKDIR_BUILD := mkdir -p build
    CLEAN       := rm -rf build
    RUN         := ./$(OUT)
endif

all: $(OUT)

$(OUT): $(SRC) $(RES)
	$(CC) $(SRC) $(RES) -o $(OUT) $(CFLAGS) $(LIBS)

$(RES): $(RC) src/app.ico
	$(MKDIR_BUILD)
	$(WINDRES) $(RC) -o $(RES)

run: all
	$(RUN)

clean:
	$(CLEAN)

.PHONY: all run clean
