INSTALL = install
CFLAGS = -std=c11 -Wall -Wextra -Wpedantic -Wconversion -g
PYTHON ?= python3
LFLAGS =
SNDFILE_CFLAGS ?= $(shell pkg-config --cflags sndfile)
SNDFILE_LIBS ?= $(shell pkg-config --libs sndfile)
OBJS = main.o snd2nes.o

prefix = /usr/local
datarootdir = $(prefix)/share
datadir = $(datarootdir)
exec_prefix = $(prefix)
bindir = $(exec_prefix)/bin
infodir = $(datarootdir)/info
mandir = $(datarootdir)/man
docbookxsldir = /sw/share/xml/xsl/docbook-xsl

snd2nes: $(OBJS)
	$(CC) $(LFLAGS) $(OBJS) -o snd2nes $(SNDFILE_LIBS) -lm

$(OBJS): snd2nes.h

%.o: %.c
	$(CC) $(CFLAGS) $(SNDFILE_CFLAGS) -c $< -o $@

test: snd2nes
	$(PYTHON) tests/test_snd2nes.py

install: snd2nes
	$(INSTALL) -m 0755 snd2nes $(bindir)
	$(INSTALL) -m 0444 snd2nes.1 $(mandir)/man1

doc: snd2nes-refentry.docbook
	xsltproc $(docbookxsldir)/manpages/docbook.xsl $<
	xsltproc $(docbookxsldir)/html/docbook.xsl $< > doc/index.html

clean:
	rm -f $(OBJS) snd2nes snd2nes.exe

.PHONY: test clean install
