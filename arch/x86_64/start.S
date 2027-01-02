.section .bss
.balign 16
boot_stack: .skip 65536
boot_stack_top:
.section .text
.global _start
_start:
 cli
 lea boot_stack_top(%rip),%rsp
 xor %rbp,%rbp
 call kernel_main
1: hlt
 jmp 1b
.global load_gdt
load_gdt:
 lgdt (%rdi)
 pushq $8
 lea 1f(%rip),%rax
 push %rax
 lretq
1:
 mov $16,%ax
 mov %ax,%ds
 mov %ax,%es
 mov %ax,%ss
 xor %eax,%eax
 mov %ax,%fs
 mov %ax,%gs
 mov $24,%ax
 ltr %ax
 ret
.global isr0
isr0:
 pushq $0
 pushq $0
 jmp isr_common
.global isr1
isr1:
 pushq $0
 pushq $1
 jmp isr_common
.global isr2
isr2:
 pushq $0
 pushq $2
 jmp isr_common
.global isr3
isr3:
 pushq $0
 pushq $3
 jmp isr_common
.global isr4
isr4:
 pushq $0
 pushq $4
 jmp isr_common
.global isr5
isr5:
 pushq $0
 pushq $5
 jmp isr_common
.global isr6
isr6:
 pushq $0
 pushq $6
 jmp isr_common
.global isr7
isr7:
 pushq $0
 pushq $7
 jmp isr_common
.global isr8
isr8:
 pushq $8
 jmp isr_common
.global isr9
isr9:
 pushq $0
 pushq $9
 jmp isr_common
.global isr10
isr10:
 pushq $10
 jmp isr_common
.global isr11
isr11:
 pushq $11
 jmp isr_common
.global isr12
isr12:
 pushq $12
 jmp isr_common
.global isr13
isr13:
 pushq $13
 jmp isr_common
# 0.75.0: a page fault may only mean that a program touched memory it has not used before (userland::lazy_fault): then go on
.global isr14
isr14:
 pushq $14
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
 call page_fault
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
.global isr15
isr15:
 pushq $0
 pushq $15
 jmp isr_common
.global isr16
isr16:
 pushq $0
 pushq $16
 jmp isr_common
.global isr17
isr17:
 pushq $17
 jmp isr_common
.global isr18
isr18:
 pushq $0
 pushq $18
 jmp isr_common
.global isr19
isr19:
 pushq $0
 pushq $19
 jmp isr_common
.global isr20
isr20:
 pushq $0
 pushq $20
 jmp isr_common
.global isr21
isr21:
 pushq $21
 jmp isr_common
.global isr22
isr22:
 pushq $0
 pushq $22
 jmp isr_common
.global isr23
isr23:
 pushq $0
 pushq $23
 jmp isr_common
.global isr24
isr24:
 pushq $0
 pushq $24
 jmp isr_common
.global isr25
isr25:
 pushq $0
 pushq $25
 jmp isr_common
.global isr26
isr26:
 pushq $0
 pushq $26
 jmp isr_common
.global isr27
isr27:
 pushq $0
 pushq $27
 jmp isr_common
.global isr28
isr28:
 pushq $0
 pushq $28
 jmp isr_common
.global isr29
isr29:
 pushq $29
 jmp isr_common
.global isr30
isr30:
 pushq $30
 jmp isr_common
.global isr31
isr31:
 pushq $0
 pushq $31
 jmp isr_common
# 0.65.1: the timer tick (IRQ 0 -> vector 0x20). It only counts: saves one register, adds one, tells the PIC, returns.
.global isr_timer
isr_timer:
 testb $3,8(%rsp)
 jnz 2f
 push %rax                      # in the kernel: only count
 incq timer_ticks(%rip)
 mov $0x20,%al
 out %al,$0x20
 pop %rax
 iretq
2:                              # in a program (ring 3): count, then let the kernel check its deadline
 pushq $0
 pushq $0x20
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
 incq timer_ticks(%rip)
 mov $0x20,%al
 out %al,$0x20
 mov %rsp,%rdi
 mov %rsp,%rbx
 and $-16,%rsp
 call timer_user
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
# 0.74.0: an interrupt nobody asked for (the old interrupt controller sends "spurious" ones now and then): count it and carry on.
.global isr_stray
isr_stray:
 incq stray_interrupts(%rip)
 iretq
.global isr255
isr255:
 pushq $0
 pushq $255
isr_common:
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
 mov %rsp,%rdi
 and $-16,%rsp
 call exception_panic
1: cli
 hlt
 jmp 1b
.section .bss
.balign 8
.global timer_ticks
timer_ticks: .quad 0
.global stray_interrupts
stray_interrupts: .quad 0
.section .rodata
.global isr_table
isr_table:
 .quad isr0
 .quad isr1
 .quad isr2
 .quad isr3
 .quad isr4
 .quad isr5
 .quad isr6
 .quad isr7
 .quad isr8
 .quad isr9
 .quad isr10
 .quad isr11
 .quad isr12
 .quad isr13
 .quad isr14
 .quad isr15
 .quad isr16
 .quad isr17
 .quad isr18
 .quad isr19
 .quad isr20
 .quad isr21
 .quad isr22
 .quad isr23
 .quad isr24
 .quad isr25
 .quad isr26
 .quad isr27
 .quad isr28
 .quad isr29
 .quad isr30
 .quad isr31
.section .note.GNU-stack,"",@progbits
