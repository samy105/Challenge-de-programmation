CC=gcc
CFLAGS=-ansi -pedantic -Wall -Wextra -O2
LDFLAGS=-lm
TARGET=PierreGasly
OBJS=main.o map.o path.o pilot.o

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $(TARGET) $(OBJS) $(LDFLAGS)

main.o: main.c map.h pilot.h path.h config.h
	$(CC) $(CFLAGS) -c main.c

map.o: map.c map.h path.h
	$(CC) $(CFLAGS) -c map.c

path.o: path.c path.h
	$(CC) $(CFLAGS) -c path.c

pilot.o: pilot.c pilot.h map.h path.h config.h
	$(CC) $(CFLAGS) -c pilot.c

install: $(TARGET)
	@if [ -d ../drivers ]; then \
		cp $(TARGET) ../drivers/$(TARGET); \
		echo "Installed ../drivers/$(TARGET)"; \
	else \
		echo "../drivers introuvable : place ce dossier a la racine du GDC"; \
	fi

clean:
	rm -f $(OBJS) $(TARGET)

.PHONY: all install clean
