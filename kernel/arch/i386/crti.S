.section .init
.global _init
.type _init, @function
_init:
	push %ebp
	movl %esp, %ebp
	/* Entry ESP is 12 mod 16; EBP push leaves 8. Align nested CRT calls. */
	subl $8, %esp
	/* gcc will nicely put the contents of crtbegin.o's .init section here. */

.section .fini
.global _fini
.type _fini, @function
_fini:
	push %ebp
	movl %esp, %ebp
	/* Match the _init call-site alignment contract. */
	subl $8, %esp
	/* gcc will nicely put the contents of crtbegin.o's .fini section here. */
