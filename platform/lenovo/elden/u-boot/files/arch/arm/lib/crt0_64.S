/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * crt0 - C-runtime startup Code for AArch64 U-Boot
 *
 * (C) Copyright 2013
 * David Feng <fenghua@phytium.com.cn>
 *
 * (C) Copyright 2012
 * Albert ARIBAUD <albert.u.boot@aribaud.net>
 */

#include <config.h>
#include <asm-offsets.h>
#include <asm/macro.h>
#include <linux/linkage.h>
#include <system-constants.h>

/*
 * This file handles the target-independent stages of the U-Boot
 * start-up where a C runtime environment is needed. Its entry point
 * is _main and is branched into from the target's start.S file.
 *
 * _main execution sequence is:
 *
 * 1. Set up initial environment for calling board_init_f().
 *    This environment only provides a stack and a place to store
 *    the GD ('global data') structure, both located in some readily
 *    available RAM (SRAM, locked cache...). In this context, VARIABLE
 *    global data, initialized or not (BSS), are UNAVAILABLE; only
 *    CONSTANT initialized data are available. GD should be zeroed
 *    before board_init_f() is called.
 *
 * 2. Call board_init_f(). This function prepares the hardware for
 *    execution from system RAM (DRAM, DDR...) As system RAM may not
 *    be available yet, , board_init_f() must use the current GD to
 *    store any data which must be passed on to later stages. These
 *    data include the relocation destination, the future stack, and
 *    the future GD location.
 *
 * 3. Set up intermediate environment where the stack and GD are the
 *    ones allocated by board_init_f() in system RAM, but BSS and
 *    initialized non-const data are still not available.
 *
 * 4a.For U-Boot proper (not SPL), call relocate_code(). This function
 *    relocates U-Boot from its current location into the relocation
 *    destination computed by board_init_f().
 *
 * 4b.For SPL, board_init_f() just returns (to crt0). There is no
 *    code relocation in SPL.
 *
 * 5. Set up final environment for calling board_init_r(). This
 *    environment has BSS (initialized to 0), initialized non-const
 *    data (initialized to their intended value), and stack in system
 *    RAM (for SPL moving the stack and GD into RAM is optional - see
 *    CONFIG_SPL_STACK_R). GD has retained values set by board_init_f().
 *
 * TODO: For SPL, implement stack relocation on AArch64.
 *
 * 6. For U-Boot proper (not SPL), some CPUs have some work left to do
 *    at this point regarding memory, so call c_runtime_cpu_setup.
 *
 * 7. Branch to board_init_r().
 *
 * For more information see 'Board Initialisation Flow in README.
 */

ENTRY(_main)

	/* ELDEN-PROBE G _main entry: paint 2MB @0xfc800000 = 0x00ff8000 */
	movz	x9, #0xfc80, lsl #16
	ldr	w10, =0xff8000
	mov	x11, #0x80000
9:	str	w10, [x9], #4
	subs	x11, x11, #1
	b.ne	9b

	/* bars: 7 white blocks (stage id) */
	movz	x12, #0xfc80, lsl #16
	ldr	w13, =0x00ffffff
	mov	x14, #7
8:	mov	x15, #0x1000
7:	str	w13, [x12], #4
	subs	x15, x15, #1
	b.ne	7b
	movz	x15, #0x4000
	add	x12, x12, x15
	subs	x14, x14, #1
	b.ne	8b

/*
 * Set up initial C runtime environment and call board_init_f(0).
 */
#if CONFIG_IS_ENABLED(HAVE_INIT_STACK)
	ldr	x0, =CONFIG_VAL(STACK)
#elif defined(CONFIG_INIT_SP_RELATIVE)
#if CONFIG_POSITION_INDEPENDENT
	adrp	x0, __bss_start     /* x0 <- Runtime &__bss_start */
	add	x0, x0, #:lo12:__bss_start
#else
	adr	x0, __bss_start
#endif
	add	x0, x0, #CONFIG_SYS_INIT_SP_BSS_OFFSET
#else
	ldr	x0, =(SYS_INIT_SP_ADDR)
#endif
	bic	sp, x0, #0xf	/* 16-byte alignment for ABI compliance */

	/* ELDEN-PROBE G1 after sp set */
	ldr	w10, =0x800000ff
	movz	x9, #0xfc80, lsl #16
	mov	x11, #0x80000
9:	str	w10, [x9], #4
	subs	x11, x11, #1
	b.ne	9b

	/* bars: 8 white blocks (stage id) */
	movz	x12, #0xfc80, lsl #16
	ldr	w13, =0x00ffffff
	mov	x14, #8
8:	mov	x15, #0x1000
7:	str	w13, [x12], #4
	subs	x15, x15, #1
	b.ne	7b
	movz	x15, #0x4000
	add	x12, x12, x15
	subs	x14, x14, #1
	b.ne	8b

	mov	x0, sp
	bl	board_init_f_alloc_reserve
	mov	sp, x0

	/* ELDEN-PROBE G2 after alloc_reserve */
	ldr	w10, =0x8000ff
	movz	x9, #0xfc80, lsl #16
	mov	x11, #0x80000
9:	str	w10, [x9], #4
	subs	x11, x11, #1
	b.ne	9b

	/* bars: 9 white blocks (stage id) */
	movz	x12, #0xfc80, lsl #16
	ldr	w13, =0x00ffffff
	mov	x14, #9
8:	mov	x15, #0x1000
7:	str	w13, [x12], #4
	subs	x15, x15, #1
	b.ne	7b
	movz	x15, #0x4000
	add	x12, x12, x15
	subs	x14, x14, #1
	b.ne	8b

	/* set up gd here, outside any C code */
	mov	x18, x0
	bl	board_init_f_init_reserve

	/* ELDEN-PROBE G3 after init_reserve */
	ldr	w10, =0x40ff0080
	movz	x9, #0xfc80, lsl #16
	mov	x11, #0x80000
9:	str	w10, [x9], #4
	subs	x11, x11, #1
	b.ne	9b

	/* bars: 10 white blocks (stage id) */
	movz	x12, #0xfc80, lsl #16
	ldr	w13, =0x00ffffff
	mov	x14, #10
8:	mov	x15, #0x1000
7:	str	w13, [x12], #4
	subs	x15, x15, #1
	b.ne	7b
	movz	x15, #0x4000
	add	x12, x12, x15
	subs	x14, x14, #1
	b.ne	8b

#if defined(CONFIG_DEBUG_UART) && CONFIG_IS_ENABLED(SERIAL)
	bl	debug_uart_init
#endif

	mov	x0, #0
	bl	board_init_f

	/* ELDEN-PROBE H after board_init_f: paint 2MB @0xfc800000 = 0x8000ff00 */
	movz	x9, #0xfc80, lsl #16
	ldr	w10, =0x8000ff00
	mov	x11, #0x80000
9:	str	w10, [x9], #4
	subs	x11, x11, #1
	b.ne	9b

	/* bars: 11 white blocks (stage id) */
	movz	x12, #0xfc80, lsl #16
	ldr	w13, =0x00ffffff
	mov	x14, #11
8:	mov	x15, #0x1000
7:	str	w13, [x12], #4
	subs	x15, x15, #1
	b.ne	7b
	movz	x15, #0x4000
	add	x12, x12, x15
	subs	x14, x14, #1
	b.ne	8b



	/* ELDEN-PROBE HY: constant magenta 0x00ff00ff right after H.
	 * If this does not show, execution stops between H and HX. */
	ldr	w10, =0x00ff00ff
	movz	x11, #0xfc80, lsl #16
	mov	x12, #0x80000
9:	str	w10, [x11], #4
	subs	x12, x12, #1
	b.ne	9b

	/* bars: 12 white blocks (stage id) */
	movz	x12, #0xfc80, lsl #16
	ldr	w13, =0x00ffffff
	mov	x14, #12
8:	mov	x15, #0x1000
7:	str	w13, [x12], #4
	subs	x15, x15, #1
	b.ne	7b
	movz	x15, #0x4000
	add	x12, x12, x15
	subs	x14, x14, #1
	b.ne	8b

	/* ELDEN-PROBE HX: colour = ((x18 >> 8) & 0xffffff) | 0x800000
	 * the OR'd bit marks "HX really ran" so this cannot be confused
	 * with probe H's green (0x8000ff00 has R=0, this has R>=0x80) */
	lsr	x10, x18, #8
	lsl	w10, w10, #8
	lsr	w10, w10, #8
	orr	w10, w10, #0x800000
	movz	x11, #0xfc80, lsl #16
	mov	x12, #0x80000
9:	str	w10, [x11], #4
	subs	x12, x12, #1
	b.ne	9b

	/* bars: 13 white blocks (stage id) */
	movz	x12, #0xfc80, lsl #16
	ldr	w13, =0x00ffffff
	mov	x14, #13
8:	mov	x15, #0x1000
7:	str	w13, [x12], #4
	subs	x15, x15, #1
	b.ne	7b
	movz	x15, #0x4000
	add	x12, x12, x15
	subs	x14, x14, #1
	b.ne	8b

#if !defined(CONFIG_XPL_BUILD)
/*
 * Set up intermediate environment (new sp and gd) and call
 * relocate_code(addr_moni). Trick here is that we'll return
 * 'here' but relocated.
 */
	ldr	x0, [x18, #GD_START_ADDR_SP]	/* x0 <- gd->start_addr_sp */

	/* ELDEN-PROBE H0 after ldr start_addr_sp */
	ldr	w10, =0x80
	movz	x11, #0xfc80, lsl #16
	mov	x12, #0x80000
9:	str	w10, [x11], #4
	subs	x12, x12, #1
	b.ne	9b

	/* bars: 14 white blocks (stage id) */
	movz	x12, #0xfc80, lsl #16
	ldr	w13, =0x00ffffff
	mov	x14, #14
8:	mov	x15, #0x1000
7:	str	w13, [x12], #4
	subs	x15, x15, #1
	b.ne	7b
	movz	x15, #0x4000
	add	x12, x12, x15
	subs	x14, x14, #1
	b.ne	8b

	bic	sp, x0, #0xf	/* 16-byte alignment for ABI compliance */

	/* ELDEN-PROBE H1 after sp set: paint 2MB @0xfc800000 = 0x00ffff80 */
	ldr	w10, =0xffff80
	movz	x11, #0xfc80, lsl #16
	mov	x12, #0x80000
9:	str	w10, [x11], #4
	subs	x12, x12, #1
	b.ne	9b

	/* bars: 15 white blocks (stage id) */
	movz	x12, #0xfc80, lsl #16
	ldr	w13, =0x00ffffff
	mov	x14, #15
8:	mov	x15, #0x1000
7:	str	w13, [x12], #4
	subs	x15, x15, #1
	b.ne	7b
	movz	x15, #0x4000
	add	x12, x12, x15
	subs	x14, x14, #1
	b.ne	8b

	ldr	x18, [x18, #GD_NEW_GD]		/* x18 <- gd->new_gd */

	/* ELDEN-PROBE H2 after new_gd load: paint 2MB @0xfc800000 = 0x0080ffff */
	ldr	w10, =0x80ffff
	movz	x11, #0xfc80, lsl #16
	mov	x12, #0x80000
9:	str	w10, [x11], #4
	subs	x12, x12, #1
	b.ne	9b

	/* bars: 16 white blocks (stage id) */
	movz	x12, #0xfc80, lsl #16
	ldr	w13, =0x00ffffff
	mov	x14, #16
8:	mov	x15, #0x1000
7:	str	w13, [x12], #4
	subs	x15, x15, #1
	b.ne	7b
	movz	x15, #0x4000
	add	x12, x12, x15
	subs	x14, x14, #1
	b.ne	8b


	/* Skip relocation in case gd->gd_flags & GD_FLG_SKIP_RELOC */
	ldr	x0, [x18, #GD_FLAGS]		/* x0 <- gd->flags */
	tbnz	x0, 11, relocation_return	/* GD_FLG_SKIP_RELOC is bit 11 */

	/* ELDEN-PROBE H3 after flags check: paint 2MB @0xfc800000 = 0x00ff80ff */
	ldr	w10, =0xff80ff
	movz	x11, #0xfc80, lsl #16
	mov	x12, #0x80000
9:	str	w10, [x11], #4
	subs	x12, x12, #1
	b.ne	9b

	/* bars: 17 white blocks (stage id) */
	movz	x12, #0xfc80, lsl #16
	ldr	w13, =0x00ffffff
	mov	x14, #17
8:	mov	x15, #0x1000
7:	str	w13, [x12], #4
	subs	x15, x15, #1
	b.ne	7b
	movz	x15, #0x4000
	add	x12, x12, x15
	subs	x14, x14, #1
	b.ne	8b

	adr	lr, relocation_return
#if CONFIG_POSITION_INDEPENDENT
	/* Add in link-vs-runtime offset */
	adrp	x0, _start		/* x0 <- Runtime value of _start */
	add	x0, x0, #:lo12:_start
	ldr	x9, _TEXT_BASE		/* x9 <- Linked value of _start */
	sub	x9, x9, x0		/* x9 <- Run-vs-link offset */
	add	lr, lr, x9
#if defined(CONFIG_ENV_RELOC_GD_ENV_ADDR)
	ldr	x0, [x18, #GD_ENV_ADDR]	/* x0 <- gd->env_addr */
	add	x0, x0, x9
	str	x0, [x18, #GD_ENV_ADDR]
#endif
#endif
	/* Add in link-vs-relocation offset */
	ldr	x9, [x18, #GD_RELOC_OFF]	/* x9 <- gd->reloc_off */
	add	lr, lr, x9	/* new return address after relocation */
	ldr	x0, [x18, #GD_RELOCADDR]	/* x0 <- gd->relocaddr */

	/* ELDEN-PROBE H4 before b relocate_code: paint 2MB @0xfc800000 = 0x00ffc000 */
	ldr	w10, =0xffc000
	movz	x11, #0xfc80, lsl #16
	mov	x12, #0x80000
9:	str	w10, [x11], #4
	subs	x12, x12, #1
	b.ne	9b

	/* bars: 18 white blocks (stage id) */
	movz	x12, #0xfc80, lsl #16
	ldr	w13, =0x00ffffff
	mov	x14, #18
8:	mov	x15, #0x1000
7:	str	w13, [x12], #4
	subs	x15, x15, #1
	b.ne	7b
	movz	x15, #0x4000
	add	x12, x12, x15
	subs	x14, x14, #1
	b.ne	8b

	b	relocate_code

relocation_return:

	/* ELDEN-PROBE I relocation_return: paint 2MB @0xfc800000 = 0x00ff0080 */
	movz	x9, #0xfc80, lsl #16
	ldr	w10, =0xff0080
	mov	x11, #0x80000
9:	str	w10, [x9], #4
	subs	x11, x11, #1
	b.ne	9b

	/* bars: 19 white blocks (stage id) */
	movz	x12, #0xfc80, lsl #16
	ldr	w13, =0x00ffffff
	mov	x14, #19
8:	mov	x15, #0x1000
7:	str	w13, [x12], #4
	subs	x15, x15, #1
	b.ne	7b
	movz	x15, #0x4000
	add	x12, x12, x15
	subs	x14, x14, #1
	b.ne	8b

/*
 * Set up final (full) environment
 */
	bl	c_runtime_cpu_setup		/* still call old routine */
#endif /* !CONFIG_XPL_BUILD */
#if !defined(CONFIG_XPL_BUILD) || CONFIG_IS_ENABLED(FRAMEWORK)
#if defined(CONFIG_XPL_BUILD)
	bl	spl_relocate_stack_gd           /* may return NULL */
	/* set up gd here, outside any C code, if new stack is returned */
	cmp	x0, #0
	csel	x18, x0, x18, ne
	/*
	 * Perform 'sp = (x0 != NULL) ? x0 : sp' while working
	 * around the constraint that conditional moves can not
	 * have 'sp' as an operand
	 */
	mov	x1, sp
	cmp	x0, #0
	csel	x0, x0, x1, ne
	mov	sp, x0
#endif

/*
 * Clear BSS section
 */
	adrp	x0, __bss_start
	add	x0, x0, #:lo12:__bss_start
	adrp	x1, __bss_end
	add	x1, x1, #:lo12:__bss_end
clear_loop:
	str	xzr, [x0], #8
	cmp	x0, x1
	b.lo	clear_loop

	/* ELDEN-PROBE J before board_init_r: paint 2MB @0xfc800000 = 0x80ff0000 */
	movz	x9, #0xfc80, lsl #16
	ldr	w10, =0x80ff0000
	mov	x11, #0x80000
9:	str	w10, [x9], #4
	subs	x11, x11, #1
	b.ne	9b

	/* bars: 20 white blocks (stage id) */
	movz	x12, #0xfc80, lsl #16
	ldr	w13, =0x00ffffff
	mov	x14, #20
8:	mov	x15, #0x1000
7:	str	w13, [x12], #4
	subs	x15, x15, #1
	b.ne	7b
	movz	x15, #0x4000
	add	x12, x12, x15
	subs	x14, x14, #1
	b.ne	8b

	/* call board_init_r(gd_t *id, ulong dest_addr) */
	mov	x0, x18				/* gd_t */
	ldr	x1, [x18, #GD_RELOCADDR]	/* dest_addr */
	b	board_init_r			/* PC relative jump */

	/* NOTREACHED - board_init_r() does not return */
#endif

ENDPROC(_main)
