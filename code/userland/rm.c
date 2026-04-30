#include "syscall.h"
#include "lib.h"

int main(int argc, char *argv[]) {

    if (argc < 2) return -1;

    for (int i = 1; i < argc; i++) {

        if (argv[i] == 0) continue;

        if (Remove(argv[i]) < 0) {
            char msg[] = "No existe el archivo: ";
            Write(msg, sizeof(msg), CONSOLE_OUTPUT);
            Write(argv[i], strlen(argv[i]), CONSOLE_OUTPUT);
        }

    }

    return 0;
}