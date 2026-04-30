#include "../userprog/syscall.h"


unsigned 
strlen(const char *s) {
    unsigned n = 0;
    if (!s) return 0;
    while (*s != '\0') {
        n++;
        s++;
    }
    return n;
}

int
puts(const char* s) {
    if(!s) return -1;
    Write(s, strlen(s), CONSOLE_OUTPUT);
    Write("\n", 1, CONSOLE_OUTPUT);
    return 0;
}

void
itoa(int n, char *str) {
    int sign = 0;
    int i = 0;

    if (n<0) {
        sign = 1;
        n = -n;
    }

    if(n==0){
        str[i] = '0';
        i++;
        str[i] = '\0';
        return;
    }

    while (n>0) {
        int digit = n % 10;
        n = n / 10;
        str[i] = '0' + digit;
        i++;
    }

    if (sign) {
        str[i] = '-';
        i++;
    }

    str[i] = '\0';

    int len = i;
    for (int j = 0; j < len/2; j++) {
        char temp = str[j];
        str[j] = str[len - 1 - j];
        str[len - 1 - j] = temp;
    }
}