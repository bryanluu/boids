# A simple Makefile for compiling small SDL projects

S_DIR=src
B_DIR=bin
PREFIX ?= $(HOME)/.local

# where the screensaver menu entry goes
ENTRY_DIR=$(PREFIX)/share/applications/screensavers

# xfce4-screensaver only runs programs from a few folders, such as this one
SAVER_LINK=/usr/libexec/xscreensaver/boids

# set the compiler: clang if there is one, else gcc
CC := $(shell command -v clang >/dev/null 2>&1 && echo clang || echo gcc)

# set the compiler flags
CFLAGS := `sdl2-config --cflags` -O2 -g --std=gnu99 -Wall -Wextra
LIBS := `sdl2-config --libs` -lm -lX11 -lXext

# add header files here
HDRS := $(S_DIR)/boids.h $(S_DIR)/check.h $(S_DIR)/vector.h $(S_DIR)/wake.h $(S_DIR)/window.h

# add source files here
SRCS := $(S_DIR)/main.c $(S_DIR)/boids.c $(S_DIR)/check.c $(S_DIR)/vector.c $(S_DIR)/wake.c $(S_DIR)/window.c

# generate names of object files
OBJS := $(SRCS:$(S_DIR)/%.c=$(B_DIR)/%.o)

# name of executable
EXEC := boids

# default recipe
all: $(B_DIR)/$(EXEC)

# recipe for building the final executable
$(B_DIR)/$(EXEC): $(OBJS)
	$(CC) -o $@ $(OBJS) $(LIBS)

# recipe for building object files
$(B_DIR)/%.o: $(S_DIR)/%.c $(HDRS) Makefile | $(B_DIR)
	$(CC) -o $@ -c $< $(CFLAGS)

$(B_DIR):
	mkdir -p $@

# recipe to install for the current user, as a program and a screensaver
install: all
	install -D $(B_DIR)/$(EXEC) $(PREFIX)/bin/$(EXEC)
	install -D -m 644 $(S_DIR)/$(EXEC).desktop $(ENTRY_DIR)/$(EXEC).desktop
	@test -x $(SAVER_LINK) || printf '%s\n' "To use it as a screensaver, run this once:" \
		"  sudo mkdir -p $(dir $(SAVER_LINK)) && sudo ln -sfn $(abspath $(PREFIX))/bin/$(EXEC) $(SAVER_LINK)"

uninstall:
	rm -f $(PREFIX)/bin/$(EXEC) $(ENTRY_DIR)/$(EXEC).desktop
	@test ! -L $(SAVER_LINK) || printf '%s\n' "To remove the screensaver link too, run:" \
		"  sudo rm $(SAVER_LINK)"

# recipe to clean the workspace
clean:
	rm -f $(B_DIR)/$(EXEC) $(OBJS)

.PHONY: all install uninstall clean
