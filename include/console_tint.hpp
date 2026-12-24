#pragma once
// 0.49.0: the colour of the next characters written to the console (0 = normal grey).
// Colours: 1 blue (folders), 2 dark grey (hidden), 3 magenta (system), 4 yellow (read-only),
// 5 green (programs), 6 cyan, 7 red.
#include <stdint.h>
inline uint8_t console_tint=0;
inline uint32_t console_tint_rgb(uint8_t t,uint32_t normal){
 switch(t){case 1:return 0x5a9bff;case 2:return 0x7a7a7a;case 3:return 0xd070d0;case 4:return 0xe0d040;case 5:return 0x50e060;case 6:return 0x40d0d0;case 7:return 0xff6060;}
 return normal;
}
