.section .init
	/* gcc will nicely put the contents of crtend.o's .init section here. */
	addl $8, %esp
	popl %ebp
	ret

.section .fini
	/* gcc will nicely put the contents of crtend.o's .fini section here. */
	addl $8, %esp
	popl %ebp
	ret
