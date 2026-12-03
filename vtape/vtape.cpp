// vtape 8: more tapes in TE's own tape list (README.md says what it does and how to use it).
//
// One of the eight tape slots is given a library of up to 16 more tapes. Tape 0 of the library is the slot's own
// tape, on its partition, as stock has it. Every other tape's audio is a file, user/pf/vtape/tNN.raw: the firmware's
// reads and writes of that slot's partition are answered from the file, at the same offsets (a chunk TE never wrote
// is a hole in the file and costs nothing). So a take lands in the tape's file as TE records it, and switching tapes
// is TE's own eject, the slot's three small files (document, map, 8 tracks' map) changed for the other tape's, and
// TE's load.
//
// TE's own tape list (shift + tape) shows the library as if TE's list had 24 slots: every tape keeps its row, as TE's
// eight keep theirs, from the first build after a start on: the slot's row is always the slot's own tape (the unit
// tape), and every other tape of the library is one more row under TE's eight, in the library's order (its slots 9 to
// 24), with a last row that says the disk's free room. The loaded tape is marked as TE marks it (the highlight on it
// when the list opens, LOAD dim) without moving. TE's keys do TE's things on them: LOAD puts a row's tape into the
// slot, NEW fills the first free row (a library tape when all eight slots are used), DELETE loads the tape TE's rule
// picks among the 24, NAME works on a row, CLONE (shift + the bottom key) copies a row's tape into the first free row
// as TE's own copy does (vtape 7), keeping the original's settings (vtape 8), and the length TE shows for the highlighted tape is the row's.
//
// Thirteen places of the firmware (profile.json): vtape 2's twelve and the tape list's hand-over of a key to its text
// entry, where the keybed types a tape's name (vt_entry_key). No page of its own: one popup, DISK FULL in TE's popup box, when the disk is too
// full for a write, a new tape or a copy, and NOT DELETED, NOT LOADED, NO NEW TAPE or NOT COPIED with the reason when
// one cannot be done.
#include "build_r6e_card.h"
#include "shelf_core.h"

typedef unsigned int u32;
typedef int i32;
typedef unsigned short u16;
typedef unsigned char u8;
typedef unsigned long long u64;

extern "C" const Op1fCard op1f_card_vtape OP1F_NAMED("op1f_card_vtape");
extern "C" u64 vt_cycles() asm("vt_cycles");
extern "C" u32 vt_try_lock() asm("vt_try_lock");
extern "C" volatile u32 vt_io_busy asm("vt_io_busy");
extern "C" u32 vt_try_op() asm("vt_try_op");
extern "C" volatile u32 vt_op_busy asm("vt_op_busy");
extern "C" u8 vt_read_room[] asm("vt_read_room");
extern "C" u8 vt_write_room[] asm("vt_write_room");
extern "C" u8 vt_load_room[] asm("vt_load_room");
extern "C" u8 vt_delete_room[] asm("vt_delete_room");
// The handle a virtual tape stands behind: -2 nothing has looked yet, -1 none, 0..15 the slot's partition.
extern "C" volatile i32 vt_handle asm("vt_handle");
volatile i32 vt_handle = -2;

// ---------------------------------------------------------------- the firmware (OS 1.7.3+0); os/tape.md and os/files.md have each
#define FW(type, addr) ((type)(addr##u))
typedef int (*IntFn)();
typedef void (*VoidFn)();
typedef void (*Void1Fn)(u32);
typedef void (*Void2Fn)(i32, i32);
typedef int (*Part6Fn)(int handle, u32 offset, u32 bytes, void* buffer, u32 a5, u32 a6);
typedef int (*FopenFn)(const char* path, const char* mode);
typedef int (*RwFn)(int fd, void* data, u32 bytes);
typedef int (*SeekFn)(int fd, u32 low, u32 high, int from);
typedef int (*Int1Fn)(int);
typedef void (*RenameFn)(const char* from, const char* to);
typedef int (*PathFn)(const char* path);
typedef long long (*FreeFn)(const char* path);
#define TE_MAIN_THIRD FW(VoidFn, 0x8d502310)         // the call that stands at our place in the main loop
#define TE_TAPE_INDEX FW(IntFn, 0x8fc219a8)          // the mounted tape 0..7, -1 none
#define TE_MAP_FLUSH FW(VoidFn, 0x8fc230f4)          // the map file saved now if dirty
#define TE_EJECT FW(VoidFn, 0x8c0d6c30)              // the tape list's eject of the mounted tape
#define TE_SLEEP FW(Void1Fn, 0x8c051478)             // the task sleeps this many ticks
#define TE_FOPEN FW(FopenFn, 0x8fc22180)             // the tape code's open: yaffs's own descriptor, < 0 failed
#define TE_RENAME FW(RenameFn, 0x8fc222f4)
#define Y_READ FW(RwFn, 0x8c0a4fc0)                  // yaffs_read (fd, buffer, bytes)
#define Y_WRITE FW(RwFn, 0x8c0a5204)                 // yaffs_write (fd, buffer, bytes)
#define Y_LSEEK FW(SeekFn, 0x8c0a3630)               // yaffs_lseek (fd, low, high, from)
#define Y_CLOSE FW(Int1Fn, 0x8c0a4d2c)
#define Y_FLUSH FW(Int1Fn, 0x8c0a3620)               // yaffs_flush (fd): what yaffs still holds of the file goes to the card
#define TE_FILE_SIZE FW(PathFn, 0x8c051f9c)          // -1 no file, no log line
#define TE_FILE_REMOVE FW(PathFn, 0x8fcbefb4)
#define TE_FREE_SPACE FW(FreeFn, 0x8c0a4730)
// TE's own text object, as the tape list's functions take one (the shelf's note: 28 bytes, a word of its own first)
struct TeText { u32 own; union { char in[16]; const char* at; }; u32 size, room; };
typedef void (*SetLabelFn)(int tape, const TeText* label);
#define TE_SET_LABEL FW(SetLabelFn, 0x8d4fca4c)
// the tape list's controller (tape_browser_controller.cpp); `list` is its object
typedef int (*RowFn)(void* list);
typedef void (*List2Fn)(void* list, int a);
typedef void (*NamesFn)(void* view, void* rows, void* names, int cursor);
typedef void (*Dur3Fn)(u32 value, u32 r1, u32 r2);
typedef void (*NameOutFn)(TeText* out);
typedef void* (*NewFn)(u32 bytes);
typedef void (*FreeMemFn)(void* p);
typedef u32 (*F1Fn)(i32);
typedef u32 (*F2Fn)(u32, u32);
#define TE_LOAD_TAPE ((Void2Fn)(void*)vt_load_room)  // the tape list's load(tape, fresh), behind our entry
#define TE_LIST_ROW FW(RowFn, 0x8c0d6dce)            // the tape number of the highlighted row, -1 none
#define TE_LIST_BUILD FW(List2Fn, 0x8c0d719c)        // (list, 1: put the highlight on the loaded tape)
#define TE_LIST_STATE FW(List2Fn, 0x8c0d6d92)        // (list, 0 the list, 1 naming, 2 the delete question)
#define TE_NO_LABEL FW(Int1Fn, 0x8d4fcb90)           // (slot 0..7): 0 when the slot has a label (a tape), not 0 when none
#define TE_SLOT_TYPE FW(Int1Fn, 0x8d4f2bf0)          // (slot 0..7): the slot's tape type
#define TE_LABEL_EMPTY FW(Void1Fn, 0x8d4fcb38)       // (slot 0..7): the slot's label made TE's empty text, as TE's delete does
typedef void (*ListFn)(void* list);
#define TE_NEW_KEY FW(ListFn, 0x8c0d79cc)            // the list's NEW (list): what TE's delete runs when no tape is left to load
#define TE_LIST_BAR FW(ListFn, 0x8c0d6e88)           // the highlighted row's length worked out again and handed to the screen (the red bar)
#define TE_FREE_SLOT FW(IntFn, 0x8d4fcc6c)           // the first slot with no label, -1 none
#define TE_STORE_OPEN FW(Int1Fn, 0x8f01e71c)         // the tape store opened for a tape (its map read)
#define TE_VIEW_NAMES FW(NamesFn, 0x8fc86068)        // the list's rows and names handed to its screen
#define TE_VIEW_DUR FW(Dur3Fn, 0x8fc84d18)           // the highlighted tape's length, a float: seconds / 360
#define TE_NEW_NAME FW(NameOutFn, 0x8c0d7908)        // TE's name for a new tape (the date and a number), made into `out`
#define TE_MODE FW(Void1Fn, 0x8c0bce20)              // the mode switch: 2 tape
#define TE_NEW FW(NewFn, 0x8d4e63bc)                 // the allocator TE's vectors and texts use
#define TE_FREE FW(FreeMemFn, 0x8d4e63cc)
#define ROM_I2F FW(F1Fn, 0x04021854)
#define ROM_FDIV FW(F2Fn, 0x040219e4)
// TE's CLONE (vtape 7): what TE's copy of a tape calls around its clone, called the same way for a copy of ours
typedef void* (*AllocAFn)(u32 alignment, u32 bytes);
typedef void (*CopyNameFn)(TeText* out, const TeText* in);
typedef u32 (*U0Fn)();
typedef void (*StateFn)(u32 screen, u32 state);
#define TE_OPEN_PART FW(PathFn, 0x8d501008)          // a partition opened by name: its handle, -1 none
#define TE_CLOSE_PART FW(Void1Fn, 0x8d500438)
#define TE_ALLOC_A FW(AllocAFn, 0x8d4e4324)          // the heap block TE's clone copies through (0x200, 128 KiB); 0 none
#define TE_FREE_A FW(FreeMemFn, 0x8d4e43a4)
#define TE_COPY_NAME FW(CopyNameFn, 0x8c0d7cec)      // TE's name for a copy: (out, the original's name)
#define TE_STOP FW(VoidFn, 0x8c0c3414)               // the tape stopped, as TE's copy does first
#define TE_LIST_SCREEN FW(U0Fn, 0x8fc85340)          // what TE's copy hands the state below
#define TE_SCREEN_STATE FW(StateFn, 0x8fc84f6c)      // (that, 4) while TE copies, (that, 0) after
#define TE_PROGRESS FW(Void1Fn, 0x8c0d6a1c)          // TE's copy's progress (a fraction, a float's bits): the bar, a tick's sleep

enum : u32 {
    A_SLOTS = 0x84c68ae8u,         // 24 cache slot records of 28 bytes
    A_CURSOR = 0x848cff98u,        // the chunk allocator's next-fit cursor
    A_PARTS = 0x84020c4cu,         // the partition table: 16 entries of 20 bytes, the name's address first
    A_TEXT_OWN = 0x8491bfe8u       // the word TE's texts carry first
};
#define R8(a) (*(volatile u8*)(a))
#define R32(a) (*(volatile u32*)(a))
#define RI(a) (*(volatile i32*)(a))

// ---------------------------------------------------------------- the library's small files
enum { LIB_MOST = 16, LABEL = 16, ROW_BASE = 8, ROW_INFO = 99 };
enum : u32 { CUR_MAGIC = 0x43545656u, LIB_MAGIC = 0x324c5456u, SW_MAGIC = 0x53545656u, ARM_MAGIC = 0x41545656u, FB_MAGIC = 0x46545656u };
struct Cur { u32 magic, slot, cur, sum; };                                // which tape of the library the slot holds
struct Sw { u32 magic, from, to, fresh, tries, sum; };                    // a switch that has begun
struct Arm { u32 magic, tries; };                                         // starts that have not reached the main loop's rest
struct Fb { u32 magic, tape, why; };                                      // a start went back to the slot's own tape
struct LibE { u8 used, type, strikes, spare; u16 secs, seq; char label[LABEL]; };   // seq: the order the tapes were made (vtape 2 to 5 listed by it; kept for them)
struct Lib { u32 magic; LibE e[LIB_MOST + 1]; u32 sum; };
static const char P_CUR[] = "user/pf/vtape/cur.bin", P_CUR_T[] = "user/pf/vtape/cur.tmp", P_LIB[] = "user/pf/vtape/lib.bin",
                  P_LIB_T[] = "user/pf/vtape/lib.tmp", P_SW[] = "user/pf/vtape/sw.bin", P_SW_T[] = "user/pf/vtape/sw.tmp",
                  P_ARM[] = "user/pf/vtape/arm.bin", P_BAD[] = "user/pf/vtape/sw.bad", P_COPY_T[] = "user/pf/vtape/copy.tmp",
                  P_FB[] = "user/pf/vtape/fb.bin", P_INDEX[] = "user/tape_index.json", P_TEMPLATE[] = "content/tape01/tape.json",
                  P_CP[] = "user/pf/vtape/cp.bin", P_CP_T[] = "user/pf/vtape/cp.tmp";
enum : u32 { CP_MAGIC = 0x50435656u };
struct Cp { u32 magic, kind, num, sum; };                                 // a copy that has begun: where it goes
static u32 sum_of(const void* data, u32 bytes) {                          // needs no table: the hooks may run before any memory is given
    const u8* p = (const u8*)data; u32 s = 0x9e3779b9u;
    for (u32 i = 0; i < bytes; ++i) s = ((s << 5) | (s >> 27)) ^ (p[i] + 0x7f4a7c15u + i);
    return s;
}
static u32 put(char* o, u32 at, const char* s) { while (*s) o[at++] = *s++; o[at] = 0; return at; }
static u32 put_n(char* o, u32 at, u32 v) { at += sc_put_number(o + at, (i32)v); o[at] = 0; return at; }
static u32 put_2(char* o, u32 at, u32 v) { o[at++] = (char)('0' + sc_div10(v)); o[at++] = (char)('0' + (v - 10u * sc_div10(v))); o[at] = 0; return at; }
static void path_lib(char* o, int n, const char* tail) { u32 at = put(o, 0, "user/pf/vtape/t"); at = put_2(o, at, (u32)n); put(o, at, tail); }
static void path_tape(char* o, int tape, const char* tail) { u32 at = put(o, 0, "user/tape"); at = put_2(o, at, (u32)tape + 1u); put(o, at, tail); }
static int file_get(const char* path, void* buf, u32 room) {             // the whole file: its bytes, -1 none, too large or short
    const int size = TE_FILE_SIZE(path);
    if (size < 0 || (u32)size > room) return -1;
    const int f = TE_FOPEN(path, "rb");
    if (f < 0) return -1;
    const int got = size ? Y_READ(f, buf, (u32)size) : 0;
    Y_CLOSE(f);
    return got == size ? size : -1;
}
static int file_put(const char* path, const void* data, u32 n) {
    const int f = TE_FOPEN(path, "w+b");
    if (f < 0) return 0;
    const int w = n ? Y_WRITE(f, (void*)data, n) : 0;
    Y_CLOSE(f);
    return w == (int)n;
}
static int file_put_by(const char* tmp, const char* path, const void* data, u32 n) {   // a spare name, then renamed over
    if (!file_put(tmp, data, n)) { TE_FILE_REMOVE(tmp); return 0; }
    TE_RENAME(tmp, path);
    return TE_FILE_SIZE(path) == (int)n;
}

// ---------------------------------------------------------------- what the hooks and the service share
static i32 g_fd = -1;                    // the open file of the tape in the slot, -1 none
static i32 g_cur, g_slot = -1, g_part = -1;   // the library's tape in the slot (0: its own partition); the slot; its partition's handle
static volatile u32 g_inert;             // 1: the way back itself did not end twice: nothing of ours is done any more
static volatile u32 g_fell;              // not 0: this start went back to the slot's own tape (1 a start before did not end, 2 no audio file)
static volatile u32 g_free_kib = 0xffffffffu, g_room_refused, g_writes;   // g_writes counts the writes to the file
// Below this much free room a write to a tape file is refused. Measured (virtual-tapes-v0.md, the nearly full card):
// down to 27 MiB free a file's reads and writes take what they always take; from about 25 MiB yaffs's clean-up runs
// inside the writes (a write up to 277 ms, a read up to 1 s late, the display at 7 to 17 frames a second).
enum : u32 { HARD_FLOOR_KIB = 64u * 1024u };
static u32 t256(u64 d) { const u32 lo = (u32)d, hi = (u32)(d >> 32); return (hi << 24) | (lo >> 8); }   // cycles / 256: 0.64 us at 400 MHz
static void lock() { while (vt_try_lock()) TE_SLEEP(1u); }
static void unlock() { vt_io_busy = 0; }
struct Ev { u32 code, v[8]; };
enum { EVS = 64 };
static Ev g_ev[EVS];
static volatile u32 g_ev_in, g_ev_out;
static void ev(u32 code, u32 a = 0, u32 b = 0, u32 c = 0, u32 d = 0, u32 e = 0, u32 f = 0, u32 g = 0, u32 h = 0) {
    const u32 in = g_ev_in;
    if (in - g_ev_out >= EVS) return;
    Ev& x = g_ev[in % EVS];
    x.code = code; x.v[0] = a; x.v[1] = b; x.v[2] = c; x.v[3] = d; x.v[4] = e; x.v[5] = f; x.v[6] = g; x.v[7] = h;
    g_ev_in = in + 1;
}

static int find_part(int slot) {                                          // the partition table's entry named tapeNN.raw
    char want[16]; u32 at = put(want, 0, "tape"); at = put_2(want, at, (u32)slot + 1u); put(want, at, ".raw");
    for (int i = 0; i < 16; ++i) {
        const char* name = *(const char* volatile*)(A_PARTS + 20u * (u32)i);
        if (!name) continue;
        int same = 1; for (u32 k = 0; k < 16u; ++k) { if (name[k] != want[k]) { same = 0; break; } if (!want[k]) break; }
        if (same) return i;
    }
    return -1;
}
static int cur_write(int slot, int cur) { Cur c; c.magic = CUR_MAGIC; c.slot = (u32)slot; c.cur = (u32)cur; c.sum = sum_of(&c, sizeof c - 4u); return file_put_by(P_CUR_T, P_CUR, &c, sizeof c); }
// The way back to the slot's own tape, for a start: renames only, no working memory (the base has given none yet),
// and it may be cut and done again at any step. While a library tape is in the slot, the unit tape's three small
// files wait in the library as t00.json, t00.map and t00.ext (an empty t00.ext: the unit's tape has none). Each goes
// back to the slot; what the slot held goes to the library tape's own names first, unless a switch was under way
// (then the slot's files are a copy of files the library still has). The document goes last: while t00.json is
// there the way back is not done.
static void way_back(u32 why) {
    Fb f; f.magic = FB_MAGIC; f.tape = (u32)g_cur; f.why = why;
    file_put(P_FB, &f, sizeof f);
    const int keep = g_cur > 0 && TE_FILE_SIZE(P_SW) < 0;
    static const char* const lib_tail[3] = { ".map", ".ext", ".json" };
    static const char* const tape_tail[3] = { "_map.bin", "_ext.bin", ".json" };
    char a[40], b[40], c[40];
    for (int k = 0; k < 3; ++k) {
        path_lib(a, 0, lib_tail[k]); path_tape(b, g_slot, tape_tail[k]); path_lib(c, g_cur, lib_tail[k]);
        const int s0 = TE_FILE_SIZE(a);
        if (s0 < 0) continue;
        if (keep && TE_FILE_SIZE(b) >= 0) TE_RENAME(b, c);
        if (k == 1 && s0 == 0) { if (TE_FILE_SIZE(b) >= 0) TE_FILE_REMOVE(b); TE_FILE_REMOVE(a); }
        else TE_RENAME(a, b);
    }
    cur_write(g_slot, 0);
    if (TE_FILE_SIZE(P_SW) >= 0) TE_FILE_REMOVE(P_SW);
    if (g_fd >= 0) { Y_CLOSE(g_fd); g_fd = -1; }
    g_cur = 0; g_fell = why;
}
// The first look, from whichever comes first: the start's opening of the tape, a read or write of any partition, or
// the main loop. With a library tape in the slot (or a switch a power cut caught) the start is counted in arm.bin
// before anything else is done, and the count is taken away when the main loop has run for some seconds. A start that
// finds the count at 1 goes back to the slot's own tape (the start before did not get that far: whatever stopped it,
// TE's load of the library tape included, is not tried again). A start that finds it at 2 while the slot still holds a
// library tape does nothing at all: the way back itself did not end.
static void first_look() {
    lock();
    if (vt_handle == -2) {
        i32 h = -1;
        Cur c;
        if (TE_FILE_SIZE(P_CUR) == (int)sizeof c && file_get(P_CUR, &c, sizeof c) == (int)sizeof c && c.magic == CUR_MAGIC
            && c.sum == sum_of(&c, sizeof c - 4u) && c.slot < 8u && c.cur <= (u32)LIB_MOST) {
            g_slot = (i32)c.slot; g_cur = (i32)c.cur; g_part = find_part(g_slot);
            if (c.cur > 0u || TE_FILE_SIZE(P_SW) >= 0) {
                Arm a; u32 tries = 0;
                if (file_get(P_ARM, &a, sizeof a) == (int)sizeof a && a.magic == ARM_MAGIC) tries = a.tries;
                if (tries >= 2u || g_part < 0) g_inert = 1;
                else {
                    a.magic = ARM_MAGIC; a.tries = tries + 1u; file_put(P_ARM, &a, sizeof a);
                    if (tries >= 1u) way_back(1u);
                    else if (g_cur > 0) {
                        char p[40]; path_lib(p, g_cur, ".raw");
                        g_fd = TE_FILE_SIZE(p) >= 0 ? TE_FOPEN(p, "r+b") : -1;
                        if (g_fd < 0) way_back(2u); else h = g_part;      // from here the slot's partition is never touched for this tape
                    }
                }
                ev(5, tries, g_fell, g_inert, (u32)g_cur, (u32)g_fd);
            }
        }
        vt_handle = h;
    }
    unlock();
}
extern "C" int vt_read_c(int h, u32 off, u32 bytes, void* buf, u32 a5, u32 a6) asm("vt_read_c");
extern "C" int vt_read_c(int h, u32 off, u32 bytes, void* buf, u32 a5, u32 a6) {
    if (vt_handle == -2) first_look();
    if (h != vt_handle) return ((Part6Fn)(void*)vt_read_room)(h, off, bytes, buf, a5, a6);
    if (g_fd < 0) return -1;
    lock();
    Y_LSEEK(g_fd, off, 0, 0);
    int got = Y_READ(g_fd, buf, bytes);
    unlock();
    if (got < 0) return -1;
    for (u32 i = (u32)got; i < bytes; ++i) ((volatile u8*)buf)[i] = 0;    // behind the file's end: nothing was ever written there
    return (int)bytes;
}
extern "C" int vt_write_c(int h, u32 off, u32 bytes, void* buf, u32 a5, u32 a6) asm("vt_write_c");
extern "C" int vt_write_c(int h, u32 off, u32 bytes, void* buf, u32 a5, u32 a6) {
    if (vt_handle == -2) first_look();
    if (h != vt_handle) return ((Part6Fn)(void*)vt_write_room)(h, off, bytes, buf, a5, a6);
    if (g_fd < 0) return -1;
    if (g_free_kib < HARD_FLOOR_KIB) { g_room_refused = g_room_refused + 1; return -1; }
    lock();
    Y_LSEEK(g_fd, off, 0, 0);
    const int w = Y_WRITE(g_fd, buf, bytes);
    unlock();
    g_writes = g_writes + 1;
    return w == (int)bytes ? (int)bytes : -1;
}
// At the start's opening of the tape store (the first thing the start does with a tape, before its map and its
// document are read): the first look, with its count and its way back, then TE's call as it was.
extern "C" int vt_boot_open(int tape) OP1F_NAMED("vt_boot_open");
extern "C" int vt_boot_open(int tape) {
    if (vt_handle == -2) first_look();
    return TE_STORE_OPEN(tape);
}

// ---------------------------------------------------------------- working memory
enum : u32 { M_BUF = 0, M_BYTES = 72u * 1024u };
static u8* mem() { return (u8*)op1f_memory(&op1f_card_vtape, 0); }
#define B_BUF (mem() + M_BUF)

// ---------------------------------------------------------------- the service: the main loop's alone
enum { OP_NONE, OP_NEW, OP_LOAD, OP_DELETE, OP_COPY };
enum { R_OK, R_DISK, R_NO_TAPE, R_ROOM, R_FULL, R_IO, R_OTHER_SLOT, R_EMPTY, R_INERT, R_BAD_DOC, R_NOT_YET, R_THREAD, R_BIG, R_COUNT };
static Lib g_lib;
static volatile u32 g_booted, g_recovered, g_disk, g_passes, g_popup, g_armed = 1;
static volatile u32 g_t_switch;                                           // the last switch, cycles / 256
static void* volatile g_list;                                             // TE's tape list's object, once it has built its rows

static u32 floor_kib() { const int o = op1f_option(&op1f_card_vtape, 0); return o == 1 ? 512u * 1024u : o == 2 ? 100u * 1024u : 1024u * 1024u; }
static u32 free_kib() {
    const u64 v = (u64)TE_FREE_SPACE("/yaffs2");
    const u32 lo = (u32)v, hi = (u32)(v >> 32);
    if (hi & 0x80000000u) return 0u;                                      // not known is no room
    return hi >= 0x400u ? 0xfffffffeu : (hi << 22) | (lo >> 10);
}
// TE's key handlers (LOAD, NEW, DELETE, NAME) run on the key thread, not in the main loop: TE's own eject and load run
// there, and so does everything of ours that changes the library. The main loop's step only looks, flushes and counts.
static int lib_write() { g_lib.magic = LIB_MAGIC; g_lib.sum = sum_of(&g_lib, sizeof g_lib - 4u); return file_put_by(P_LIB_T, P_LIB, &g_lib, sizeof g_lib); }
static int copy_file(const char* from, const char* to) {                  // a small file, whole, through a spare name
    const int n = file_get(from, B_BUF, M_BYTES);
    return n >= 0 && file_put_by(P_COPY_T, to, B_BUF, (u32)n);
}
// A tape's document as text: the number behind a key's first use, and the largest behind every use.
static int doc_number(const char* js, int n, const char* key, int every, i32* out) {
    int found = 0; i32 most = 0;
    for (int i = 0; i < n; ++i) {
        int k = 0; while (key[k] && i + k < n && js[i + k] == key[k]) ++k;
        if (key[k]) continue;
        int at = i + k;
        while (at < n && (js[at] == ' ' || js[at] == ':' || js[at] == '\t')) ++at;
        int neg = 0; if (at < n && js[at] == '-') { neg = 1; ++at; }
        if (at >= n || js[at] < '0' || js[at] > '9') continue;
        i32 v = 0; while (at < n && js[at] >= '0' && js[at] <= '9' && v < 100000000) { v = v * 10 + (js[at] - '0'); ++at; }
        if (neg) v = -v;
        if (!found || v > most) most = v;
        found = 1;
        if (!every) break;
    }
    *out = most;
    return found;
}
// TE loads a tape whose document names no tape type it knows and stops in the tape screen's draw (seen: type -1).
static int doc_ok(const char* js, int n) { i32 t; return n > 2 && js[0] == '{' && doc_number(js, n, "\"tape_type\"", 0, &t) && t >= 0 && t <= 3; }
static u32 doc_seconds(const char* js, int n) {
    i32 stop = 0; doc_number(js, n, "\"stop\"", 1, &stop);
    u32 s = 0; while (stop >= 44100 && s < 360u) { stop -= 44100; ++s; }
    return s;
}
// The slot's three small files to or from the library's tape n. A tape with no file of tracks 5 to 8 has an empty one
// in the library (the way back of a start tells "none" from "not put back yet" by it).
static int docs_out(int slot, int n) {
    char a[40], b[40];
    path_tape(a, slot, ".json"); path_lib(b, n, ".json");
    const int js = file_get(a, B_BUF, M_BYTES);
    if (js < 0) return 0;
    g_lib.e[n].secs = (u16)doc_seconds((const char*)B_BUF, js);
    { i32 t = 0; if (doc_number((const char*)B_BUF, js, "\"tape_type\"", 0, &t) && t >= 0 && t <= 3) g_lib.e[n].type = (u8)t; }
    if (!file_put_by(P_COPY_T, b, B_BUF, (u32)js)) return 0;
    path_tape(a, slot, "_map.bin"); path_lib(b, n, ".map"); if (!copy_file(a, b)) return 0;
    path_tape(a, slot, "_ext.bin"); path_lib(b, n, ".ext");
    if (TE_FILE_SIZE(a) >= 0) return copy_file(a, b);
    return file_put_by(P_COPY_T, b, B_BUF, 0);
}
static int docs_in(int slot, int n) {
    char a[40], b[40];
    path_lib(a, n, ".json");
    const int js = file_get(a, B_BUF, M_BYTES);
    if (js < 0) return 0;
    if (!doc_ok((const char*)B_BUF, js)) return -1;
    path_lib(a, n, ".map"); path_tape(b, slot, "_map.bin"); if (!copy_file(a, b)) return 0;
    path_lib(a, n, ".json"); path_tape(b, slot, ".json"); if (!copy_file(a, b)) return 0;
    path_lib(a, n, ".ext"); path_tape(b, slot, "_ext.bin");
    if (TE_FILE_SIZE(a) > 0) return copy_file(a, b);
    if (TE_FILE_SIZE(b) >= 0) TE_FILE_REMOVE(b);
    return 1;
}
static void point_at(int n) {                                             // the slot's reads and writes go to the library's tape n from here
    lock();
    if (g_fd >= 0) { Y_CLOSE(g_fd); g_fd = -1; }
    if (n > 0) { char p[40]; path_lib(p, n, ".raw"); g_fd = TE_FOPEN(p, "r+b"); }
    g_cur = n;
    vt_handle = n > 0 ? g_part : -1;
    unlock();
}
static void text_of(TeText* tx, const char* label) {
    u32 n = 0;
    while (label[n] && n < 15u) ++n;
    tx->own = R32(A_TEXT_OWN);
    for (u32 i = 0; i < 16u; ++i) tx->in[i] = i < n ? label[i] : 0;
    tx->room = 15u; tx->size = n;
}
static void label_set(int slot, const char* label) {
    TeText tx; text_of(&tx, label);
    if (tx.size) TE_SET_LABEL(slot, &tx);
}
static void label_take(char* out, const TeText* tx) {                     // TE's text into a label of ours: 15 letters at most
    const char* s = tx->room >= 16u ? tx->at : tx->in;
    u32 n = tx->size < 15u ? tx->size : 15u;
    for (u32 i = 0; i < (u32)LABEL; ++i) out[i] = i < n ? s[i] : 0;
}
// A tape of the library made empty, as TE's NEW makes one: TE's own template of a document with the type, a map that
// names nothing, an empty file of tracks 5 to 8. The document first: while it is there and the map is not yet the
// empty one, the tape is only a tape with room taken that nothing uses (what TE's own delete leaves on a partition).
static int blank_docs(int n, u32 type) {
    char p[40];
    if (type > 3u) type = 0;
    {   // TE's template names no tape type (-1): TE's own NEW gives it one before the load.
        char* js = (char*)B_BUF; const int is = file_get(P_TEMPLATE, js, 4096u);
        static const char key[] = "\"tape_type\"";
        int at = -1;
        for (int i = 0; is > 0 && at < 0 && i + (int)sizeof key < is; ++i) { int k = 0; while (key[k] && js[i + k] == key[k]) ++k; if (!key[k]) at = i + k; }
        while (at >= 0 && at < is && (js[at] == ' ' || js[at] == ':' || js[at] == '\t')) ++at;
        if (at < 0 || at + 1 >= is || js[at] != '-' || js[at + 1] != '1') return 0;
        js[at] = ' '; js[at + 1] = (char)('0' + type); path_lib(p, n, ".json");
        if (!file_put_by(P_COPY_T, p, js, (u32)is)) return 0;
    }
    u8* m = B_BUF; m[0] = 'M'; m[1] = 'B'; m[2] = 1; m[3] = 0;
    for (u32 i = 4; i < (u32)SC_MAP_FILE; ++i) m[i] = 0xff;
    path_lib(p, n, ".map"); if (!file_put_by(P_COPY_T, p, m, (u32)SC_MAP_FILE)) return 0;
    path_lib(p, n, ".ext"); return file_put_by(P_COPY_T, p, m, 0);
}
// TE's own name for a new tape (the date and a number); the number raised while the library has that name.
static int label_used(const char* l);
static void fresh_label(char* l) {
    TeText tx; tx.own = 0; tx.size = 0; tx.room = 15u; tx.in[0] = 0;
    TE_NEW_NAME(&tx);
    label_take(l, &tx);
    if (tx.room >= 16u) TE_FREE((void*)tx.at);
    u32 len = 0; while (l[len]) ++len;
    if (len < 2u) l[0] = 0;                                               // none given: the caller names it
    else for (int tries = 0; tries < 99 && label_used(l); ++tries) {
        if (l[len - 1] >= '0' && l[len - 1] < '9') l[len - 1]++;
        else if (l[len - 2] >= '0' && l[len - 2] < '9') { l[len - 1] = '0'; l[len - 2]++; }
        else break;
    }
}
// The slot's own tape is there while TE's index gives the slot a name. TE's delete changes the name to TE's empty
// text, "(empty)", and nothing else (seen: user/tape_index.json after TE's delete; the factory index has it on every
// row). Asked only while the slot's own tape is in the slot. An index that cannot be read counts as a name.
static int own_named(int slot) {
    char* js = (char*)B_BUF; const int is = file_get(P_INDEX, js, 8192u); char l[SC_LABEL];
    if (is <= 0 || !sc_label_get(js, (u32)is, slot, l)) return 1;
    static const char none[] = "(empty)";
    int same = 1; for (u32 k = 0; k < sizeof none; ++k) if (l[k] != none[k]) { same = 0; break; }
    return l[0] != 0 && !same;
}
// The switch, in one pass of the main loop: TE's own eject (it stops the tape and writes what it still held), the
// slot's small files changed, the open file changed, TE's own load. `again`: a start does it once more after a power
// cut (the slot's files are then nobody's: nothing is kept of them); it loads only when the slot was mounted.
// `load` 0 (vtape 6): no load at the end, the caller loads another slot (a delete of the library's tape in the slot,
// when the tape TE's list of 24 loads next is one of TE's other slots).
static int switch_now(int from, int to, int fresh, int again, int load = 1) {
    const int slot = g_slot, mounted = TE_TAPE_INDEX() == slot;
    Sw s;
    if (!again) {
        if (mounted) { TE_MAP_FLUSH(); TE_EJECT(); }
        if (from == 0) {                                                  // the slot's own tape leaves: its name as TE's list has it now
            char* js = (char*)B_BUF; const int is = file_get(P_INDEX, js, 8192u); char l[SC_LABEL];
            if (is > 0 && sc_label_get(js, (u32)is, slot, l) && l[0]) for (int k = 0; k < LABEL; ++k) g_lib.e[0].label[k] = k < LABEL - 1 ? l[k] : 0;
        }
        // the slot's own tape leaves. TE's delete took it (the slot has no name): an empty tape waits in its place, so a
        // start that goes back to the slot finds a tape, and the list shows no row for it (vtape 5)
        int out;
        if (from == 0 && !own_named(slot)) { out = blank_docs(0, g_lib.e[0].type); g_lib.e[0].used = 0; g_lib.e[0].secs = 0; }
        else { out = docs_out(slot, from); if (from == 0) g_lib.e[0].used = 1; }
        if (!out) { if (mounted) TE_LOAD_TAPE(slot, 0); return R_IO; }
        s.magic = SW_MAGIC; s.from = (u32)from; s.to = (u32)to; s.fresh = (u32)fresh; s.tries = 0; s.sum = sum_of(&s, sizeof s - 4u);
        if (!file_put_by(P_SW_T, P_SW, &s, sizeof s)) { if (mounted) TE_LOAD_TAPE(slot, 0); return R_IO; }
    } else if (mounted) TE_EJECT();
    const int in = docs_in(slot, to);
    if (in <= 0) {                                                        // the other tape's files would not come: the first one's again
        const int back = !again && docs_in(slot, from) > 0;
        if (back) TE_FILE_REMOVE(P_SW);
        if (mounted || !again) TE_LOAD_TAPE(slot, 0);
        return in < 0 ? R_BAD_DOC : R_IO;
    }
    const int wrote = cur_write(slot, to);
    point_at(to);
    if (!wrote) return R_IO;                                              // the marker stays: the next start does it again
    // the slot's name, then the marker goes (vtape 6: a cut between them makes the next start do the switch again, so the
    // slot never keeps the name of the tape that left). A deleted own tape back in the slot gets no name: the slot is
    // then empty, as TE leaves a deleted slot
    if (to > 0 || g_lib.e[0].used) label_set(slot, g_lib.e[to].label);
    else TE_LABEL_EMPTY(slot);
    TE_FILE_REMOVE(P_SW);
    lib_write();                                                          // the length and the type of the tape that left
    if (load && (mounted || !again)) TE_LOAD_TAPE(slot, again ? 0 : fresh);
    return R_OK;
}
// The start's step, in two parts. The first reads the library's list; it is done by whichever comes first, the main
// loop once the base has given the working memory, or TE's tape list when it is built before that (a list opened in the
// first seconds after a start: vtape 4 and 5 showed TE's own rows then, the tape in the slot on the slot's row, the
// report of 2026-12-02). It needs no working memory. From then on TE's list shows every tape on its own row.
// The second part waits until the main loop has run for some seconds (300 passes): a switch a power cut caught, and
// the name of the slot after a way back; until then nothing of the library is changed.
static volatile u32 g_lib_read, g_lib_dirty, g_fell_named;
static void op_lock() { while (vt_try_op()) TE_SLEEP(1u); }
static void op_unlock() { vt_op_busy = 0; }
static void fresh_label(char* l);
static void boot_first() {
    if (vt_handle == -2) first_look();
    op_lock();
    if (!g_lib_read) {
        if (file_get(P_LIB, &g_lib, sizeof g_lib) != (int)sizeof g_lib || g_lib.magic != LIB_MAGIC || g_lib.sum != sum_of(&g_lib, sizeof g_lib - 4u)) {
            for (u32 i = 0; i < sizeof g_lib; ++i) ((volatile u8*)&g_lib)[i] = 0;
            g_lib.e[0].used = 1;
        }
        for (int n = 0; n <= LIB_MOST; ++n) g_lib.e[n].label[LABEL - 1] = 0;
        // the start went back to the slot's own tape, which had been deleted: the empty tape that came back is the slot's
        // now, under TE's name for a new tape (kept from here, so TE's list shows it at once; written in the second part)
        if (g_fell && g_slot >= 0 && !g_lib.e[0].used) {
            fresh_label(g_lib.e[0].label); if (!g_lib.e[0].label[0]) put(g_lib.e[0].label, 0, "tape");
            g_lib.e[0].used = 1; g_lib.e[0].secs = 0; g_lib_dirty = 1;
        }
        g_free_kib = free_kib();
        if (!g_fell && (g_inert || (TE_FILE_SIZE(P_SW) < 0 && TE_FILE_SIZE(P_CP) < 0)) && !(g_cur > 0 && g_lib.e[g_cur].strikes)) {
            if (TE_FILE_SIZE(P_FB) >= 0) TE_FILE_REMOVE(P_FB);
            if (TE_FILE_SIZE(P_SW_T) >= 0) TE_FILE_REMOVE(P_SW_T);
            if (TE_FILE_SIZE(P_COPY_T) >= 0) TE_FILE_REMOVE(P_COPY_T);
            if (TE_FILE_SIZE(P_CP_T) >= 0) TE_FILE_REMOVE(P_CP_T);
            g_booted = 1;
            ev(1, (u32)g_slot, (u32)g_cur, (u32)vt_handle, (u32)g_fd, (g_inert << 8) | g_fell, g_recovered, g_free_kib >> 10);
        }
        g_lib_read = 1;
    }
    op_unlock();
}
static void copy_undone();
static void boot_step() {
    if (!g_lib_read) { boot_first(); return; }
    if (g_booted) return;
    if (g_passes < 300u) return;
    Sw s;
    if (!g_inert && TE_FILE_SIZE(P_SW) >= 0) {
        if (file_get(P_SW, &s, sizeof s) != (int)sizeof s || s.magic != SW_MAGIC || s.sum != sum_of(&s, sizeof s - 4u) || s.to > (u32)LIB_MOST || g_slot < 0 || g_part < 0) { TE_FILE_REMOVE(P_SW); g_recovered = 3; }
        else if (s.tries >= 2u) { TE_RENAME(P_SW, P_BAD); g_recovered = 4; }   // two starts stopped in it: left, and said
        else {
            s.tries = s.tries + 1; s.sum = sum_of(&s, sizeof s - 4u);
            if (!file_put_by(P_SW_T, P_SW, &s, sizeof s)) g_recovered = 2;
            else g_recovered = switch_now((int)s.from, (int)s.to, 0, 1) == R_OK ? 1u : 2u;
        }
    }
    if (TE_FILE_SIZE(P_SW_T) >= 0) TE_FILE_REMOVE(P_SW_T);
    if (TE_FILE_SIZE(P_COPY_T) >= 0) TE_FILE_REMOVE(P_COPY_T);
    if (TE_FILE_SIZE(P_CP_T) >= 0) TE_FILE_REMOVE(P_CP_T);
    copy_undone();                                                        // a copy a power cut caught: what it left goes
    if (g_fell) {                                                         // the start went back to the slot's own tape: its name, and a mark on the tape that was left
        Fb f;
        if (file_get(P_FB, &f, sizeof f) == (int)sizeof f && f.magic == FB_MAGIC && f.tape >= 1u && f.tape <= (u32)LIB_MOST && g_lib.e[f.tape].used) {
            if (g_lib.e[f.tape].strikes < 250u) g_lib.e[f.tape].strikes++;
            g_lib_dirty = 1;
        }
        if (g_lib_dirty) { lib_write(); g_lib_dirty = 0; }
        if (g_lib.e[0].label[0]) label_set(g_slot, g_lib.e[0].label);
        g_fell_named = 1;
    } else if (g_cur > 0 && g_lib.e[g_cur].strikes) { g_lib.e[g_cur].strikes = 0; lib_write(); }
    if (TE_FILE_SIZE(P_FB) >= 0) TE_FILE_REMOVE(P_FB);
    if (g_lib_dirty) { lib_write(); g_lib_dirty = 0; }                    // a name given in TE's list meanwhile
    g_free_kib = free_kib();
    g_booted = 1;
    ev(1, (u32)g_slot, (u32)g_cur, (u32)vt_handle, (u32)g_fd, (g_inert << 8) | g_fell, g_recovered, g_free_kib >> 10);
}
// The library as TE's list shows it: read (the start's first part done) and vtape not switched off, with a slot.
static int lib_on() {
    if (!g_lib_read) boot_first();
    return g_lib_read && !g_inert && g_slot >= 0;
}
static int lib_count() { int c = 0; for (int n = 1; n <= LIB_MOST; ++n) c += g_lib.e[n].used ? 1 : 0; return c; }
static int label_used(const char* l) {
    for (int n = 0; n <= LIB_MOST; ++n) {
        if (!g_lib.e[n].used) continue;
        int same = 1; for (int k = 0; k < LABEL; ++k) { if (g_lib.e[n].label[k] != l[k]) { same = 0; break; } if (!l[k]) break; }
        if (same) return 1;
    }
    return 0;
}
// The library begins on the mounted tape's slot (the first tape of the library made, by NEW or by a copy).
static int lib_begin(int mounted) {
    const int part = find_part(mounted);
    if (part < 0) return 0;
    g_slot = mounted; g_part = part;
    char* js = (char*)B_BUF; const int is = file_get(P_INDEX, js, 8192u);
    char l[SC_LABEL];
    if (is <= 0 || !sc_label_get(js, (u32)is, mounted, l)) { u32 at = put(l, 0, "tape "); put_n(l, at, (u32)mounted + 1u); }
    for (int k = 0; k < LABEL; ++k) g_lib.e[0].label[k] = k < LABEL - 1 ? l[k] : 0;
    g_lib.e[0].used = 1;
    if (!cur_write(g_slot, 0)) { g_slot = -1; g_part = -1; return 0; }
    return 1;
}
// A new tape of the library, loaded into the slot. `type`: the tape type TE's list shows now (TE's own NEW gives it).
// `own` (vtape 6): the slot's own tape was deleted while it was aside, so its row is the first free one, and TE's NEW
// would fill it: the new tape is the slot's own again (an empty tape on the slot's partition under TE's new name).
static int do_new(u32 type, int own = 0) {
    if (g_disk) return R_DISK;
    if (g_inert) return R_INERT;
    if (!g_booted || !mem()) return R_NOT_YET;
    const int mounted = TE_TAPE_INDEX();
    if (own) {
        if (g_slot < 0 || g_cur <= 0 || g_lib.e[0].used) return R_EMPTY;
        if (type > 3u) type = 0;
        if (!blank_docs(0, type)) return R_IO;
        fresh_label(g_lib.e[0].label);
        if (!g_lib.e[0].label[0]) put(g_lib.e[0].label, 0, "tape");
        g_lib.e[0].type = (u8)type; g_lib.e[0].secs = 0; g_lib.e[0].strikes = 0; g_lib.e[0].used = 1;
        if (!lib_write()) { g_lib.e[0].used = 0; return R_IO; }
        if (mounted >= 0 && mounted != g_slot) TE_EJECT();
        const u64 t0 = vt_cycles();
        const int c = switch_now(g_cur, 0, 1, 0);
        g_t_switch = t256(vt_cycles() - t0);
        return c;
    }
    if (g_slot < 0 && mounted < 0) return R_NO_TAPE;
    if (free_kib() < floor_kib()) { g_popup = g_popup + 1; return R_ROOM; }
    int n;
    for (n = 1; n <= LIB_MOST && g_lib.e[n].used; ++n) { }
    if (n > LIB_MOST) return R_FULL;
    if (type > 3u) type = 0;
    if (g_slot < 0 && !lib_begin(mounted)) return R_IO;                  // the first one: the mounted tape's slot is the one
    // the new tape's files: an empty audio file, TE's own template of a document with the type, a map that names nothing
    char p[40];
    path_lib(p, n, ".raw");
    if (!file_put(p, B_BUF, 0) || !blank_docs(n, type)) return R_IO;
    fresh_label(g_lib.e[n].label);
    if (!g_lib.e[n].label[0]) { u32 at = put(g_lib.e[n].label, 0, "tape "); put_n(g_lib.e[n].label, at, (u32)n + 8u); }
    g_lib.e[n].type = (u8)type; g_lib.e[n].secs = 0; g_lib.e[n].strikes = 0;
    {   // its row: under every tape of the library made before it, whatever slot of the list it takes
        u32 seq = 0; for (int m = 0; m <= LIB_MOST; ++m) if (g_lib.e[m].used && g_lib.e[m].seq > seq) seq = g_lib.e[m].seq;
        g_lib.e[n].seq = (u16)(seq + 1u);
    }
    g_lib.e[n].used = 1;
    if (!lib_write()) { g_lib.e[n].used = 0; return R_IO; }
    if (mounted >= 0 && mounted != g_slot) TE_EJECT();                    // as TE's NEW: the mounted tape leaves first
    const u64 t0 = vt_cycles();
    const int c = switch_now(g_cur, n, 1, 0);
    g_t_switch = t256(vt_cycles() - t0);
    return c;
}
static int do_load(int n, int any = 0) {                                 // any: the slot's own tape even when it was deleted
    if (g_disk) return R_DISK;
    if (g_inert) return R_INERT;
    if (!g_booted || !mem()) return R_NOT_YET;
    if (g_slot < 0 || (u32)n > (u32)LIB_MOST || !(g_lib.e[n].used || (any && n == 0))) return R_EMPTY;
    if (g_lib.e[n].strikes >= 2u) return R_BAD_DOC;                        // two starts went back from it
    if (n > 0) { char p[40]; path_lib(p, n, ".raw"); if (TE_FILE_SIZE(p) < 0) return R_EMPTY; }   // its audio file is gone
    const u64 t0 = vt_cycles();
    int c = R_OK;
    if (n != g_cur) c = switch_now(g_cur, n, 0, 0);
    else if (TE_TAPE_INDEX() != g_slot) TE_LOAD_TAPE(g_slot, 0);
    g_t_switch = t256(vt_cycles() - t0);
    return c;
}
static int do_delete(int n) {
    if (g_disk) return R_DISK;
    if (!g_booted || !mem()) return R_NOT_YET;
    if (n <= 0 || n > LIB_MOST || !g_lib.e[n].used || n == g_cur) return R_EMPTY;
    static const char* const tails[4] = { ".raw", ".json", ".map", ".ext" };
    char p[40];
    g_lib.e[n].used = 0;
    if (!lib_write()) { g_lib.e[n].used = 1; return R_IO; }               // the list first: a file with no row is only room
    for (int k = 0; k < 4; ++k) { path_lib(p, n, tails[k]); if (TE_FILE_SIZE(p) >= 0) TE_FILE_REMOVE(p); }
    g_free_kib = free_kib();
    return R_OK;
}
// The slot's own tape deleted while a library tape is in the slot (its row aside): its three small files in the library
// become an empty tape, and its row goes. The files first, the list last: a cut between leaves an empty tape that still
// has its row, and the way back of a start finds a tape whichever way. The audio stays on the slot's partition, as TE's
// delete leaves it, and the empty map names none of it.
static int do_delete_own() {
    if (g_disk) return R_DISK;
    if (g_inert) return R_INERT;
    if (!g_booted || !mem()) return R_NOT_YET;
    if (g_slot < 0 || g_cur <= 0 || !g_lib.e[0].used) return R_EMPTY;
    if (!blank_docs(0, g_lib.e[0].type)) return R_IO;
    g_lib.e[0].used = 0; g_lib.e[0].secs = 0;
    if (!lib_write()) { g_lib.e[0].used = 1; return R_IO; }
    g_free_kib = free_kib();
    return R_OK;
}
// ---------------------------------------------------------------- TE's CLONE past TE's eight (vtape 7)
// TE's copy of a tape (shift + the bottom key) copies the highlighted tape into the first free row of TE's list of 24:
// a slot of TE's, the slot's own row (its tape deleted while aside) or a tape of the library. A copy from one of TE's
// slots to another is TE's own. Every other copy is ours, made as TE's clone makes one: the document as a file, the
// map file, and every chunk the map (and 8 tracks' file of tracks 5 to 8) names, to the same chunk of the copy's
// partition or file, 128 KiB at a time through TE's heap, with TE's own progress bar; then TE's name for a copy, and
// the copy loaded as a plain tape, so it keeps the original's tempo, metronome and mixer (vtape 8: TE's own
// copy loads it fresh, which resets them). It is made where it cannot be seen until it is whole: a library tape has no
// row until the library's list names it, a slot of TE's none until TE's index gives it a name, and the slot's own row
// gets its files under spare names, renamed over its own at the end. A marker (cp.bin) says a copy has begun; a start
// that finds it takes away what an unfinished copy left.
enum { CK_TE, CK_OWN, CK_LIB, CK_IN };   // a slot of TE's; the slot's own tape aside; a tape of the library; (source only) the library's tape in the slot
static void doc_path(char* o, int kind, int n, int which, int spare = 0) {   // which: 0 the document, 1 the map, 2 the file of tracks 5 to 8
    static const char* const te[3] = { ".json", "_map.bin", "_ext.bin" };
    static const char* const lib[3] = { ".json", ".map", ".ext" };
    if (spare) { u32 at = put(o, 0, "user/pf/vtape/c"); put(o, at, lib[which]); }
    else if (kind == CK_TE) path_tape(o, n, te[which]);
    else if (kind == CK_IN) path_tape(o, g_slot, te[which]);
    else path_lib(o, kind == CK_OWN ? 0 : n, lib[which]);
}
static void copy_files_gone(int kind, int n) {                            // what an unfinished copy left
    char p[40];
    if (kind == CK_LIB && n >= 1 && n <= LIB_MOST && !g_lib.e[n].used) {
        static const char* const tails[4] = { ".raw", ".json", ".map", ".ext" };
        for (int k = 0; k < 4; ++k) { path_lib(p, n, tails[k]); if (TE_FILE_SIZE(p) >= 0) TE_FILE_REMOVE(p); }
    }
    if (kind == CK_OWN) {
        for (int k = 0; k < 3; ++k) { doc_path(p, CK_OWN, 0, k, 1); if (TE_FILE_SIZE(p) >= 0) TE_FILE_REMOVE(p); }
        // a cut among the renames at its end: the slot's own tape is the empty tape again (it has no row)
        if (g_slot >= 0 && g_cur > 0 && !g_lib.e[0].used) blank_docs(0, g_lib.e[0].type);
    }
}
static void copy_undone() {                                               // at the start's second part
    Cp c;
    if (TE_FILE_SIZE(P_CP) < 0) return;
    if (file_get(P_CP, &c, sizeof c) == (int)sizeof c && c.magic == CP_MAGIC && c.sum == sum_of(&c, sizeof c - 4u)) {
        copy_files_gone((int)c.kind, (int)c.num);
        ev(6, c.kind, c.num, c.kind == CK_LIB && c.num <= (u32)LIB_MOST ? g_lib.e[c.num].used : c.kind == CK_OWN ? g_lib.e[0].used : c.num < 8u ? !TE_NO_LABEL((int)c.num) : 0u);
    }
    TE_FILE_REMOVE(P_CP);
}
static u32 g_copy_chunks, g_copy_kib;                                     // the last copy: chunks, and the room it asked for
// The chunks a tape's map and its file of tracks 5 to 8 name, as bits (8,192); answers their count, -1 a map that is not one.
static int copy_bits(const char* map, const char* ext, u32* bits) {
    u8* m = B_BUF;
    if (file_get(map, m, 8192u) != (int)SC_MAP_FILE) return -1;
    const sc_u16* w = sc_map_words(m, SC_MAP_FILE);
    if (!w) return -1;
    for (int i = 0; i < SC_POOL / 32; ++i) bits[i] = 0;
    for (int i = 0; i < SC_MAP_WORDS; ++i) { const u32 c = w[i]; if (c < (u32)SC_POOL) bits[c >> 5] |= 1u << (c & 31u); }
    const int es = TE_FILE_SIZE(ext);
    if (es >= 16 + 2 * SC_MAP_WORDS) {                                    // 8 tracks' file: "XM", 1, 4 tracks, 969 chunks, two sums, then the tables
        const int f = TE_FOPEN(ext, "rb");
        if (f >= 0) {
            u8* e = B_BUF + 8192u;
            const int got = Y_READ(f, e, 16u + 2u * (u32)SC_MAP_WORDS);
            Y_CLOSE(f);
            const u16* h = (const u16*)e;
            if (got == 16 + 2 * SC_MAP_WORDS && h[0] == 0x4d58u && h[1] == 1u && h[2] == 4u && h[3] == (u16)SC_CHUNKS)
                for (int i = 0; i < SC_MAP_WORDS; ++i) { const u32 c = h[8 + i]; if (c < (u32)SC_POOL) bits[c >> 5] |= 1u << (c & 31u); }
        }
    }
    int n = 0;
    for (int i = 0; i < SC_POOL / 32; ++i) { u32 b = bits[i]; while (b) { b &= b - 1u; ++n; } }
    return n;
}
static i32 part_open(int slot) { char n[16]; u32 at = put(n, 0, "tape"); at = put_2(n, at, (u32)slot + 1u); put(n, at, ".raw"); return TE_OPEN_PART(n); }
// The copy itself, once TE's tape is stopped and ejected: audio, files, the name, the marker gone. R_OK or why not.
static int copy_body(int sk, int sn, int dk, int dn, TeText* name, int mounted) {
    char a[40], b[40];
    // the original's document: one TE can load, its type and its length
    doc_path(a, sk, sn, 0);
    const int js = file_get(a, B_BUF, M_BYTES);
    if (js < 0 || !doc_ok((const char*)B_BUF, js)) return R_BAD_DOC;
    i32 type = 0; doc_number((const char*)B_BUF, js, "\"tape_type\"", 0, &type);
    const u32 secs = doc_seconds((const char*)B_BUF, js);
    // the chunks it names
    u32* bits = (u32*)(B_BUF + 40u * 1024u);
    doc_path(a, sk, sn, 1); doc_path(b, sk, sn, 2);
    const int total = copy_bits(a, b, bits);
    if (total < 0) return R_BAD_DOC;
    char raw[40];
    if (sk == CK_LIB) { path_lib(raw, sn, ".raw"); if (TE_FILE_SIZE(raw) < 0) return R_EMPTY; }
    if (dk == CK_LIB) {                                                   // the room a library tape's file takes: its chunks and some more
        g_copy_kib = (u32)total * 130u + 256u;
        const u32 f = free_kib();
        if (f < floor_kib()) { g_popup = g_popup + 1; return R_ROOM; }    // the disk is full: DISK FULL, as for NEW
        if (f - floor_kib() < g_copy_kib) return R_BIG;                   // the copy would take more than the room above what is kept free
        if (g_slot < 0 && !lib_begin(mounted)) return R_IO;
    }
    g_copy_chunks = (u32)total;
    {   Cp c; c.magic = CP_MAGIC; c.kind = (u32)dk; c.num = (u32)dn; c.sum = sum_of(&c, sizeof c - 4u);
        if (!file_put_by(P_CP_T, P_CP, &c, sizeof c)) return R_IO; }
    // the audio, chunk by chunk, as TE's clone copies it
    int ok = 1;
    i32 hs = -1, hd = -1, fs = -1, fd = -1;
    if (sk == CK_TE) hs = part_open(sn);
    else if (sk == CK_OWN) hs = part_open(g_slot);
    else if (sk == CK_LIB) fs = TE_FOPEN(raw, "rb");
    if (dk == CK_LIB) { path_lib(b, dn, ".raw"); fd = TE_FOPEN(b, "w+b"); }
    else hd = part_open(dk == CK_OWN ? g_slot : dn);
    if ((sk != CK_IN && hs < 0 && fs < 0) || (sk == CK_IN && g_fd < 0) || (hd < 0 && fd < 0)) ok = 0;
    u8* buf = ok ? (u8*)TE_ALLOC_A(0x200u, (u32)SC_CHUNK_BYTES) : 0;
    if (!buf) ok = 0;
    u32 done = 0;
    for (u32 c = 0; ok && c < (u32)SC_POOL; ++c) {
        if (!((bits[c >> 5] >> (c & 31u)) & 1u)) continue;
        const u32 off = c << 17;
        int got;
        if (hs >= 0) got = ((Part6Fn)(void*)vt_read_room)(hs, off, (u32)SC_CHUNK_BYTES, buf, 0, 0) < 0 ? -1 : (int)SC_CHUNK_BYTES;
        else {
            const i32 f = sk == CK_IN ? g_fd : fs;
            if (sk == CK_IN) lock();
            Y_LSEEK(f, off, 0, 0); got = Y_READ(f, buf, (u32)SC_CHUNK_BYTES);
            if (sk == CK_IN) unlock();
            for (int i = got < 0 ? 0 : got; i < (int)SC_CHUNK_BYTES; ++i) buf[i] = 0;   // behind the file's end: nothing was written there
        }
        if (got < 0) { ok = 0; break; }
        if (hd >= 0) ok = ((Part6Fn)(void*)vt_write_room)(hd, off, (u32)SC_CHUNK_BYTES, buf, 0, 0) >= 0;
        else { Y_LSEEK(fd, off, 0, 0); ok = Y_WRITE(fd, buf, (u32)SC_CHUNK_BYTES) == (int)SC_CHUNK_BYTES; }
        ++done;
        if (!(done & 15u)) TE_PROGRESS(ROM_FDIV(ROM_I2F((i32)done), ROM_I2F(total)));
    }
    if (fd >= 0) { Y_FLUSH(fd); Y_CLOSE(fd); }
    if (fs >= 0) Y_CLOSE(fs);
    if (hd >= 0) TE_CLOSE_PART((u32)hd);
    if (hs >= 0) TE_CLOSE_PART((u32)hs);
    if (buf) TE_FREE_A(buf);
    TE_PROGRESS(0x3f800000u);
    // the three small files, under the copy's names (the slot's own row: spare names)
    const int spare = dk == CK_OWN;
    for (int k = 0; ok && k < 3; ++k) {
        doc_path(a, sk, sn, k); doc_path(b, dk, dn, k, spare);
        if (k < 2 || TE_FILE_SIZE(a) > 0) ok = copy_file(a, b);
        else if (dk == CK_TE) { if (TE_FILE_SIZE(b) >= 0) TE_FILE_REMOVE(b); }   // none: none left of a tape that was there before
        else ok = file_put_by(P_COPY_T, b, B_BUF, 0);
    }
    if (!ok) { copy_files_gone(dk, dn); TE_FILE_REMOVE(P_CP); return R_IO; }
    // whole: its name makes it a tape
    if (dk == CK_TE) TE_SET_LABEL(dn, name);
    else {
        LibE& e = g_lib.e[dk == CK_OWN ? 0 : dn];
        if (dk == CK_OWN)
            for (int k = 0; k < 3; ++k) { doc_path(a, CK_OWN, 0, 2 - k, 1); doc_path(b, CK_OWN, 0, 2 - k); TE_RENAME(a, b); }   // the document last
        label_take(e.label, name);
        if (!e.label[0]) put(e.label, 0, "tape");
        e.type = (u8)(type >= 0 && type <= 3 ? type : 0); e.secs = (u16)secs; e.strikes = 0;
        if (dk == CK_LIB) { u32 seq = 0; for (int m = 0; m <= LIB_MOST; ++m) if (g_lib.e[m].used && g_lib.e[m].seq > seq) seq = g_lib.e[m].seq; e.seq = (u16)(seq + 1u); }
        e.used = 1;
        if (!lib_write()) { e.used = 0; copy_files_gone(dk, dn); TE_FILE_REMOVE(P_CP); return R_IO; }
    }
    TE_FILE_REMOVE(P_CP);
    g_free_kib = free_kib();
    return R_OK;
}
// The copy of TE's list's row `row` into the first free row, dk/dn, as TE's copy does it: the tape stopped, TE's
// copy's state, the mounted tape ejected, the copy made, loaded, the tape screen, the list built again.
static int do_copy(void* list, int sk, int sn, int dk, int dn, TeText* name) {
    if (g_disk) return R_DISK;
    if (g_inert) return R_INERT;
    if (!g_booted || !mem()) return R_NOT_YET;
    if (sk == CK_LIB && g_lib.e[sn].strikes >= 2u) return R_BAD_DOC;      // two starts went back from it
    const int mounted = TE_TAPE_INDEX();
    if (dk == CK_LIB && g_slot < 0 && mounted < 0) return R_NO_TAPE;
    const u64 t0 = vt_cycles();
    TE_STOP();
    const u32 screen = TE_LIST_SCREEN();
    TE_SCREEN_STATE(screen, 4u);
    if (mounted >= 0) { TE_MAP_FLUSH(); TE_EJECT(); }
    int c = copy_body(sk, sn, dk, dn, name, mounted);
    if (c == R_OK) {                                                      // loaded as a plain tape (vtape 8): TE's fresh load of a copy would set
        if (dk == CK_TE) TE_LOAD_TAPE(dn, 0);                             // the mixer to its defaults and keep the unit's tempo and metronome;
        else c = switch_now(g_cur, dk == CK_OWN ? 0 : dn, 0, 0);         // a copy keeps the original's own settings
        if (c == R_OK) TE_MODE(2u);
    } else if (mounted >= 0) TE_LOAD_TAPE(mounted, 0);                    // not made: the tape that was there, again
    TE_SCREEN_STATE(screen, 0u);
    if (c == R_OK) TE_LIST_BUILD(list, 1);
    g_t_switch = t256(vt_cycles() - t0);
    return c;
}
static volatile u32 g_said_no, g_said_why;                               // a load, new or delete refused: counted for the frame's popup, and why
static void said(u32 op, int code, int n) { ev(3, op, (u32)code, (u32)n, g_t_switch, (u32)g_cur, (u32)vt_handle, g_free_kib >> 10, (u32)lib_count()); }
static void service_step() {
    ++g_passes;
    if (vt_handle == -2) first_look();
    // the start has got as far as the main loop's rest: its count is taken away
    if (g_armed && g_passes >= 300u) { g_armed = 0; if (TE_FILE_SIZE(P_ARM) >= 0) TE_FILE_REMOVE(P_ARM); }
    if (!mem()) return;
    if (!g_booted) { boot_step(); return; }
    if (g_inert) return;
    // a virtual tape in the mounted slot: TE's allocator begins at the tape's start each time, so a chunk given back is
    // the next one taken and the file stays as short as the tape's audio
    if (g_cur > 0 && TE_TAPE_INDEX() == g_slot) R32(A_CURSOR) = 0;
    // yaffs keeps the last few chunks of a file it writes (4,080 bytes each) in memory until more come or the file is
    // flushed: seen when the power was cut after a take, where 18 KiB of the last write were not on the card seconds later. So once the tape's
    // file has not been written for about a second, it is flushed: the end of a take is on the card then.
    {
        static u32 seen, still, dirty;
        const u32 wn = g_writes;
        if (wn != seen) { seen = wn; still = 0; dirty = 1; }
        else if (dirty && ++still >= 50u) {
            dirty = 0;
            lock(); if (g_fd >= 0) Y_FLUSH(g_fd); unlock();
        }
    }
    if ((g_passes & 63u) == 0u) g_free_kib = free_kib();
}
extern "C" void vtape_service() OP1F_NAMED("vtape_service");
extern "C" void vtape_service() {
    TE_MAIN_THIRD();
    service_step();
}

// ---------------------------------------------------------------- TE's tape list (its key handlers run on the key thread)
// TE's list keeps two vectors: the tape number of each row (controller + 0x5c: begin +4, end +8, room's end +0xc) and
// each row's name, a text of 28 bytes (controller + 0x6c). Its builder fills them from the eight slots, in the slots'
// order (it sorts nothing), and hands them to the screen. Ours stands at that last call and makes every tape keep its
// row, whatever is loaded:
//   - TE's eight rows stay; the slot's row always stands for the slot's own tape, the unit tape. While a library tape
//     is in the slot, that row is given the unit tape's name and the number 8 (a library row: LOAD brings it back);
//   - the library's tapes follow in the library's order (tape number 8 + its number in the library). The one in
//     the slot carries the slot's own number, so TE treats it as the loaded tape: LOAD dim on it, its length TE's own,
//     NAME and DELETE as for the slot's row, and the highlight put on it when TE's builder puts it on the loaded tape;
//   - a last row for the disk's free room (number 99).
struct TeVec { u32 own; u8* begin; u8* end; u8* cap; };
static u32 vec_rows(const TeVec* v) { return (u32)(v->end - v->begin) >> 2; }
static int row_add(TeVec* rows, TeVec* names, int number, const char* label) {
    const u32 nr = (u32)(rows->end - rows->begin), nn = (u32)(names->end - names->begin);
    if ((u32)(rows->cap - rows->end) < 4u) {
        const u32 room = nr + 4u * 20u;
        u8* fresh = (u8*)TE_NEW(room);
        if (!fresh) return 0;
        for (u32 i = 0; i < nr; ++i) fresh[i] = rows->begin[i];
        if (rows->begin) TE_FREE(rows->begin);
        rows->begin = fresh; rows->end = fresh + nr; rows->cap = fresh + room;
    }
    if ((u32)(names->cap - names->end) < 28u) {
        const u32 room = nn + 28u * 20u;
        u8* fresh = (u8*)TE_NEW(room);
        if (!fresh) return 0;
        for (u32 i = 0; i < nn; ++i) fresh[i] = names->begin[i];           // a text moves as its bytes: it holds no address of itself
        if (names->begin) TE_FREE(names->begin);
        names->begin = fresh; names->end = fresh + nn; names->cap = fresh + room;
    }
    *(i32*)rows->end = number; rows->end += 4;
    text_of((TeText*)names->end, label); names->end += 28;
    return 1;
}
static void text_drop(TeText* t) { if (t->room >= 16u) TE_FREE((void*)t->at); }   // a long text's letters are on TE's heap
[[gnu::unused]] static void row_rename(TeVec* rows, TeVec* names, u32 at, int number, const char* label) {
    TeText* t = (TeText*)(names->begin + 28u * at);
    text_drop(t); text_of(t, label);
    ((i32*)rows->begin)[at] = number;
}
[[gnu::unused]] static void row_remove(TeVec* rows, TeVec* names, u32 at) {
    const u32 n = vec_rows(rows);
    text_drop((TeText*)(names->begin + 28u * at));
    i32* r = (i32*)rows->begin;
    for (u32 i = at; i + 1u < n; ++i) r[i] = r[i + 1u];
    for (u32 b = 28u * at; b + 28u < 28u * n; ++b) names->begin[b] = names->begin[b + 28u];
    rows->end -= 4; names->end -= 28;
}
[[gnu::unused]] static int row_insert(TeVec* rows, TeVec* names, u32 at, int number, const char* label) {
    if (!row_add(rows, names, number, label)) return 0;
    const u32 n = vec_rows(rows);
    i32* r = (i32*)rows->begin;
    for (u32 i = n - 1u; i > at; --i) r[i] = r[i - 1u];
    r[at] = number;
    u8 keep[28]; u8* nb = names->begin;
    for (u32 k = 0; k < 28u; ++k) keep[k] = nb[28u * (n - 1u) + k];
    for (u32 b = 28u * n; b-- > 28u * (at + 1u);) nb[b] = nb[b - 28u];
    for (u32 k = 0; k < 28u; ++k) nb[28u * at + k] = keep[k];
    return 1;
}
static u32 f_half(u32 n) {                                                // n + 0.5 as a float's bits (n < 2^22)
    const u32 v = 2u * n + 1u; u32 e = 0; while ((v >> e) > 1u) ++e;
    return ((e + 126u) << 23) | ((v << (23u - e)) & 0x7fffffu);
}
// The builder's own `select` (1: the highlight goes on the loaded tape), which its frame holds at the builder's SP +
// 0x38 at our call: vt_list_entry copies it here and jumps on to vt_list_names.
extern "C" volatile u32 vt_list_sel asm("vt_list_sel");
volatile u32 vt_list_sel;
enum { ROWS_KEPT = 32 };
static i32 g_last_rows[ROWS_KEPT];
static u32 g_last_n;
extern "C" void vt_list_names(void* view, void* rows_at, void* names_at, int cursor) asm("vt_list_names");
extern "C" void vt_list_names(void* view, void* rows_at, void* names_at, int cursor) {
    const u32 sel = vt_list_sel & 0xffffu;
    void* list = (u8*)rows_at - 0x5c;
    g_list = list;
    TeVec* rows = (TeVec*)rows_at; TeVec* names = (TeVec*)names_at;
    if (lib_on()) {
        const u32 type = *(u32*)((u8*)list + 0x7c);
        // the tape the highlight belongs on: TE's row under its cursor (the loaded tape's when `select`), or the row
        // the highlight was on in the list as it was last handed to the screen
        i32 want = -1;
        if (sel) { if ((u32)cursor < vec_rows(rows)) want = ((i32*)rows->begin)[cursor]; }
        else if ((u32)cursor < g_last_n) want = g_last_rows[cursor];
        if (g_cur > 0) {                                                  // the slot's row stands for the unit tape
            int p = -1; u32 before = 0;
            for (u32 i = 0; i < vec_rows(rows); ++i) { const i32 r = ((i32*)rows->begin)[i]; if (r == g_slot) p = (int)i; else if (r < g_slot) ++before; }
            const char* l0 = g_lib.e[0].label[0] ? g_lib.e[0].label : "tape";
            const int shown = g_lib.e[0].used && g_lib.e[0].type == type;   // not when it was deleted (vtape 5)
            if (p >= 0 && shown) row_rename(rows, names, (u32)p, ROW_BASE, l0);
            else if (p >= 0) row_remove(rows, names, (u32)p);                // the slot holds a tape of this type, the unit tape is of another
            else if (shown) row_insert(rows, names, before, ROW_BASE, l0);   // and the other way round
        } else if (g_fell && !g_fell_named && g_lib.e[0].label[0]) {      // a start went back to the slot's own tape: TE's label
            for (u32 i = 0; i < vec_rows(rows); ++i)                      // still names the tape that left until the second part
                if (((i32*)rows->begin)[i] == g_slot) row_rename(rows, names, i, g_slot, g_lib.e[0].label);
        }
        // the library's tapes in the library's own order, as TE lists its slots: tape n is TE's slot 8 + n, and NEW fills
        // the first free one (vtape 6; vtape 2 to 5 listed them in the order they were made, so a new tape went under the
        // others where TE's would have filled the gap)
        for (int n = 1; n <= LIB_MOST; ++n)
            if (g_lib.e[n].used && g_lib.e[n].type == type)
                row_add(rows, names, n == g_cur ? g_slot : ROW_BASE + n, g_lib.e[n].label[0] ? g_lib.e[n].label : "tape");
        if (lib_count()) {
            char s[20]; u32 at = put(s, 0, "free ");
            const u32 mib = g_free_kib >> 10, tenths = ((mib > 400000u ? 400000u : mib) * 10u) >> 10;
            at = put_n(s, at, sc_div10(tenths)); s[at++] = '.'; at = put_n(s, at, tenths - 10u * sc_div10(tenths)); put(s, at, "g");
            row_add(rows, names, ROW_INFO, s);
        }
        const u32 n = vec_rows(rows);
        int to = -1;
        for (u32 i = 0; i < n && to < 0; ++i) if (((i32*)rows->begin)[i] == want) to = (int)i;
        if (to < 0) to = n == 0u ? 0 : (u32)cursor < n ? cursor : (int)n - 1;
        cursor = to;
        *(volatile u32*)((u8*)list + 0x84) = f_half((u32)to);
    }
    {   // the rows as handed to the screen, kept for the next build
        const u32 n = vec_rows(rows);
        g_last_n = n < (u32)ROWS_KEPT ? n : (u32)ROWS_KEPT;
        for (u32 i = 0; i < g_last_n; ++i) g_last_rows[i] = ((i32*)rows->begin)[i];
    }
    TE_VIEW_NAMES(view, rows_at, names_at, cursor);
}
// ---------------------------------------------------------------- TE's list of 24 (vtape 6)
// What TE's own list would do if it had 24 slots, the library's tapes being slots 9 to 24: the rows m 0..7 are TE's
// slots (the library's slot standing for its own tape, wherever that tape is), the rows m 8..23 the library's tapes
// 1..16. TE's delete then loads the tape its own rule picks among the 24 (os/tape.md: the nearest row above of the type
// shown, else the nearest from the bottom up, else the first tape of any type from the top), and TE's NEW fills the
// first free row.
enum { M_ROWS = 8 + LIB_MOST };
static int m_tape(int m, u32* type) {                                     // 1: row m holds a tape, and its type
    if (m < 8) {
        if (m == g_slot && g_cur > 0) { *type = g_lib.e[0].type; return g_lib.e[0].used; }
        if (TE_NO_LABEL(m)) return 0;
        *type = (u32)TE_SLOT_TYPE(m); return 1;
    }
    const int n = m - 7;
    if (!g_lib.e[n].used) return 0;
    *type = n == g_cur ? (u32)TE_SLOT_TYPE(g_slot) : g_lib.e[n].type;
    return 1;
}
static int m_next(int dm, u32 type) {                                     // the row loaded after row dm is deleted; -1: TE makes a new tape
    u32 t;
    for (int m = dm - 1; m >= 0; --m) if (m_tape(m, &t) && t == type) return m;
    for (int m = M_ROWS - 1; m > dm; --m) if (m_tape(m, &t) && t == type) return m;
    for (int m = 0; m < M_ROWS; ++m) if (m_tape(m, &t)) return m == dm ? -1 : m;
    return -1;
}
static int m_of_row(int row) {                                            // TE's list's row number to m; -1 the free room's row
    if (row >= 0 && row < ROW_BASE) return row == g_slot && g_cur > 0 ? 7 + g_cur : row;
    if (row == ROW_BASE) return g_slot;
    if (row > ROW_BASE && row <= ROW_BASE + LIB_MOST) return row - 1;
    return -1;
}
static int load_m(int m) {                                                // row m's tape loaded, as TE's load does
    if (m < 0 || m >= M_ROWS) return R_EMPTY;
    if (m < 8 && m != g_slot) { TE_LOAD_TAPE(m, 0); return R_OK; }
    const int n = m < 8 ? 0 : m - 7;
    if (n == g_cur) { TE_LOAD_TAPE(g_slot, 0); return R_OK; }           // TE loads it again when the tape it picks is the loaded one
    return do_load(n);
}
static volatile i32 g_redirect = -1;     // inside TE's delete: the row whose tape TE's next load is to be (-1 none)
static volatile u32 g_said_op;           // the op of the last refusal shown (2 load, 1 new, 3 delete)
static void refused(u32 op, int code) { if (code != R_OK && code != R_ROOM) { g_said_op = op; g_said_why = (u32)code; g_said_no = g_said_no + 1; } }

// TE's load(tape, fresh), at its first instruction. A row of the library is put into the slot; everything else is TE's.
// Inside TE's delete (g_redirect), the load TE asks for is the tape its list of 24 would load.
extern "C" void vt_load_c(i32 tape, i32 fresh) OP1F_NAMED("vt_load_c");
extern "C" void vt_load_c(i32 tape, i32 fresh) {
    const i32 r = g_redirect;
    if (r >= 0) {
        g_redirect = -1;
        const int c = load_m(r);
        said(OP_LOAD, c, r);
        if (c != R_OK && tape >= 0 && tape < ROW_BASE) TE_LOAD_TAPE(tape, fresh);   // as TE picked it
        return;
    }
    if (tape < ROW_BASE) { TE_LOAD_TAPE(tape, fresh); return; }
    if (tape == ROW_INFO) return;
    const int n = tape - ROW_BASE;
    const int c = do_load(n);
    said(OP_LOAD, c, n);
    refused(OP_LOAD, c);
}
// TE's delete of the highlighted tape, at its first instruction (vtape 5: every tape of the list can be deleted; vtape 6:
// the tape loaded after it is the one TE's list of 24 loads).
//   - a row of TE's (the slot's own tape among them, while it is in the slot): TE's delete, as it is; only its load of
//     the next tape is the one of the 24 (it may be a library tape, or the slot's own tape while it is aside);
//   - the slot's own tape aside: its files become an empty tape and its row goes (do_delete_own);
//   - a library row: its files go;
//   - the library's tape in the slot: the next tape goes into the slot (the slot's own tape when the next is one of
//     TE's other slots, then that slot is loaded), then the tape's files go. When the slot's own tape had been deleted,
//     the slot is left with no name, as TE leaves a deleted slot;
//   - the free room's row, or a delete that cannot be done: nothing changes, and TE's popup box says why.
// After every delete the red bar is worked out again for the row the highlight is now on (TE's own delete leaves the
// deleted tape's length on it until the highlight moves: os/tape.md, "The tape list's red bar"). TE's function for it
// (list) is the one TE calls when the highlight moves; on the key thread, as TE's delete.
extern "C" void vt_delete_c(void* list) OP1F_NAMED("vt_delete_c");
extern "C" void vt_delete_c(void* list) {
    const int row = TE_LIST_ROW(list);
    const int on = lib_on();
    const u32 type = *(u32*)((u8*)list + 0x7c);
    const int lib_in = on && g_cur > 0 && row == g_slot;
    if (row < ROW_BASE && !lib_in) {
        if (on && g_booted && mem()) { const int nx = m_next(m_of_row(row), type); if (nx >= 0) g_redirect = nx; }
        ((Void1Fn)(void*)vt_delete_room)((u32)list);
        g_redirect = -1;
        TE_LIST_BAR(list);
        return;
    }
    const int dm = on ? m_of_row(row) : -1;
    int c = R_OK, n = row - ROW_BASE;
    int why = 0;                                                          // the free room's row: refused as nothing there, "not a tape" shown
    if (row == ROW_INFO || (on && dm < 0)) { c = R_EMPTY; why = R_COUNT; }
    else if (!on || g_inert) c = R_INERT;
    else if (!g_booted || !mem()) c = R_NOT_YET;
    else {
        const int nx = m_next(dm, type);
        if (row == ROW_BASE) { n = 0; c = do_delete_own(); }
        else if (row > ROW_BASE) c = do_delete(n);
        else {                                                            // the library's tape in the slot
            n = g_cur;
            if (nx >= 8 || nx == g_slot) c = load_m(nx);                  // the next tape is the slot's: it takes this one's place
            else {                                                        // one of TE's other slots, or none: the slot's own tape back, unloaded
                c = switch_now(g_cur, 0, 0, 0, 0);                        // (when it had been deleted, the slot is left with no name)
            }
            if (c == R_OK) c = do_delete(n);
            if (c == R_OK && nx >= 0 && nx < 8 && nx != g_slot) { TE_LOAD_TAPE(nx, 0); said(OP_LOAD, R_OK, nx); }
        }
        if (c == R_OK && row >= ROW_BASE) { const int l = nx >= 0 ? load_m(nx) : R_OK; said(OP_LOAD, l, nx); }
        if (c == R_OK && nx < 0) TE_NEW_KEY(list);                        // no tape left to load: TE makes a new one
    }
    refused(OP_DELETE, why ? why : c);
    TE_LIST_BUILD(list, 1);
    TE_LIST_STATE(list, 0);
    TE_LIST_BAR(list);
    said(OP_DELETE, c, n);
}
// In TE's NEW and in its copy of a tape: the call that asks for a free slot (the list's object is still in R0).
// NEW fills the first free row of TE's list of 24: one of TE's slots (TE's own NEW), the slot's own row when its tape
// was deleted while aside (vtape 6), or a new tape of the library. A copy of a library row that is not in a slot is not
// made (TE's copy reads a slot's partition): answered as "no free slot", which TE takes as nothing to do.
extern "C" int vt_new_slot(void* list) OP1F_NAMED("vt_new_slot");
extern "C" int vt_new_slot(void* list) {
    const int slot = TE_FREE_SLOT();
    if (g_redirect >= 0) return -1;                                       // inside TE's delete, which found no tape and ours did: it loads ours next
    if (g_inert) return slot;
    const int own = lib_on() && g_cur > 0 && !g_lib.e[0].used && (slot == -1 || slot > g_slot);   // lib_on: 0 before the first library tape
    if (!own && slot != -1) return slot;
    const int c = do_new(*(u32*)((u8*)list + 0x7c), own);
    said(OP_NEW, c, own ? 0 : g_cur);
    refused(OP_NEW, c);
    if (c == R_OK) { TE_MODE(2u); TE_LIST_BUILD(list, 1); }
    return -1;
}
// Where the list's screen asks for a free slot to light or dim its NEW key: lit too while TE's list of 24 has a free row.
extern "C" int vt_new_lit() OP1F_NAMED("vt_new_lit");
extern "C" int vt_new_lit() {
    const int slot = TE_FREE_SLOT();
    if (slot != -1 || g_inert || !g_lib_read) return slot;
    return (g_slot >= 0 && g_cur > 0 && !g_lib.e[0].used) || lib_count() < LIB_MOST ? 0 : -1;
}
// TE's CLONE (shift + the bottom key), where TE's copy asks for a free slot (the list's object still in R0). The first
// free row of TE's list of 24 takes the copy: a slot of TE's, the slot's own row (its tape deleted while aside) or a new
// tape of the library. Every copy is ours (do_copy; vtape 8: from one of TE's slots into another too, so that every copy
// keeps its settings and is safe against a power cut), and "none" is answered, at which TE's copy does nothing more. With all 24 rows used, TE's popup box
// says so, as for NEW; the free room's row is not a tape.
static int copy_first_free(int* kind) {
    for (int m = 0; m < 8; ++m) {
        const int own = m == g_slot && g_cur > 0;
        if (own ? !g_lib.e[0].used : TE_NO_LABEL(m) != 0) { *kind = own ? CK_OWN : CK_TE; return m; }
    }
    for (int n = 1; n <= LIB_MOST; ++n) if (!g_lib.e[n].used) { *kind = CK_LIB; return n; }
    return -1;
}
// TE's name for a copy of the row's tape (the original's name with its last digit counted up, or a 2 added, raised while
// TE's index has it), raised again while the library has it.
static int copy_name(void* list, int row, TeText* out) {
    const TeVec* rows = (const TeVec*)((u8*)list + 0x5c); const TeVec* names = (const TeVec*)((u8*)list + 0x6c);
    const u32 n = vec_rows(rows); u32 at = 0;
    while (at < n && ((const i32*)rows->begin)[at] != row) ++at;
    if (at >= n || 28u * (at + 1u) > (u32)(names->end - names->begin)) return 0;
    TE_COPY_NAME(out, (const TeText*)(names->begin + 28u * at));
    for (int tries = 0; tries < 40; ++tries) {
        char l[LABEL]; label_take(l, out);
        if (!label_used(l)) break;
        TeText again; TE_COPY_NAME(&again, out); text_drop(out); *out = again;
    }
    return 1;
}
extern "C" int vt_copy_slot(void* list) OP1F_NAMED("vt_copy_slot");
extern "C" int vt_copy_slot(void* list) {
    const int row = TE_LIST_ROW(list);
    if (g_inert || row < 0) return TE_FREE_SLOT();
    if (!g_lib_read) boot_first();
    if (!g_lib_read || g_inert) return TE_FREE_SLOT();
    int sk, sn = row;
    if (row < ROW_BASE) sk = g_slot >= 0 && g_cur > 0 && row == g_slot ? CK_IN : CK_TE;
    else if (row == ROW_BASE && g_slot >= 0 && g_cur > 0 && g_lib.e[0].used) { sk = CK_OWN; sn = 0; }
    else if (row > ROW_BASE && row <= ROW_BASE + LIB_MOST && g_lib.e[row - ROW_BASE].used) { sk = CK_LIB; sn = row - ROW_BASE; }
    else { refused(OP_COPY, R_COUNT); said(OP_COPY, R_EMPTY, row); return -1; }   // the free room's row
    int dk = CK_TE; const int dn = copy_first_free(&dk);
    if (dn < 0) { refused(OP_COPY, R_FULL); said(OP_COPY, R_FULL, row); return -1; }
    TeText name;
    int c = R_IO;
    if (copy_name(list, row, &name)) { c = do_copy(list, sk, sn, dk, dn, &name); text_drop(&name); }
    ev(7, (u32)sk, (u32)sn, (u32)dk, (u32)dn, c == R_OK ? g_copy_chunks : 0u, (u32)c);
    said(OP_COPY, c, dk == CK_LIB ? ROW_BASE + dn : dn);
    refused(OP_COPY, c);
    return -1;
}
// TE's NAME, where it sets the row's new name. A row of the library keeps it in the library's list; the slot's row
// keeps it there too, for the tape that is in the slot.
extern "C" void vt_name_set(int row, const TeText* text) OP1F_NAMED("vt_name_set");
extern "C" void vt_name_set(int row, const TeText* text) {
    if (lib_on()) {
        const int n = row >= ROW_BASE ? row - ROW_BASE : row == g_slot ? g_cur : -1;
        if (n >= 0 && n <= LIB_MOST && g_lib.e[n].used && text->size) {
            label_take(g_lib.e[n].label, text);
            if (g_booted) lib_write(); else g_lib_dirty = 1;              // the start's second part writes it
        }
    }
    if (row < ROW_BASE) TE_SET_LABEL(row, text);
}
// TE's length of a tape (0x8d4f04bc) for a document of the library: the largest "stop" of its clips, whole seconds,
// at most 6:00; tracks 5 to 8's clips count too when 8 tracks stands at TE's call of it in the list (0x8c0d6ea0), as
// 8 tracks' own length does. Read from the file each time, as TE reads its slots' (vtape 6; before, the length kept
// when the tape left the slot, which counted tracks 5 to 8 even without 8 tracks).
static int eight_tracks() {
    const volatile u16* w = (const volatile u16*)0x8c0d6ea0u;             // stock: TE's call of its length function
    return !(w[0] == 0xde00u && w[1] == 0x8d4fu && w[2] == 0x04bcu && w[3] == 0x0000u);
}
static i32 clips_stop(const char* js, int n, const char* key) {           // the largest "stop" in the array named key, -1 none
    for (int i = 0; i < n; ++i) {
        int k = 0; while (key[k] && i + k < n && js[i + k] == key[k]) ++k;
        if (key[k]) continue;
        int at = i + k; while (at < n && (js[at] == ' ' || js[at] == ':' || js[at] == '\t' || js[at] == '\n' || js[at] == '\r')) ++at;
        if (at >= n || js[at] != '[') continue;
        int depth = 0, end = at;
        for (; end < n; ++end) { if (js[end] == '[') ++depth; else if (js[end] == ']' && --depth == 0) break; }
        i32 most = 0;
        doc_number(js + at, end - at, "\"stop\"", 1, &most);
        return most;
    }
    return -1;
}
static int lib_seconds(int n) {                                           // -1: the document cannot be read
    if (!mem()) return -1;
    char p[40]; path_lib(p, n, ".json");
    const char* js = (const char*)B_BUF; const int is = file_get(p, B_BUF, M_BYTES);
    if (is <= 0) return -1;
    i32 stop = clips_stop(js, is, "\"clips\"");
    if (eight_tracks()) { const i32 more = clips_stop(js, is, "\"op1f_clips\""); if (more > stop) stop = more; }
    u32 secs = 0; while (stop >= 44100 && secs < 360u) { stop -= 44100; ++secs; }
    return (int)secs;
}
// Where TE hands the highlighted tape's length to its screen (seconds / 360, a float). For a row of the library TE
// has asked a slot that is not there; ours gives the length of the library's document.
extern "C" void vt_list_dur(u32 value, u32 r1, u32 r2) OP1F_NAMED("vt_list_dur");
extern "C" void vt_list_dur(u32 value, u32 r1, u32 r2) {
    void* list = g_list;
    if (list && g_lib_read) {
        const int row = TE_LIST_ROW(list);
        // TE's screen stops the unit on a length below 0 (seen: -1.0, TE's answer for a tape with no document, on the
        // free room's row), so every row of ours gets a length of its own, 0 to 360 seconds
        if (row >= ROW_BASE) {
            const int n = row - ROW_BASE;
            int secs = 0;
            if (n <= LIB_MOST) { secs = lib_seconds(n); if (secs < 0) secs = g_lib.e[n].secs; }
            value = ROM_FDIV(ROM_I2F((i32)(secs > 360 ? 360 : secs)), 0x43b40000u);
        }
    }
    TE_VIEW_DUR(value, r1, r2);
}

// ---------------------------------------------------------------- vtape 3: the keybed types in TE's name entry
// TE's tape list hands every key to its text entry (list + 0x0c) while a name is being edited; the keybed's keys come
// to it too and TE's entry types nothing for them (os/tape.md, "TE's text entry"). Our place stands in for that call
// (0x8c0d87ec): a keybed key types a sign of TE's alphabet at the cursor and moves the cursor on; DELETE after the
// name's end goes back one letter; every other key goes to TE's entry as before. TE's own code calls this on the
// thread that brings the key (the main loop task for the keybed, the key thread for the rest), as it calls its entry.
//   plain: the 24 keys in pitch order (TE's own table of them, F3 .. E5) type a .. x
//   shift held: the white keys type 1 2 3 4 5 6 7 8 9 0 from the left, the first five black keys y z # - and a space
typedef int (*EntryKeyFn)(void* entry, int key);
typedef void (*EntryFn)(void* entry);
typedef void (*TextPushFn)(void* text, int ch);
typedef void (*TextEraseFn)(void* text, u32 at, u32 n);
#define TE_ENTRY_KEY FW(EntryKeyFn, 0x8c0bd7d4)      // the entry's key: 1 done, 2 cancel, 3 handled, 4 not its key
#define TE_ENTRY_DRAW FW(EntryFn, 0x8c0bd3d8)        // the entry drawn (pads the text with spaces up to the cursor)
#define TE_TEXT_PUSH FW(TextPushFn, 0x8c0bd0e0)      // a letter added at a text's end
#define TE_TEXT_ERASE FW(TextEraseFn, 0x8c03e24c)    // (text, at, count) letters taken out
enum : u32 {
    A_KEY_TABLE = 0x8490c9f8u,     // TE's 24 keybed keys in pitch order, F3 first: u32 key numbers
    A_SHIFT = 0x84c96230u,         // a byte: shift is held
    E_TEXT = 0x04u, E_LEN = 0x18u, E_ROOM = 0x1cu, E_LETTERS = 0x08u,  // the entry: its text, the length, the room, the letters
    E_CURSOR = 0x3cu, E_TAKES = 0x40u, E_LIMIT = 0x44u
};
enum : i32 { VK_MOST = 12 };          // signs the keys type at most: 12 of the widest letters (m..x) fill TE's row, more are cut at its edge
static const char VK_PLAIN[] = "abcdefghijklmnopqrstuvwx";
// shift's layer by the key's place in pitch order (0 none): white keys F G A B C D E F G A ..., black keys F# G# A# C# D#
static const char VK_SHIFT[24] = { '1', 'y', '2', 'z', '3', '#', '4', '5', '-', '6', ' ', '7',
                                   '8', 0, '9', 0, '0', 0, 0, 0, 0, 0, 0, 0 };
static volatile u32 g_vk_typed;    // signs typed since the start (the frame says it); low byte: the last key's place + 1
static volatile u32 g_vk_back;     // backspaces
static int vk_place(int key) {                                            // the key's place in pitch order, -1 not the keybed
    if (key < 13 || key > 53) return -1;
    for (int i = 0; i < 24; ++i) if ((int)R32(A_KEY_TABLE + 4u * (u32)i) == key) return i;
    return -1;
}
static char* vk_letters(u8* e) { return R32(e + E_ROOM) >= 16u ? *(char**)(e + E_LETTERS) : (char*)(e + E_LETTERS); }
// The text as it was when NAME opened it (the entry's copy at +0x20, which CANCEL puts back): the same letters, the
// spaces TE pads with at the end aside, means nothing was changed yet.
enum : u32 { E_OLD = 0x20u };
static u32 vk_trim(const char* s, u32 n) { while (n > 0u && s[n - 1u] == ' ') --n; return n; }
static int vk_untouched(u8* e) {
    u8* o = e + E_OLD;
    const char* a = vk_letters(e); const char* b = R32(o + 0x18u) >= 16u ? *(char**)(o + 0x04u) : (char*)(o + 0x04u);
    const u32 na = vk_trim(a, R32(e + E_LEN)), nb = vk_trim(b, R32(o + 0x14u));
    if (na != nb) return 0;
    for (u32 i = 0; i < na; ++i) if (a[i] != b[i]) return 0;
    return 1;
}
extern "C" int vt_entry_key(void* entry, int key) OP1F_NAMED("vt_entry_key");
extern "C" int vt_entry_key(void* entry, int key) {
    u8* e = (u8*)entry;
    if (!R8(e + E_TAKES) || !R32(e)) return TE_ENTRY_KEY(entry, key);
    const int at = vk_place(key);
    if (at >= 0) {
        const char ch = R8(A_SHIFT) ? VK_SHIFT[at] : VK_PLAIN[at];
        if (!ch) return 3;                                                // a key with nothing on shift's layer: nothing, swallowed as TE does
        i32 limit = RI(e + E_LIMIT);
        if (limit > VK_MOST) limit = VK_MOST;                             // the keys stop where TE's row still shows the whole name
        i32 cur = RI(e + E_CURSOR);
        if (cur < 0) cur = 0;
        if (limit <= 0) return 3;
        if (cur > limit - 1) cur = limit - 1;
        if (cur == 0 && vk_untouched(e) && R32(e + E_LEN)) TE_TEXT_ERASE(e + E_TEXT, 0u, R32(e + E_LEN));   // the first key replaces the old name
        while (R32(e + E_LEN) <= (u32)cur) TE_TEXT_PUSH(e + E_TEXT, ' ');
        vk_letters(e)[cur] = ch;
        if (cur < limit - 1) ++cur;
        RI(e + E_CURSOR) = cur;
        TE_ENTRY_DRAW(entry);
        g_vk_typed = ((g_vk_typed + 0x100u) & ~0xffu) | (u32)(at + 1);
        return 3;
    }
    if (key == 9) {                                                       // DELETE: after the name's end, back one letter
        const i32 cur = RI(e + E_CURSOR);
        const char* s = vk_letters(e); const u32 n = R32(e + E_LEN);
        u32 end = n; while (end > 0u && s[end - 1u] == ' ') --end;     // the name without the spaces TE pads it with
        if (cur > 0 && (u32)cur >= end) {                                 // the cursor after the name: the sign before it goes
            const i32 back = cur - 1;
            if ((u32)back < n) TE_TEXT_ERASE(e + E_TEXT, (u32)back, n - (u32)back);   // that sign and the padding after it
            RI(e + E_CURSOR) = back;
            TE_ENTRY_DRAW(entry);
            g_vk_back = g_vk_back + 1u;
            return 3;
        }
    }
    return TE_ENTRY_KEY(entry, key);
}

// The map of the keys (tapebrowser.svg's group vk_map, vtape/scripts/vtape_face.py): shown while TE's name entry takes
// keys, shift's layer while shift is held, the ochre bar under the key last typed. Display thread; reads single words.
enum : u32 { VK_SCREEN = 50u, VK_X0 = 6u, VK_WW = 19u, VK_BW = 13u };
static int vk_centre2(int at) {                                         // twice the key's centre on the map, in pixels
    static const signed char white[12] = { 0, -1, 1, -1, 2, -1, 3, 4, -1, 5, -1, 6 };
    static const signed char after[12] = { -1, 0, -1, 1, -1, 2, -1, -1, 4, -1, 5, -1 };
    const int oct = at >= 12 ? 1 : 0, k = at - 12 * oct;              // no division on the unit
    if (white[k] >= 0) { const int x = (int)VK_X0 + (oct * 7 + white[k]) * (int)VK_WW; return 2 * x + (int)VK_WW - 2; }
    const int x = (int)VK_X0 + (oct * 7 + after[k] + 1) * (int)VK_WW - (int)VK_BW / 2 - 1; return 2 * x + (int)VK_BW - 1;
}
static void vk_frame(const Op1fFrame* now) {
    static void *doc, *map, *l0, *l1, *hot;
    static u32 tries, shown = 2u, layer = 2u, hot_at = 0u, opened_at;
    if (!doc) {
        if (tries > 600u) return;
        ++tries;
        doc = op1f_screen((int)VK_SCREEN);
        if (!doc) return;
        map = op1f_node(doc, "vk_map"); l0 = op1f_node(doc, "vk_l0"); l1 = op1f_node(doc, "vk_l1"); hot = op1f_node(doc, "vk_hot");
        if (map) op1f_show(map, 0);
        shown = 0u;
        if (!map || !l0 || !l1 || !hot) op1f_log(3, "op1f/vtape.cpp", 14, "vtape: the keys' map NOT found on the tape list");
    }
    if (!map || !l0 || !l1 || !hot) return;
    u8* list = (u8*)g_list;
    const u32 on = (list && now->screen == VK_SCREEN && R32(list + 0x58u) == 1u && R8(list + 0x0cu + E_TAKES)) ? 1u : 0u;
    const u32 typed = g_vk_typed;
    if (on != shown) {
        op1f_show(map, (int)on); shown = on;
        if (on) { opened_at = typed >> 8; hot_at = 0u; op1f_show(hot, 0); layer = 2u; }
    }
    if (!on) return;
    const u32 sh = R8(A_SHIFT) ? 1u : 0u;
    if (sh != layer) { op1f_show(l0, sh ? 0 : 1); op1f_show(l1, (int)sh); layer = sh; }
    const u32 h = ((typed >> 8) != opened_at) ? (typed & 0xffu) : 0u;
    if (h != hot_at) {
        hot_at = h;
        if (h) {
            const int dx2 = vk_centre2((int)h - 1) - vk_centre2(0);
            int m[9] = { 1024, 0, 0, 0, 1024, 0, dx2 * 512, 0, 1024 };
            op1f_move(hot, m);
        }
        op1f_show(hot, h ? 1 : 0);
    }
}

// ---------------------------------------------------------------- the frame: the log's lines and the DISK FULL popup
enum : u32 { POPUP_MS = 2500u };
extern "C" void vtape_frame(const Op1fFrame* now) OP1F_NAMED("vtape_frame");
extern "C" void vtape_frame(const Op1fFrame* now) {
    static struct { u32 asked, said, popup, refused, no, up, since; void* doc; } ui;
    if (now->bytes < 40u) return;
    vk_frame(now);
    const u32 ms = now->ms;
    g_disk = now->disk ? 1 : 0;
    if (!ui.asked) {
        ui.asked = 1;
        void* d = op1f_picture(&op1f_card_vtape, "vtape-popup.svg");
        if (d) { void* bar = op1f_node(d, "sn_bar"); if (bar) op1f_show(bar, 0); }
        ui.doc = d;
        if (!d) op1f_log(3, "op1f/vtape.cpp", 1, "vtape: the DISK FULL popup's picture NOT made");
    }
    if (!now->disk && g_ev_out != g_ev_in) {
        const Ev& x = g_ev[g_ev_out % EVS];
        if (x.code == 1) op1f_log(3, "op1f/vtape.cpp", 2, "vtape: start: slot %d, the library's tape %d in it, handle %d, file %d, way back %u (bit 8: switched off; 1 a start before did not end, 2 no audio file), a switch a power cut caught %u (1 done again, 2 failed, 3 unreadable, 4 given up), %u MiB free",
                                  (i32)x.v[0], (i32)x.v[1], (i32)x.v[2], (i32)x.v[3], x.v[4], x.v[5], x.v[6]);
        else if (x.code == 3) op1f_log(3, "op1f/vtape.cpp", 4, "vtape: op %u (1 new, 2 load, 3 delete, 4 copy) code %u (0 done, 1 disk mode, 2 no tape, 3 room, 4 list full, 5 disk error, 6 own tape kept, 7 nothing there, 8 vtape off, 9 bad tape, 10 not yet, 11 wrong thread, 12 too big), tape %d, %u cycles / 256; now tape %d in the slot, handle %d, %u MiB free, %u tapes in the library",
                                       x.v[0], x.v[1], (i32)x.v[2], x.v[3], (i32)x.v[4], (i32)x.v[5], x.v[6], x.v[7]);
        else if (x.code == 6) op1f_log(3, "op1f/vtape.cpp", 9, "vtape: a copy a power cut caught (into %u %u; 0 a slot of TE's, 1 the slot's own row, 2 the library): %s; what it left taken away",
                                       x.v[0], x.v[1], x.v[2] ? "it was whole" : "it was not whole");
        else if (x.code == 7) op1f_log(3, "op1f/vtape.cpp", 10, "vtape: copy (0 a slot of TE's, 1 the slot's own tape, 2 the library, 3 the library's tape in the slot) from %u %d into %u %d: %u chunks, code %u",
                                       x.v[0], (i32)x.v[1], x.v[2], (i32)x.v[3], x.v[4], x.v[5]);
        else if (x.code == 5) op1f_log(3, "op1f/vtape.cpp", 5, "vtape: the start's count was %u; way back %u (1 a start before did not end, 2 no audio file); switched off %u; tape %d in the slot, file %d",
                                       x.v[0], x.v[1], x.v[2], (i32)x.v[3], (i32)x.v[4]);
        g_ev_out = g_ev_out + 1;
    }
    // DISK FULL in TE's popup box when a write to a tape's file was refused for room, or a new tape was
    const u32 refused = g_room_refused, popup = g_popup;
    if ((refused != ui.refused || popup != ui.popup) && ui.doc && !now->disk) {
        if (!ui.up) op1f_log(3, "op1f/vtape.cpp", 7, "vtape: DISK FULL shown: %u writes refused for room, %u new tapes refused, %u MiB free", refused, popup, g_free_kib >> 10);
        ui.refused = refused; ui.popup = popup;
        {   // TE's popup box (the delete popup's, with TE's tape mark), two rows in TE's letters
            char r2[24]; u32 at = put_n(r2, 0, g_free_kib >> 10); put(r2, at, " mb free");
            op1f_text_set(ui.doc, "sn_r1", "disk full", 0, OP1F_CENTRE);
            op1f_text_set(ui.doc, "sn_r2", r2, 0, OP1F_CENTRE);
        }
        if (!ui.up) op1f_page_show(&op1f_card_vtape, ui.doc, 0);
        ui.up = 1; ui.since = ms;
    }
    // a delete, a load or a new tape that was not done: TE's popup box says so, with why (vtape 5 for a delete, vtape 6
    // for the others; before, nothing was shown)
    const u32 no = g_said_no;
    if (no != ui.no && ui.doc && !now->disk) {
        ui.no = no;
        const u32 why = g_said_why;
        const char* r2 = why == (u32)R_COUNT ? "not a tape" : why == (u32)R_DISK ? "disk mode" : why == (u32)R_NOT_YET ? "starting, wait"
                       : why == (u32)R_IO ? "disk error" : why == (u32)R_INERT ? "vtape is off" : why == (u32)R_BAD_DOC ? "bad tape"
                       : why == (u32)R_FULL ? "library full" : why == (u32)R_BIG ? "no room" : "nothing there";
        const u32 op = g_said_op;
        const char* r1 = op == OP_LOAD ? "not loaded" : op == OP_NEW ? "no new tape" : op == OP_COPY ? "not copied" : "not deleted";
        op1f_text_set(ui.doc, "sn_r1", r1, 0, OP1F_CENTRE);
        op1f_text_set(ui.doc, "sn_r2", r2, 0, OP1F_CENTRE);
        op1f_log(3, "op1f/vtape.cpp", 8, "vtape: %s shown: %s", op == OP_LOAD ? "NOT LOADED" : op == OP_NEW ? "NO NEW TAPE" : op == OP_COPY ? "NOT COPIED" : "NOT DELETED", r2);
        if (!ui.up) op1f_page_show(&op1f_card_vtape, ui.doc, 0);
        ui.up = 1; ui.since = ms;
    }
    if (ui.up && ms - ui.since > POPUP_MS) { ui.up = 0; op1f_page_close(&op1f_card_vtape); }
}
