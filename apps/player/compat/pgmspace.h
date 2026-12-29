#ifndef COMPAT_PGMSPACE_H
#define COMPAT_PGMSPACE_H
#define PROGMEM
#define pgm_read_byte(addr) (*(const unsigned char *)(addr))
#define pgm_read_word(addr) (*(const unsigned short *)(addr))
#define pgm_read_dword(addr) (*(const unsigned int *)(addr))
#define pgm_read_ptr(addr) (*(const void *const *)(addr))
#define memcpy_P memcpy
#endif
