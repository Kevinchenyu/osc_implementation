#ifndef LIB_STRING_H
#define LIB_STRING_H

#include <stddef.h>

size_t strlen(const char *str);
size_t strnlen(const char*, size_t);
int strcmp(const char*, const char*);
char* strrchr(const char*, int);
void* memcpy(void*, const void*, size_t);
void* memchr(const void*, int, size_t);
int memcmp(const void*, const void*, size_t);
void* memset(void*, int, size_t);
int atoi(const char *s);
int strncmp(const char *p, const char *q, size_t n);

#endif