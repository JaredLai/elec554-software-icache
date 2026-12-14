# Resident startup and trap entry; never placed in an evictable SRAM slot.
.section .text.start,"ax"
.globl _start
_start:
  la sp, manager_stack_top
  la t0, trap_stack_top
  csrw mscratch, t0
  la t0, trap_entry
  csrw mtvec, t0
  call runtime_init
  # Application _start establishes its own original stack and global pointer.
  jr a0

.section .text,"ax"
.balign 4
trap_entry:
  # Atomically swap the application sp for a dedicated resident trap stack.
  # Interrupts are disabled on machine trap entry; nested traps are unsupported.
  csrrw sp, mscratch, sp
  addi sp, sp, -128
  sw zero, 0(sp)
  sw ra, 4(sp)
  sw t0, 20(sp)          # Save t0 before borrowing it to read original sp.
  csrr t0, mscratch
  sw t0, 8(sp)
  sw gp, 12(sp)
  sw tp, 16(sp)
  sw t1, 24(sp)
  sw t2, 28(sp)
  sw s0, 32(sp)
  sw s1, 36(sp)
  sw a0, 40(sp)
  sw a1, 44(sp)
  sw a2, 48(sp)
  sw a3, 52(sp)
  sw a4, 56(sp)
  sw a5, 60(sp)
  sw a6, 64(sp)
  sw a7, 68(sp)
  sw s2, 72(sp)
  sw s3, 76(sp)
  sw s4, 80(sp)
  sw s5, 84(sp)
  sw s6, 88(sp)
  sw s7, 92(sp)
  sw s8, 96(sp)
  sw s9, 100(sp)
  sw s10, 104(sp)
  sw s11, 108(sp)
  sw t3, 112(sp)
  sw t4, 116(sp)
  sw t5, 120(sp)
  sw t6, 124(sp)
  mv a0, sp
  csrr a1, mepc
  csrr a2, mcause
  call runtime_dispatch
  # Dispatcher returns a physical slot ENTRY, never trapped-PC + 4.
  csrw mepc, a0
  addi t0, sp, 128
  csrw mscratch, t0
  lw ra, 4(sp)
  lw gp, 12(sp)
  lw tp, 16(sp)
  lw t0, 20(sp)
  lw t1, 24(sp)
  lw t2, 28(sp)
  lw s0, 32(sp)
  lw s1, 36(sp)
  lw a0, 40(sp)
  lw a1, 44(sp)
  lw a2, 48(sp)
  lw a3, 52(sp)
  lw a4, 56(sp)
  lw a5, 60(sp)
  lw a6, 64(sp)
  lw a7, 68(sp)
  lw s2, 72(sp)
  lw s3, 76(sp)
  lw s4, 80(sp)
  lw s5, 84(sp)
  lw s6, 88(sp)
  lw s7, 92(sp)
  lw s8, 96(sp)
  lw s9, 100(sp)
  lw s10, 104(sp)
  lw s11, 108(sp)
  lw t3, 112(sp)
  lw t4, 116(sp)
  lw t5, 120(sp)
  lw t6, 124(sp)
  lw sp, 8(sp)           # Last load: all earlier addresses use trap-frame sp.
  mret

.section .bss,"aw",@nobits
.balign 16
manager_stack: .space 4096
manager_stack_top:
trap_stack: .space 4096
trap_stack_top:

# Explicit PC provenance for chain patch/unpatch stores. Only this helper writes
# links; block copies stay in install(). No simulator state changes are hidden.
.section .text,"ax"
.balign 4
.globl runtime_chain_write
.globl __chain_write_begin
.globl __chain_write_end
runtime_chain_write:
__chain_write_begin:
  sw a1, 0(a0)
  fence.i
  ret
__chain_write_end:
