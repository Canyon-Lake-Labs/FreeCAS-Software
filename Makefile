.RECIPEPREFIX = >
.PHONY: all test shell build-dos freedos image clean help

all: test

help:
> @echo "FreeCAS targets:"
> @echo "  make test        run the Python test suite"
> @echo "  make shell       run the FreeCAS shell (needs a terminal)"
> @echo "  make build-dos   build the C++ desktop (needs X11, FreeType, libpng, OpenSSL)"
> @echo "  make freedos     fetch FreeDOS kernel and FreeCOM sources into vendor/"
> @echo "  make image       build a bootable FreeDOS image (needs mtools, unzip)"
> @echo "  make clean       remove build output"

test:
> python3 -m unittest discover -s tests -v

shell:
> cd shell && python3 freecas.py

build-dos:
> cmake -S dos -B build -DCMAKE_BUILD_TYPE=Release
> cmake --build build -j"$$(nproc)" --target dos dos_tests

freedos:
> ./scripts/fetch-freedos.sh

image: freedos
> ./scripts/mkimage.sh

clean:
> rm -rf build
