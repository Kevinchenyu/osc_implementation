#include "string.h"

size_t strlen(const char* string) {
  const char* p;

  if(string == NULL)
    return 0;

  for (p = string; *p != '\0'; p++)
    continue;
  return p - string;
}

int strcmp(const char* a_, const char* b_) {
  const unsigned char* a = (const unsigned char*)a_;
  const unsigned char* b = (const unsigned char*)b_;

  while (*a != '\0' && *a == *b) {
    a++;
    b++;
  }

  return *a < *b ? -1 : *a > *b;
}

char* strrchr(const char* string, int c_) {
  char c = c_;
  const char* p = NULL;

  for (; *string != '\0'; string++)
    if (*string == c)
      p = string;
  return (char*)p;
}

size_t strnlen(const char* string, size_t maxlen) {
  size_t length;

  for (length = 0; string[length] != '\0' && length < maxlen; length++)
    continue;
  return length;
}

void* memcpy(void* dst_, const void* src_, size_t size) {
  unsigned char* dst = dst_;
  const unsigned char* src = src_;

  while (size-- > 0)
    *dst++ = *src++;

  return dst_;
}

void* memchr(const void* block_, int ch_, size_t size) {
  const unsigned char* block = block_;
  unsigned char ch = ch_;

  for (; size-- > 0; block++)
    if (*block == ch)
      return (void*)block;

  return NULL;
}

int memcmp(const void* a_, const void* b_, size_t size) {
  const unsigned char* a = a_;
  const unsigned char* b = b_;

  for (; size-- > 0; a++, b++)
    if (*a != *b)
      return *a > *b ? +1 : -1;
  return 0;
}

void* memset(void *dst, int c, size_t n)
{
  char *cdst = (char *) dst;
  int i;
  for(i = 0; i < n; i++){
    cdst[i] = c;
  }
  return dst;
}

int atoi(const char *s)
{
  int n;

  n = 0;
  while('0' <= *s && *s <= '9')
    n = n*10 + *s++ - '0';
  return n;
}

int strncmp(const char *p, const char *q, size_t n)
{
  while(n > 0 && *p && *p == *q)
    n--, p++, q++;
  if(n == 0)
    return 0;
  return (unsigned char)*p - (unsigned char)*q;
}