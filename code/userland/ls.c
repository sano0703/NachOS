#include "syscall.h"


int
main(int argc, char** argv)
{
    if (argc > 1) {
        return Ls(argv[1]);
    }

    return Ls("");
}