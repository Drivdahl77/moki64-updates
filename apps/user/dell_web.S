# what the Dell runs for the Dell Browser (0.99.0): sent there by apps/user/dell_app.cpp
.section .rodata
.global dell_web_start
.global dell_web_end
dell_web_start:
.incbin "tools/dell/moki_web.py"
dell_web_end:
.section .note.GNU-stack,"",@progbits
