@echo off
REM Baut EBOOT.PBP mit dem offiziellen pspdev-Docker-Image. Ergebnis: release\CrossoverArena\
docker run --rm -v "%cd%":/src -w /src pspdev/pspdev:latest make release
pause
