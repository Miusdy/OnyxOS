#define O_RDONLY 0x000
#define O_WRONLY 0x001
#define O_RDWR   0x002
#define O_CREATE 0x200
#define O_TRUNC  0x400
#define O_APPEND 0x800
// Fail if the name already exists.  Only meaningful together with
// O_CREATE: on its own it would refuse every open, so sys_open() rejects
// that combination instead of silently ignoring the bit.
#define O_EXCL 0x1000
