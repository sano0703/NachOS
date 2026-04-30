#include "syscall.h"
#include "lib.h"

int main(int argc, char** argv) {
    OpenFileId origen;
    OpenFileId destino;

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

    char buffer[64];

    int bytes_read = 0;

    while ((bytes_read = Read(buffer, sizeof(buffer), origen)) > 0) {
        Write(buffer, bytes_read, destino);
    }

    Close(origen); 
    Close(destino);

    Exit(0);
}