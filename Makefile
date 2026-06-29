# barr, batr & kbdd — krr-tools for Linux Tablets
CC       := gcc
CFLAGS   := -O3 -march=native -Wall -Wextra
PREFIX   := $(HOME)/.local
BINDIR   := $(PREFIX)/bin

BUILDDIR   := ./build

# Targets
BARR     := barr
BATR     := batr
KBDD     := kbdd
QUICKS   := quicks

SOURCES  := barr/barr.c batr/batr.c kbdd/kbdd.c
SCRIPTS  := quicks/quicks
HEADERS  := config.h

CFLAGS   := -I.
TARGETS  := $(BUILDDIR)/$(BARR) $(BUILDDIR)/$(BATR) $(BUILDDIR)/$(KBDD)
INSTALL_BINS := $(BARR) $(BATR) $(KBDD)
INSTALL_SCRIPTS := $(QUICKS)

.PHONY: all install uninstall clean

# Default: build all
all: $(TARGETS)

# Build the status bar daemon
$(BUILDDIR)/$(BARR): barr/barr.c $(HEADERS)
	@mkdir -p $(BUILDDIR)
	@echo "CC  $@"
	@$(CC) $(CFLAGS) barr/barr.c -o $(BUILDDIR)/$(BARR)

# Build the battery checker (logic gate)
$(BUILDDIR)/$(BATR): batr/batr.c $(HEADERS)
	@mkdir -p $(BUILDDIR)
	@echo "CC  $@"
	@$(CC) $(CFLAGS) batr/batr.c -o $(BUILDDIR)/$(BATR)

# Build the keyboard dock daemon
$(BUILDDIR)/$(KBDD): kbdd/kbdd.c $(HEADERS)
	@mkdir -p $(BUILDDIR)
	@echo "CC  $@"
	@$(CC) $(CFLAGS) kbdd/kbdd.c -o $(BUILDDIR)/$(KBDD)

# Install to ~/.local/bin
install: all
	@echo "Installing to $(BINDIR)..."
	@mkdir -p $(BINDIR)
	@install -m 755 $(BUILDDIR)/$(BARR) $(BINDIR)/$(BARR)
	@install -m 755 $(BUILDDIR)/$(BATR) $(BINDIR)/$(BATR)
	@install -m 755 $(BUILDDIR)/$(KBDD) $(BINDIR)/$(KBDD)
	@install -m 755 quicks/quicks $(BINDIR)/$(QUICKS)
	@echo "Peak Sway tools installed."

# Remove from ~/.local/bin
uninstall:
	@echo "Removing binaries..."
	@rm -f $(BINDIR)/$(BARR) $(BINDIR)/$(BATR) $(BINDIR)/$(KBDD) $(BINDIR)/$(QUICKS)

# Clean build artifacts
clean:
	@echo "Cleaning..."
	@rm -f $(BUILDDIR)/$(BARR) $(BUILDDIR)/$(BATR) $(BUILDDIR)/$(KBDD)
