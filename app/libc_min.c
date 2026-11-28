/* The few C library routines the compiler may emit calls to. */
#include <stdint.h>

void *memset(void *d, int c, unsigned int n);
void *memcpy(void *d, const void *s, unsigned int n);
int memcmp(const void *a, const void *b, unsigned int n);

void *memset(void *d, int c, unsigned int n)
{
	uint8_t *p = d;
	while (n--)
		*p++ = (uint8_t)c;
	return d;
}

void *memcpy(void *d, const void *s, unsigned int n)
{
	uint8_t *p = d;
	const uint8_t *q = s;
	if (!(((uintptr_t)p | (uintptr_t)q | n) & 3)) {
		uint32_t *pw = d;
		const uint32_t *qw = s;
		for (n >>= 2; n; n--)
			*pw++ = *qw++;
		return d;
	}
	while (n--)
		*p++ = *q++;
	return d;
}

int memcmp(const void *a, const void *b, unsigned int n)
{
	const uint8_t *p = a, *q = b;
	for (; n; n--, p++, q++)
		if (*p != *q)
			return *p - *q;
	return 0;
}
