# See LICENSE file for copyright and license details.

# Project configuration
include config.mk

MODULES := apso
SRC :=

# Project modules
include $(patsubst %, %/module.mk, $(MODULES))

OBJ := $(patsubst %.c, %.o, $(filter %.c, $(SRC)))

# Standard targets
all: libapso.a apso-tool

options:
	@echo "Build options:"
	@echo "CFLAGS  = $(CFLAGS)"
	@echo "LDFLAGS = $(LDFLAGS)"
	@echo "CC      = $(CC)"

clean:
	@echo "Cleaning"
	@rm -rf $(OBJ)
	@rm -f apso-tool
	@rm -f apso-tool-vis
	@rm -f libapso.a

install: libapso.a apso.h
	@echo "Installing..."
	@cp -f apso.h $(INCLUDEPREFIX)
	@cp -f libapso.a $(LIBPREFIX)

uninstall:
	@echo "Uninstalling..."
	@rm -f $(INCLUDEPREFIX)/apso.h
	@rm -f $(LIBPREFIX)/libapso.a

# Object Build Rules
%.o: %.c config.mk
	@echo "CC [R] $@"
	@mkdir -p $(shell dirname $@)
	@$(CC) $(CFLAGS) -c -o $@ $<

# Targets
libapso.a: $(OBJ)
	@echo "Creating library archive for release... "
	@rm -f $@
	@ar -cq $@ $^
	@echo "done."

apso-tool: main.c $(OBJ)
	@echo "CC $@"
	@$(CC) -o $@ $^ $(LDFLAGS)
	
apso-tool-vis: main_vis.c $(OBJ)
	@echo "CC $@"
	@$(CC) -o $@ $^ $(LDFLAGS) -lSDL2 -lSDL2_image

.PHONY: all options clean
