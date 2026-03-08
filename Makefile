# barr & batr - rr toolset for Linux Tablets
CC       := gcc
CFLAGS   := -O3 -march=native -Wall -Wextra
PREFIX   := $(HOME)/.local
BINDIR   := $(PREFIX)/bin

BUILDDIR   := ./build

# Targets
BARR     := barr
BATR     := batr

SOURCES  := barr/barr.c batr/batr.c
HEADERS  := config.h

CFLAGS   := -I.
TARGETS  := $(BUILDDIR)/$(BARR) $(BUILDDIR)/$(BATR)

.PHONY: all install uninstall clean




# Default: $(BUILDDIR) both
all: $(TARGETS)

# Build the status bar daemon
$(BUILDDIR)/$(BARR): barr/barr.c $(HEADERS)
	@mkdir -p ./$(BUILDDIR)
	@echo "CC  $@"
	@$(CC) $(CFLAGS) barr/barr.c -o $(BUILDDIR)/$(BARR)

# $(BUILDDIR) the battery checker (logic gate)
$(BUILDDIR)/$(BATR): batr/batr.c $(HEADERS)
	@mkdir -p ./$(BUILDDIR)
	@echo "CC  $@"
	@$(CC) $(CFLAGS) batr/batr.c -o $(BUILDDIR)/$(BATR)
	

# Install to ~/.local/bin
install: all
	@echo "Installing to $(BINDIR)..."
	@mkdir -p $(BINDIR)
	@install -m 755 $(BUILDDIR)/$(BARR) $(BINDIR)/$(BARR)
	@install -m 755 $(BUILDDIR)/$(BATR) $(BINDIR)/$(BATR)
	@echo "Peak Sway tools installed."

# Remove from ~/.local/bin
uninstall:
	@echo "Removing binaries..."
	@rm -f $(BINDIR)/$(BARR) $(BINDIR)/$(BATR)

# Clean build artifacts
clean:
	@echo "Cleaning..."
	@rm -f $(BUILDDIR)/$(BARR) $(BUILDDIR)/$(BATR)
