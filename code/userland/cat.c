#include "syscall.h"
#include "lib.h"

int main(int argc, char **argv) {

    if (argc < 2) return -1;

    OpenFileId output = CONSOLE_OUTPUT;

    for (int i = 1; i < argc; i++) {

        if (argv[i] == 0) continue;

        OpenFileId fd;

        if ((fd = Open(argv[i])) < 0) {
            char msg[] = "No se pudo abrir el archivo: ";
            Write(msg, sizeof(msg), output);
            Write(argv[i], strlen(argv[i]), output);
            continue;
        }

        char buffer[64];

        int bytes_readed = 0;

        while ((bytes_readed = Read(buffer, sizeof(buffer), fd))) {
            Write(buffer, bytes_readed, output);
        }

        Close(fd);

        Write("\n", 1, output);

    }

    return 0;

}