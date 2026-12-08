/*
 * 64-bit ABI probes for the PS4 add-on shim.
 *
 * The add-on and the host are both x86-64/Orbis.  These two functions make
 * the width explicit and catch a wrong target/assembler mode in the host
 * test and in the console smoke test.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

.text

.globl ps4_shim_store_u64
.type ps4_shim_store_u64,@function
ps4_shim_store_u64:
	movq	%rsi, (%rdi)
	ret
.size ps4_shim_store_u64, .-ps4_shim_store_u64

.globl ps4_shim_load_u64
.type ps4_shim_load_u64,@function
ps4_shim_load_u64:
	movq	(%rdi), %rax
	ret
.size ps4_shim_load_u64, .-ps4_shim_load_u64

.section .note.GNU-stack,"",@progbits
