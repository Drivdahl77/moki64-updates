# The files inside Moki Code: headers for the programs it makes, the toolkit's finished half (rt.o, main.o; toolkit/code/build.sh makes them), and examples
.macro have name,path
 .section .rodata
 7: .asciz "\name"
 .balign 16
 8: .incbin "\path"
 9: .byte 0
 .section .data.rel.ro,"aw"
 .quad 7b,8b,9b
.endm
.section .data.rel.ro,"aw"
.balign 8
.globl cc_inside
cc_inside:
 have "moki.h","toolkit/include/moki.h"
 have "string.h","toolkit/include/string.h"
 have "stdlib.h","toolkit/include/stdlib.h"
 have "stdio.h","toolkit/include/stdio.h"
 have "math.h","toolkit/include/math.h"
 have "ctype.h","toolkit/include/ctype.h"
 have "assert.h","toolkit/include/assert.h"
 have "stdint.h","toolkit/code/include/stdint.h"
 have "limits.h","toolkit/code/include/limits.h"
 have "stddef.h","third_party/tinycc/include/stddef.h"
 have "stdarg.h","third_party/tinycc/include/stdarg.h"
 have "stdbool.h","third_party/tinycc/include/stdbool.h"
 have "float.h","third_party/tinycc/include/float.h"
 have "stdalign.h","third_party/tinycc/include/stdalign.h"
 have "stdnoreturn.h","third_party/tinycc/include/stdnoreturn.h"
 have "rt.o","build/code/rt.o"
 have "main.o","build/code/main.o"
 have "Hello","toolkit/examples/hello.c"
 have "Set List","toolkit/examples/setlist.c"
 have "Print numbers","toolkit/examples/print.c"
 have "Bouncing ball","toolkit/examples/ball.c"
 have "Tip calculator","toolkit/examples/tip.c"
.quad 0,0,0
.section .note.GNU-stack,"",@progbits
