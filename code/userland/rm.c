#include "syscall.h"
#include "lib.h"

int main(int argc, char *argv[]) {

    if (argc < 2) return -1;

    for (int i = 1; i < argc; i++) {

        if (argv[i] == 0) continue;

        if (Remove(argv[i]) < 0) {
            puts("No existe el archivo: ");
            puts(argv[i]);
        }

    }

    return 0;
}