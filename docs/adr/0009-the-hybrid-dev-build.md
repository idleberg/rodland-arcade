# The hybrid dev build runs untranslated routines on Musashi

The dev build and the parity runner boot the original from reset on Musashi, over the port's own `mem`, and hand each translated routine to C by its address. The hybrid steps Musashi one instruction at a time from its own loop. It takes IRQ 2 itself, onto the supervisor stack, so a handler in C is entered like any other trapped address. The whole game runs from the start, and each routine is checked in context, against an untrapped Musashi in lockstep or against a reference dump. Musashi never ships: release is all C (ADR 0006). This supersedes ADR 0005's "Musashi is used only in tests".

We rejected the Amiga port's approach, stopping at the first untranslated call with the oracle as a separate tool. The top-down order along the master runs would then leave nothing runnable until boot was fully translated. Ticket 03's prototype showed the hybrid's costs. C runs in no time, so it needs cycle charges from the first routine (ADR 0008). C doesn't push or pop, so parity masks the dead stack below each stack pointer. It needs small board stubs: idle inputs, dropped ROM writes, and the sound echo.

Superseded in part by ADR 0011: the sound program runs on a second Musashi in place of the echo stub.

With episode 2 in C (ticket 44), only the test mode is still on Musashi. It calls none of the translated routines, so the hybrid now hands over only the reset and the three interrupts by address, and C calls everything else itself.
