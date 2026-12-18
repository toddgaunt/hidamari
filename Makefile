# See LICENSE file for copyright and license details.

# Project configuration
include config.mk

MODULES :=
SRC := sdl2_main.c hidamari.c region.c ai.c

# Project modules
include $(patsubst %, %/module.mk, $(MODULES))

OBJ := $(patsubst %.c, %.o, $(filter %.c, $(SRC)))

# Standard targets
all: hidamari

options:
	@echo "Build options:"
	@echo "CFLAGS  = $(CFLAGS)"
	@echo "LDFLAGS = $(LDFLAGS)"
	@echo "CC      = $(CC)"

clean:
	@echo "Cleaning"
	@rm -rf $(OBJ)
	@rm -f hidamari
	@rm -f hidamari-pso

# Object Build Rules
%.o: %.c config.mk
	@echo "CC [R] $@"
	@mkdir -p $(shell dirname $@)
	@$(CC) $(CFLAGS) -c -o $@ $<

# Targets
hidamari: $(OBJ)
	@echo "CC $@"
	@$(CC) -o $@ $^ $(LDFLAGS)

# Trains the AI weights, using the apso library
apso/libapso.a:
	@$(MAKE) -C apso libapso.a

hidamari-pso: apso_main.c hidamari.c region.c ai.c apso/libapso.a
	@echo "CC $@"
	@$(CC) $(CFLAGS) -Iapso -o $@ $^ -lpthread -lm

.PHONY: all options clean
