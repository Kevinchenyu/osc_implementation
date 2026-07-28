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