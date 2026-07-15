#include "syscall.h"
#include "lib.h"


int
main(void)
{
    int s = Ls("/");

    char l[64];
    itoa(s, l);
    puts(l);

    s = Mkdir("/home");
    itoa(s, l);
    puts(l);
    return 0;
}