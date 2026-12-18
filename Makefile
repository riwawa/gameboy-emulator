CC      = clang
CFLAGS  = -Wall -Iinclude -Iplatform/sdl -DGB_LOG_STDERR $(shell sdl2-config --cflags)
LDFLAGS = $(shell sdl2-config --libs)
SRC     = $(wildcard src/*.c platform/sdl/*.c)

build/gameboy: $(SRC) $(wildcard include/*.h platform/sdl/*.h)
	@mkdir -p build
	$(CC) $(CFLAGS) $(SRC) $(LDFLAGS) -o $@

run: build/gameboy
	./build/gameboy "$(ROM)"

clean:
	rm -rf build