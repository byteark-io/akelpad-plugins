// Minimal CRT intrinsics for /NODEFAULTLIB builds with VS2022.
// The optimizer generates calls to memset/memcpy even with /Oi-.
#include <string.h>

#pragma function(memset)
void* __cdecl memset(void *dest, int c, size_t count)
{
  unsigned char *p = (unsigned char *)dest;
  while (count--) *p++ = (unsigned char)c;
  return dest;
}

#pragma function(memcpy)
void* __cdecl memcpy(void *dest, const void *src, size_t count)
{
  unsigned char *d = (unsigned char *)dest;
  const unsigned char *s = (const unsigned char *)src;
  while (count--) *d++ = *s++;
  return dest;
}
