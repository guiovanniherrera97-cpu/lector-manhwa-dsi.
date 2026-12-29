#!/bin/sh
# Ejecutar dentro de un entorno BlocksDS
set -e
cp "${BLOCKSDS:-/opt/wonderful/thirdparty/blocksds/core}/templates/rom_arm9/Makefile" .
make
