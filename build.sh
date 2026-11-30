#!/bin/sh
# Baut EBOOT.PBP mit dem offiziellen pspdev-Docker-Image. Ergebnis: release/CrossoverArena/
docker run --rm -v "$(pwd)":/src -w /src pspdev/pspdev:latest make release
