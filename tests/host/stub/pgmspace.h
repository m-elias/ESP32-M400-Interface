#pragma once
#define PROGMEM
#define PGM_P const char *
#define strlen_P strlen
#define memcpy_P memcpy
#define strcpy_P strcpy
#define pgm_read_byte(p) (*(const uint8_t *)(p))
class __FlashStringHelper;
#define FPSTR(p) (reinterpret_cast<const __FlashStringHelper *>(p))
#define F(s) (s)
