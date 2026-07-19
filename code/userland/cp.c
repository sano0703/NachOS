#include "syscall.h"
#include "lib.h"

#define NULL  ((void *) 0)

void GetParentAndChildPath(const char *path, char *parentPath, char *childPath) {

    if (path == NULL) return;

    const char *ultimaBarra = strrchr2(path, '/');
    if (ultimaBarra != NULL) {
        if (ultimaBarra == path) {
            // Caso: "/hola" 
            memcpy(parentPath, "/", 2);
            memcpy(childPath, ultimaBarra + 1, strlen(ultimaBarra + 1) + 1);
        } else {
            // Caso: "/home/hola"
            
            int indexDeLaUltimaBarra = -1;
            int i = 0;
            while (path[i] != '\0') {
                if (path[i] == '/') {
                    indexDeLaUltimaBarra = i;
                }
                i++;
            }
            memcpy(parentPath, path, indexDeLaUltimaBarra);
            parentPath[indexDeLaUltimaBarra] = '\0'; 
            memcpy(childPath, ultimaBarra + 1, strlen(ultimaBarra + 1) + 1);
        }
    } else {
        // Caso: "hola" 
        memcpy(parentPath, "", 1); 
        memcpy(childPath, path, strlen(path)+1);
    }
}

int main(int argc, char** argv) {
    OpenFileId origen;
    OpenFileId destino;

    if (argc != 3) {
        puts("Error: La cantidad de argumentos debe ser 2.\n");
        Exit(1);
    }

    if (streq(argv[1], argv[2]) == 0 || strlen(argv[1]) == 0 || strlen(argv[2]) == 0) {
        // el origen no puede ser igual al destino
        // no pueden ser vacios el origen o destino
        Exit(1);
    }

    if ((origen = Open(argv[1])) == -1) {
        puts("Error: No se pudo abrir el archivo origen.\n");
        Exit(1);
    }

    char parentPath[128];
    char childPath[128];
    GetParentAndChildPath(argv[2], parentPath, childPath);
    char path[128];

    if (streq(childPath, ".") != 0 && streq(childPath, "..") != 0 && strlen(childPath) > 0) {
        // el destino no es un directorio
        memcpy(path, argv[2], strlen(argv[2]) + 1);
        Remove(argv[2]);
        if (Create(argv[2]) == -1) {
            puts("Error: No se pudo crear el archivo destino.\n");
            Close(origen);
            Exit(1);
        }
    } else {
        char temp[128]; temp[127] = '\0';
        GetParentAndChildPath(argv[1], temp, childPath);
        memcpy(path, argv[2], strlen(argv[2]));
        if (path[strlen(argv[2])-1] == '/') {
            memcpy(&path[strlen(argv[2])], childPath, strlen(childPath) + 1);
        } else {
            memcpy(&path[strlen(argv[2])], "/", 1);
            memcpy(&path[strlen(argv[2])+1], childPath, strlen(childPath) + 1);
        }
        if (Create(path) == -1) {
            puts("Error: No se pudo crear el archivo destino.\n");
            Close(origen);
            Exit(1);
        }
    }

    if ((destino = Open(path)) == -1) {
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