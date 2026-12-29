# Lector de manhwa para DSi

## 1. Compilar (elige una)
- **GitHub:** sube todo el contenido (incluida la carpeta oculta `.github`) a un repositorio.
  En la pestaña Actions, descarga `lector-manhwa` cuando termine.
- **PC con Docker:** desde esta carpeta:
  `docker run --rm -v "$PWD":/work -w /work skylyrac/blocksds:slim-latest sh compilar.sh`

## 2. Añadir manhwas
Copia tus PDF en cualquier carpeta de la SD y ábrelos desde la app.
La primera vez se prepara una copia `.pdf.mhw` (tarda y ocupa espacio; B cancela).
Solo funcionan los PDF cuyas páginas son imágenes JPEG no progresivas y sin CMYK.
Las páginas solo de texto u otros formatos de imagen no se muestran.

## Controles
Menú: toca una tarjeta o usa la cruceta y A; B sube de carpeta; START sale.
Lectura: arrastra con el stylus o usa arriba/abajo; R o A avanza, L retrocede;
B vuelve y guarda el marcador.

TJpgDec (C) ChaN, versión de Bodmer; ver la licencia en los archivos.
