/* vtape: the two entries, the cycle counter and the small lock. No instruction of the firmware stands here.
 *
 * The loader writes a jump over the first eight bytes of the firmware's partition read (0x8d500688) and partition
 * write (0x8d500b88): (handle, byte offset, bytes, buffer on the stack). The jump lands here with the registers and
 * the stack as the caller left them. When the handle is the one a virtual tape stands behind (vt_handle), or when
 * nothing has looked yet (vt_handle is -2), the call goes to our C function, which has the same arguments and
 * answers as the firmware's does. Any other handle goes on into the firmware's function through the room: the
 * eight bytes the jump took the place of and a jump back, both put there by the loader.
 * At a function's first instruction R3 and P1 hold nothing a caller may rely on.
 */
.text
.align 2

.global vt_read_entry
.type vt_read_entry, STT_FUNC
vt_read_entry:
    P1.H = vt_handle;
    P1.L = vt_handle;
    R3 = [P1];
    CC = R0 == R3;
    IF CC JUMP 1f;
    R3 += 2;
    CC = R3 == 0;
    IF CC JUMP 1f;
    P1.H = vt_read_room;
    P1.L = vt_read_room;
    JUMP (P1);
1:  JUMP.L vt_read_c;
.size vt_read_entry, .-vt_read_entry

.global vt_write_entry
.type vt_write_entry, STT_FUNC
vt_write_entry:
    P1.H = vt_handle;
    P1.L = vt_handle;
    R3 = [P1];
    CC = R0 == R3;
    IF CC JUMP 1f;
    R3 += 2;
    CC = R3 == 0;
    IF CC JUMP 1f;
    P1.H = vt_write_room;
    P1.L = vt_write_room;
    JUMP (P1);
1:  JUMP.L vt_write_c;
.size vt_write_entry, .-vt_write_entry

/* At the tape list builder's last call (the loader puts a call to this in its place): the builder's own `select`, the
 * half word its frame holds at SP + 0x38 at that call, is kept in vt_list_sel, then on to vt_list_names with the call's
 * registers and stack as they are (the cursor on the stack at SP + 0xc). R3 and P1 are free at a call. */
.global vt_list_entry
.type vt_list_entry, STT_FUNC
vt_list_entry:
    R3 = W[SP + 0x38] (Z);
    P1.H = vt_list_sel;
    P1.L = vt_list_sel;
    [P1] = R3;
    JUMP.L vt_list_names;
.size vt_list_entry, .-vt_list_entry

/* In the tape list's key handler, state 1 (naming): the loader puts a call to this over the 8 bytes that put the key
 * (R6) into R1 and the entry (R5) into R0 and call TE's entry; we do the same two moves and go on to vt_entry_key,
 * which answers as TE's entry does, to the instruction after the 8 bytes (RETS as the call left it). */
.global vt_entry_stub
.type vt_entry_stub, STT_FUNC
vt_entry_stub:
    R1 = R6;
    R0 = R5;
    JUMP.L vt_entry_key;
.size vt_entry_stub, .-vt_entry_stub

/* The processor's cycle counter as 64 bits (the low word's read latches the high one). */
.global vt_cycles
.type vt_cycles, STT_FUNC
vt_cycles:
    R0 = CYCLES;
    R1 = CYCLES2;
    RTS;
.size vt_cycles, .-vt_cycles

/* The lock around a seek and its read or write: answers what the word held (0: it is ours now) and leaves it 1. */
.global vt_try_lock
.type vt_try_lock, STT_FUNC
vt_try_lock:
    P1.H = vt_io_busy;
    P1.L = vt_io_busy;
    CLI R1;
    R0 = [P1];
    R2 = 1;
    [P1] = R2;
    STI R1;
    RTS;
.size vt_try_lock, .-vt_try_lock

/* The same for the library's own lock (vtape 6): the start's first step may come from the main loop or from TE's tape
 * list on the key thread, whichever is first. */
.global vt_try_op
.type vt_try_op, STT_FUNC
vt_try_op:
    P1.H = vt_op_busy;
    P1.L = vt_op_busy;
    CLI R1;
    R0 = [P1];
    R2 = 1;
    [P1] = R2;
    STI R1;
    RTS;
.size vt_try_op, .-vt_try_op

.section .bss
.balign 4
.global vt_read_room
.type vt_read_room, STT_OBJECT
vt_read_room:
    .space 16
.size vt_read_room, .-vt_read_room
.global vt_write_room
.type vt_write_room, STT_OBJECT
vt_write_room:
    .space 16
.size vt_write_room, .-vt_write_room
.global vt_load_room
.type vt_load_room, STT_OBJECT
vt_load_room:
    .space 16
.size vt_load_room, .-vt_load_room
.global vt_delete_room
.type vt_delete_room, STT_OBJECT
vt_delete_room:
    .space 16
.size vt_delete_room, .-vt_delete_room
.global vt_io_busy
.type vt_io_busy, STT_OBJECT
vt_io_busy:
    .space 4
.size vt_io_busy, .-vt_io_busy
.global vt_op_busy
.type vt_op_busy, STT_OBJECT
vt_op_busy:
    .space 4
.size vt_op_busy, .-vt_op_busy
