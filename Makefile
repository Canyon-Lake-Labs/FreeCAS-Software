.RECIPEPREFIX = >
.PHONY: all test shell build-dos base clean help

all: test

help:
> @echo "FreeCAS Software targets:"
> @echo "  make test       run the Python test suite"
> @echo "  make shell      run the FreeCAS shell (needs a terminal)"
> @echo "  make build-dos  build the C++ desktop (needs X11, FreeType, libpng, OpenSSL)"
> @echo "  make base       print the URL of the GPL FreeDOS base repository"
> @echo "  make clean      remove build output"

test:
> python3 -m unittest discover -s tests -v

shell:
> cd shell && python3 freecas.py

build-dos:
> cmake -S dos -B build -DCMAKE_BUILD_TYPE=Release
> cmake --build build -j"$$(nproc)" --target dos dos_tests

base:
> @echo "FreeCAS base (FreeDOS 1.4, GPLv2): https://github.com/discovore/FreeCAS"

clean:
> rm -rf build
