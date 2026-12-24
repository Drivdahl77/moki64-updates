# MOKI 64 0.73.0: the other processor cores. See kernel/cores.inc.
# ap_entry: where the boot loader sends a core (rdi = its limine info; extra_argument at 24 = our Core, stack top at 0).
.section .text
.global ap_entry
ap_entry:
 cli
 cld
 mov 24(%rdi),%rdi
 mov 0(%rdi),%rsp
 xor %ebp,%ebp
 call ap_main
1: hlt
 jmp 1b
# kcall(ctx, fn, arg): calls fn(arg) so that user_resume(ctx, v) made inside it comes back here and returns v; 4 when fn simply returned.
.global kcall
kcall:
 mov %rbx,8(%rdi)
 mov %rbp,16(%rdi)
 mov %r12,24(%rdi)
 mov %r13,32(%rdi)
 mov %r14,40(%rdi)
 mov %r15,48(%rdi)
 mov %rsp,0(%rdi)
 pushfq
 pop %rax
 mov %rax,56(%rdi)
 mov %rdx,%rdi
 sub $8,%rsp
 call *%rsi
 add $8,%rsp
 mov $4,%eax
 ret
# Interrupt entries for the other cores: same register layout as isr_common.
.altmacro
.macro APISR n
ap_isr_\n:
 .if (\n==8)||(\n==10)||(\n==11)||(\n==12)||(\n==13)||(\n==14)||(\n==17)||(\n==21)||(\n==29)||(\n==30)
 .else
 pushq $0
 .endif
 pushq $\n
 jmp ap_common
.endm
.set i,0
.rept 34
 APISR %i
 .set i,i+1
.endr
ap_isr_80:
 pushq $0
 pushq $0x80
 jmp ap_common
ap_isr_other:
 pushq $0
 pushq $255
ap_common:
 cld
 push %rax
 push %rbx
 push %rcx
 push %rdx
 push %rsi
 push %rdi
 push %rbp
 push %r8
 push %r9
 push %r10
 push %r11
 push %r12
 push %r13
 push %r14
 push %r15
 mov $0x10,%ax
 mov %ax,%ds
 mov %ax,%es
 mov %rsp,%rdi
 mov %rsp,%rbx
 and $-16,%rsp
 call ap_trap
 mov %rbx,%rsp
 pop %r15
 pop %r14
 pop %r13
 pop %r12
 pop %r11
 pop %r10
 pop %r9
 pop %r8
 pop %rbp
 pop %rdi
 pop %rsi
 pop %rdx
 pop %rcx
 pop %rbx
 pop %rax
 add $16,%rsp
 iretq
.section .rodata
.balign 8
.macro APPTR n
 .quad ap_isr_\n
.endm
.global ap_isr_table
ap_isr_table:
.set i,0
.rept 34
 APPTR %i
 .set i,i+1
.endr
 .quad ap_isr_80
 .quad ap_isr_other
.section .note.GNU-stack,"",@progbits
