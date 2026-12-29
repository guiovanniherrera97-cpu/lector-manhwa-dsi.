// progreso: porcentaje y páginas listas; devuelve 0 para cancelar
typedef int (*Progreso)(int pct, int paginas);
// Devuelve páginas convertidas, 0 si no hay JPEG, -1 si hay error o se cancela
int pdf_convertir(const char *pdf, const char *salida, Progreso p);
