/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * relocate - common relocation function for AArch64 U-Boot
 *
 * (C) Copyright 2013
 * Albert ARIBAUD <albert.u.boot@aribaud.net>
 * David Feng <fenghua@phytium.com.cn>
 */

#include <asm-offsets.h>
#include <config.h>
#include <elf.h>
#include <linux/linkage.h>
#include <asm/macro.h>

/*
 * void relocate_code(addr_moni)
 *
 * This function relocates the monitor code.
 * x0 holds the destination address.
 */
ENTRY(relocate_code)

	/* ELDEN-PROBE R1 relocate_code entry */
	ldr	w10, =0xff20c0
	movz	x11, #0xfc80, lsl #16
	mov	x12, #0x80000
9:	str	w10, [x11], #4
	subs	x12, x12, #1
	b.ne	9b

	/* bars: 21 white blocks (stage id) */
	movz	x12, #0xfc80, lsl #16
	ldr	w13, =0x00ffffff
	mov	x14, #21
8:	mov	x15, #0x1000
7:	str	w13, [x12], #4
	subs	x15, x15, #1
	b.ne	7b
	movz	x15, #0x4000
	add	x12, x12, x15
	subs	x14, x14, #1
	b.ne	8b

	stp	x29, x30, [sp, #-32]!	/* create a stack frame */
	mov	x29, sp
	str	x0, [sp, #16]
	/*
	 * Copy u-boot from flash to RAM
	 */
	adrp	x1, __image_copy_start		/* x1 <- address bits [31:12] */
	add	x1, x1, :lo12:__image_copy_start/* x1 <- address bits [11:00] */
	subs	x9, x0, x1			/* x9 <- Run to copy offset */
	b.eq	relocate_done			/* skip relocation */
	/*
	 * Don't ldr x1, __image_copy_start here, since if the code is already
	 * running at an address other than it was linked to, that instruction
	 * will load the relocated value of __image_copy_start. To
	 * correctly apply relocations, we need to know the linked value.
	 *
	 * Linked &__image_copy_start, which we know was at
	 * CONFIG_TEXT_BASE, which is stored in _TEXT_BASE, as a non-
	 * relocated value, since it isn't a symbol reference.
	 */
	ldr	x1, _TEXT_BASE		/* x1 <- Linked &__image_copy_start */
	subs	x9, x0, x1		/* x9 <- Link to copy offset */

	adrp	x1, __image_copy_start		/* x1 <- address bits [31:12] */
	add	x1, x1, :lo12:__image_copy_start/* x1 <- address bits [11:00] */
	adrp	x2, __image_copy_end		/* x2 <- address bits [31:12] */
	add	x2, x2, :lo12:__image_copy_end	/* x2 <- address bits [11:00] */
copy_loop:
	ldp	x10, x11, [x1], #16	/* copy from source address [x1] */
	stp	x10, x11, [x0], #16	/* copy to   target address [x0] */
	cmp	x1, x2			/* until source end address [x2] */
	b.lo	copy_loop
	str	x0, [sp, #24]

	/* ELDEN-PROBE R2 after copy_loop */
	ldr	w10, =0xc0ff20
	movz	x11, #0xfc80, lsl #16
	mov	x12, #0x80000
9:	str	w10, [x11], #4
	subs	x12, x12, #1
	b.ne	9b

	/* bars: 22 white blocks (stage id) */
	movz	x12, #0xfc80, lsl #16
	ldr	w13, =0x00ffffff
	mov	x14, #22
8:	mov	x15, #0x1000
7:	str	w13, [x12], #4
	subs	x15, x15, #1
	b.ne	7b
	movz	x15, #0x4000
	add	x12, x12, x15
	subs	x14, x14, #1
	b.ne	8b


	/*
	 * Fix .rela.dyn relocations
	 */
	adrp	x2, __rel_dyn_start		/* x2 <- address bits [31:12] */
	add	x2, x2, :lo12:__rel_dyn_start	/* x2 <- address bits [11:00] */
	adrp	x3, __rel_dyn_end		/* x3 <- address bits [31:12] */
	add	x3, x3, :lo12:__rel_dyn_end	/* x3 <- address bits [11:00] */
fixloop:
	ldp	x0, x1, [x2], #16	/* (x0,x1) <- (SRC location, fixup) */
	ldr	x4, [x2], #8		/* x4 <- addend */
	and	x1, x1, #0xffffffff
	cmp	x1, #R_AARCH64_RELATIVE
	bne	fixnext

	/* relative fix: store addend plus offset at dest location */
	add	x0, x0, x9
	add	x4, x4, x9
	str	x4, [x0]
fixnext:
	cmp	x2, x3
	b.lo	fixloop

	/* ELDEN-PROBE R3 after fixloop */
	ldr	w10, =0x20c0ff
	movz	x11, #0xfc80, lsl #16
	mov	x12, #0x80000
9:	str	w10, [x11], #4
	subs	x12, x12, #1
	b.ne	9b

	/* bars: 23 white blocks (stage id) */
	movz	x12, #0xfc80, lsl #16
	ldr	w13, =0x00ffffff
	mov	x14, #23
8:	mov	x15, #0x1000
7:	str	w13, [x12], #4
	subs	x15, x15, #1
	b.ne	7b
	movz	x15, #0x4000
	add	x12, x12, x15
	subs	x14, x14, #1
	b.ne	8b

relocate_done:

	/* ELDEN-PROBE R4 relocate_done */
	ldr	w10, =0xff9000
	movz	x11, #0xfc80, lsl #16
	mov	x12, #0x80000
9:	str	w10, [x11], #4
	subs	x12, x12, #1
	b.ne	9b

	/* bars: 24 white blocks (stage id) */
	movz	x12, #0xfc80, lsl #16
	ldr	w13, =0x00ffffff
	mov	x14, #24
8:	mov	x15, #0x1000
7:	str	w13, [x12], #4
	subs	x15, x15, #1
	b.ne	7b
	movz	x15, #0x4000
	add	x12, x12, x15
	subs	x14, x14, #1
	b.ne	8b

	switch_el x1, 3f, 2f, 1f
	bl	hang
3:	mrs	x0, sctlr_el3
	b	0f
2:	mrs	x0, sctlr_el2
	b	0f
1:	mrs	x0, sctlr_el1
0:	tbz	w0, #2, 5f	/* skip flushing cache if disabled */
	tbz	w0, #12, 4f	/* skip invalidating i-cache if disabled */
	ic	iallu		/* i-cache invalidate all */
	isb	sy
4:	ldp	x0, x1, [sp, #16]
	bl	__asm_flush_dcache_range
	bl     __asm_flush_l3_dcache
5:	ldp	x29, x30, [sp],#32
	ret
ENDPROC(relocate_code)
