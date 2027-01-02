# MOKI 64 0.64.0: running a program in ring 3 and getting back to the kernel.
# user_enter(entry, stack, arg, ctx): remembers the kernel's place in ctx, then drops to ring 3 at entry.
# user_resume(ctx, value): from anywhere in the kernel, goes back to just after user_enter and returns value.
# isr_syscall: the "int 0x80" gate. Same register layout as isr_common in start.S.
.section .text
.global user_enter
user_enter:
 mov %rbx,8(%rcx)
 mov %rbp,16(%rcx)
 mov %r12,24(%rcx)
 mov %r13,32(%rcx)
 mov %r14,40(%rcx)
 mov %r15,48(%rcx)
 mov %rsp,0(%rcx)
 pushfq
 pop %rax
 mov %rax,56(%rcx)
 pushq $0x2b
 pushq %rsi
 pushq $0x202
 pushq $0x33
 pushq %rdi
 mov %rdx,%rdi
 xor %eax,%eax
 xor %ebx,%ebx
 xor %ecx,%ecx
 xor %edx,%edx
 xor %esi,%esi
 xor %ebp,%ebp
 xor %r8d,%r8d
 xor %r9d,%r9d
 xor %r10d,%r10d
 xor %r11d,%r11d
 xor %r12d,%r12d
 xor %r13d,%r13d
 xor %r14d,%r14d
 xor %r15d,%r15d
 iretq
.global user_resume
user_resume:
 mov %rsi,%rax
 mov kernel_root(%rip),%rdx      # 0.115.0: MOKI goes on with its own map of the memory, where every program is
 mov %cr3,%rcx
 cmp %rdx,%rcx
 je 1f
 mov %rdx,%cr3
1:
 mov 8(%rdi),%rbx
 mov 16(%rdi),%rbp
 mov 24(%rdi),%r12
 mov 32(%rdi),%r13
 mov 40(%rdi),%r14
 mov 48(%rdi),%r15
 mov 0(%rdi),%rsp
 mov $0x10,%cx
 mov %cx,%ss
 mov %cx,%ds
 mov %cx,%es
 push 56(%rdi)
 popfq
 ret
# user_continue(ctx, frame): like user_enter, but carries on a program the timer paused (frame = its saved registers).
.global user_continue
user_continue:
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
 mov %rsi,%rsp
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
.global isr_syscall
isr_syscall:
 pushq $0
 pushq $0x80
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
 call syscall_dispatch
 mov %rbx,%rsp
 testb $3,144(%rsp)               # 0.115.0: back to a program: on its own map of the memory, if MOKI went to its own meanwhile
 jz 7f
 mov user_root(%rip),%rax
 mov %cr3,%rcx
 cmp %rax,%rcx
 je 7f
 mov %rax,%cr3
7:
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
# 0.115.0: where the maps of the memory are (physical addresses): MOKI's own, and that of the program the first core runs.
.section .bss
.balign 8
.global kernel_root
kernel_root: .quad 0
.global user_root
user_root: .quad 0
.section .note.GNU-stack,"",@progbits
