#include "syscall.h"

int
main(int argc, char** argv)
{
    if (argc > 1) {
        return Chdir(argv[1]);
    }

    return Chdir("");
}