#ifndef CHECK_STUB_CJK_INPUT_NDS_H
#define CHECK_STUB_CJK_INPUT_NDS_H

#include "../nds.h"

typedef struct {
    u16 rawx, rawy, px, py, z1, z2;
} touchPosition;

enum {
    KEY_A = 1 << 0,
    KEY_B = 1 << 1,
    KEY_SELECT = 1 << 2,
    KEY_START = 1 << 3,
    KEY_R = 1 << 8,
    KEY_L = 1 << 9,
    KEY_Y = 1 << 11,
    KEY_TOUCH = 1 << 12
};

#define sniprintf snprintf

#endif
