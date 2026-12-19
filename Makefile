# A simple Makefile for compiling small SDL projects

S_DIR=src/c
B_DIR=bin
PREFIX ?= $(HOME)/.local

# set the compiler: clang if there is one, else gcc
CC := $(shell command -v clang >/dev/null 2>&1 && echo clang || echo gcc)

# set the compiler flags
CFLAGS := `sdl2-config --cflags` -O2 -g --std=gnu99 -Wall -Wextra
LIBS := `sdl2-config --libs` -lm

# add header files here
HDRS := $(S_DIR)/boids.h $(S_DIR)/vector.h

# add source files here
SRCS := $(S_DIR)/main.c $(S_DIR)/boids.c $(S_DIR)/vector.c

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

# recipe to install for the current user
install: all
	install -D $(B_DIR)/$(EXEC) $(PREFIX)/bin/$(EXEC)

uninstall:
	rm -f $(PREFIX)/bin/$(EXEC)

# recipe to clean the workspace
clean:
	rm -f $(B_DIR)/$(EXEC) $(OBJS)

.PHONY: all install uninstall clean
