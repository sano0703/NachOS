#ifndef NACHOS_USERPROG_LIB__H
#define NACHOS_USERPROG_LIB__H

unsigned strlen(const char *s);

int puts(const char *s);

void itoa(int n, char *str);

int streq(const char *a, const char *b);

void *memcpy(void *dest, const void *src, unsigned n);

const char *strrchr2(const char *str, char character);

#endif