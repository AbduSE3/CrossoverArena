TARGET = CrossoverArena
OBJS = src/main_psp.o src/gfx_psp.o src/game.o src/model.o src/mixer.o src/assets.o src/roster_default.o

INCDIR = src
CFLAGS = -O2 -G0 -Wall -Wno-misleading-indentation -std=gnu99
CXXFLAGS = $(CFLAGS) -fno-exceptions -fno-rtti
ASFLAGS = $(CFLAGS)

LIBDIR =
LDFLAGS =
LIBS = -lpspgu -lpspaudiolib -lpspaudio -lpsppower -lm

EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = Anime Crossover Arena (Prototype)
PSP_EBOOT_ICON = ICON0.PNG
PSP_EBOOT_PIC1 = PIC1.PNG

PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak

# Copies the finished game folder (EBOOT.PBP + voice files) to ./release/CrossoverArena
release: EBOOT.PBP
	mkdir -p release/CrossoverArena/voice release/CrossoverArena/fighters
	cp EBOOT.PBP roster.txt MODELS.txt release/CrossoverArena/
	cp voice/*.wav release/CrossoverArena/voice/
	cp -r fighters/_example release/CrossoverArena/fighters/
