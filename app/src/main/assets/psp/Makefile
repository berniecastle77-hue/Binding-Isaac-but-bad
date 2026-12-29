TARGET = cripta_de_lagrimas
OBJS = main.o

INCDIR =
CFLAGS = -O2 -G0 -Wall -std=c99
CXXFLAGS = $(CFLAGS) -fno-exceptions -fno-rtti
ASFLAGS = $(CFLAGS)

LIBDIR =
LDFLAGS =
LIBS = -lpspdisplay -lpspctrl -lpspge -lpspaudio -lpspuser -lm

EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = Cripta de Lagrimas
PSP_EBOOT_ICON = ICON0.PNG
PSP_EBOOT_PIC1 = PIC1.PNG

PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
