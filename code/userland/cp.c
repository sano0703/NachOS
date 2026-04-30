#include "syscall.h"

void puts(const char* s);

int main(int argc, char** argv) {
    OpenFileId origen;
    OpenFileId destino;
    char buff[1];

    if (argc != 3) {
        puts("Error: La cantidad de argumentos debe ser 2.\n");
        Exit(1);
    }

    if ((origen = Open(argv[1])) == -1) {
        puts("Error: No se pudo abrir el archivo origen.\n");
        Exit(1);
    }

    Remove(argv[2]); 

    if (Create(argv[2]) == -1) {
        puts("Error: No se pudo crear el archivo destino.\n");
        Close(origen);
        Exit(1);
    }

    if ((destino = Open(argv[2])) == -1) {
        puts("Error: No se pudo abrir el archivo destino.\n");
        Close(origen);
        Exit(1);
    }

    while (Read(buff, 1, origen) > 0) {
        Write(buff, 1, destino);
    }

    Close(origen); 
    Close(destino);

    Exit(0);
}