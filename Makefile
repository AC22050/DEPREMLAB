CC = gcc
CFLAGS = -O3 -march=native -ffast-math -Wall -Wextra -std=c99 -Isrc


# Ortak çekirdek kaynak dosyaları (Tüm arka uçlar çıkarıldı)
CORE_SRCS = src/sim.c src/ui.c src/soft.c src/pal_file.c

# Ayrı arka uç (Backend) dosyaları
SDL_SRC = src/pal_sdl.c
RAYLIB_SRC = src/pal_raylib.c
PPM_SRC = src/pal_ppm.c

# Çıktı dosyası adı
TARGET = deprem-lab

# Kütüphane bayrakları
SDL_FLAGS = $(shell sdl2-config --cflags --libs) -lm
RAYLIB_FLAGS = -lraylib -lGL -lm -lpthread -ldl -lrt -lX11
PPM_FLAGS = -lm

# Varsayılan hedef: SDL2 ile derle
all: sdl

# SDL2 kullanarak derleme (Pencereli PC uygulaması)
sdl:
	$(CC) $(CFLAGS) $(CORE_SRCS) $(SDL_SRC) -o $(TARGET)_sdl $(SDL_FLAGS)

# Raylib kullanarak derleme (Alternatif pencereli PC uygulaması)
raylib:
	$(CC) $(CFLAGS) $(CORE_SRCS) $(RAYLIB_SRC) -o $(TARGET)_raylib $(RAYLIB_FLAGS)

# PPM kullanarak derleme (Başsız/Görsel çıktı modu)
ppm:
	$(CC) $(CFLAGS) $(CORE_SRCS) $(PPM_SRC) -o $(TARGET)_ppm $(PPM_FLAGS)

# Derlenen dosyaları temizleme
clean:
	rm -f $(TARGET)_sdl $(TARGET)_raylib $(TARGET)_ppm *.o

.PHONY: all sdl raylib ppm clean

