#include "syscall.h"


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

int streq(const char *a, const char *b) {
    if (!a && !b) return 0;

    if (!a) return -1;
    if (!b) return -1;

    while (*a != '\0' || *b != '\0') {
        if (*a == '\0') return (*b == '\0') ? 0 : -1;
        if (*b == '\0') return (*a == '\0') ? 0 : -1;
        if (*a == *b) {
            a++;
            b++;
            continue;
        }
        return -1;
    }

    return 0;
}

void *memcpy(void *dest, const void *src, unsigned n) {
    char *d = (char *)dest;
    const char *s = (const char *)src;
    for (unsigned i = 0; i < n; i++) {
        d[i] = s[i];
    }
    return dest;
}

const char *strrchr2(const char *str, char character) {

    const char *p = 0;

    while (*str != '\0') {
        if (*str == character) {
            p = str;
        }
        str++;
    }

    if (character == '\0') return str;

    return p;

}