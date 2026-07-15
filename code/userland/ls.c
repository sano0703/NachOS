#include "syscall.h"


int
main(void)
{
    Ls("/");
    Mkdir("/home");
    Halt();
    return 0;
}