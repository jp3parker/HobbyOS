# Declare constants for the multiboot header.
.set ALIGN,    1<<0             # align loaded modules on page boundaries
.set MEMINFO,  1<<1             # provide memory map
.set VIDEO,    1<<2             # request a graphics framebuffer
.set FLAGS,    ALIGN | MEMINFO | VIDEO  # this is the Multiboot 'flag' field
.set MAGIC,    0x1BADB002       # 'magic number' lets bootloader find the header
.set CHECKSUM, -(MAGIC + FLAGS) # checksum of above, to prove we are multiboot

# Declare a header as in the Multiboot Standard.
.section .multiboot
.align 4
.long MAGIC
.long FLAGS
.long CHECKSUM
.long 0                        # header_addr: unused for an ELF kernel
.long 0                        # load_addr: unused for an ELF kernel
.long 0                        # load_end_addr: unused for an ELF kernel
.long 0                        # bss_end_addr: unused for an ELF kernel
.long 0                        # entry_addr: unused for an ELF kernel
.long 0                        # framebuffer mode type: linear graphics
.long 1024                     # requested framebuffer width
.long 768                      # requested framebuffer height
.long 32                       # requested framebuffer depth

# Reserve a stack for the initial thread.
.section .bss
.align 16
stack_bottom:
.skip 16384 # 16 KiB
stack_top:

# The kernel entry point.
.section .text
.global _start
.type _start, @function
_start:
	cli
	cld                         # The C ABI requires forward string operations.
	movl $stack_top, %esp
	xorl %ebp, %ebp

	# Multiboot supplies EAX = magic, EBX = info physical address. Save both
	# before any calls or scratch-register use. The i386 C ABI requires _init
	# and its callees to preserve ESI/EDI; EAX/ECX/EDX are caller-clobbered.
	movl %eax, %esi
	movl %ebx, %edi

	# i686 with an x87 FPU is required (no SSE). Preserve unrelated CR0 bits:
	# clear EM/TS so x87 can execute, set MP for WAIT/TS semantics and NE for
	# native #MF delivery. FNINIT discards inherited state without first
	# waiting on pending exceptions; reset control word is 0x037f.
	movl %cr0, %eax
	andl $0xfffffff3, %eax
	orl $0x22, %eax
	movl %eax, %cr0
	fninit

	# ESP is 16-byte aligned immediately before every boot-time C call.
	# Runtime initialization remains enabled and may use x87/string code.
	call _init

	# cdecl arguments, right to left; eight padding bytes retain alignment.
	subl $8, %esp
	pushl %edi
	pushl %esi
	call kernel_main
	addl $16, %esp

	# Hang if kernel_main unexpectedly returns.
	cli
1:	hlt
	jmp 1b
.size _start, . - _start
