// vtape 3: more tapes in TE's own tape list (README.md says what it does and how to use it).
//
// One of the eight tape slots is given a library of up to 16 more tapes. Tape 0 of the library is the slot's own
// tape, on its partition, as stock has it. Every other tape's audio is a file, user/pf/vtape/tNN.raw: the firmware's
// reads and writes of that slot's partition are answered from the file, at the same offsets (a chunk TE never wrote
// is a hole in the file and costs nothing). So a take lands in the tape's file as TE records it, and switching tapes
// is TE's own eject, the slot's three small files (document, map, 8 tracks' map) changed for the other tape's, and
// TE's load.
//
// TE's own tape list (shift + tape) shows the library, and every tape keeps its row, as TE's eight keep theirs: the
// slot's row is always the slot's own tape (the unit tape), and every other tape of the library is one more row under
// TE's eight, in the order the tapes were made, with a last row that says the disk's free room. The loaded tape is
// marked as TE marks it (the highlight on it when the list opens, LOAD dim) without moving. TE's keys do
// TE's things on them: LOAD puts a row's tape into the slot, NEW makes a tape in the library when all eight slots
// are used, DELETE and NAME work on a row, and the length TE shows for the highlighted tape is the row's.
//
// Thirteen places of the firmware (profile.json): vtape 2's twelve and the tape list's hand-over of a key to its text
// entry, where the keybed types a tape's name (vt_entry_key). No page of its own: one popup, DISK FULL in TE's popup box, when the disk is too
// full for a write or a new tape.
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

enum : u32 {
    A_DOC_DIRTY = 0x0802327eu,     // a byte: the tape's document waits to be written
    A_SLOTS = 0x84c68ae8u,         // 24 cache slot records of 28 bytes
    A_CURSOR = 0x848cff98u,        // the chunk allocator's next-fit cursor
    A_PARTS = 0x84020c4cu,         // the partition table: 16 entries of 20 bytes, the name's address first
    A_TEXT_OWN = 0x8491bfe8u,      // the word TE's texts carry first
    A_TCB = 0x11802f24u            // FreeRTOS's running task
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
struct LibE { u8 used, type, strikes, spare; u16 secs, seq; char label[LABEL]; };   // seq: the order the tapes were made (vtape 1's tapes: 0)
struct Lib { u32 magic; LibE e[LIB_MOST + 1]; u32 sum; };
static const char P_CUR[] = "user/pf/vtape/cur.bin", P_CUR_T[] = "user/pf/vtape/cur.tmp", P_LIB[] = "user/pf/vtape/lib.bin",
                  P_LIB_T[] = "user/pf/vtape/lib.tmp", P_SW[] = "user/pf/vtape/sw.bin", P_SW_T[] = "user/pf/vtape/sw.tmp",
                  P_ARM[] = "user/pf/vtape/arm.bin", P_BAD[] = "user/pf/vtape/sw.bad", P_COPY_T[] = "user/pf/vtape/copy.tmp",
                  P_FB[] = "user/pf/vtape/fb.bin", P_INDEX[] = "user/tape_index.json", P_TEMPLATE[] = "content/tape01/tape.json";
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
struct Stat { volatile u32 n, most, sum, bytes; };
static Stat s_rd, s_wr;
static void stat_add(Stat& s, u32 t, u32 bytes) { s.n = s.n + 1; s.sum = s.sum + t; s.bytes = s.bytes + bytes; if (t > s.most) s.most = t; }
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
    const u64 t0 = vt_cycles();
    lock();
    Y_LSEEK(g_fd, off, 0, 0);
    int got = Y_READ(g_fd, buf, bytes);
    unlock();
    if (got < 0) return -1;
    for (u32 i = (u32)got; i < bytes; ++i) ((volatile u8*)buf)[i] = 0;    // behind the file's end: nothing was ever written there
    stat_add(s_rd, t256(vt_cycles() - t0), bytes);
    return (int)bytes;
}
extern "C" int vt_write_c(int h, u32 off, u32 bytes, void* buf, u32 a5, u32 a6) asm("vt_write_c");
extern "C" int vt_write_c(int h, u32 off, u32 bytes, void* buf, u32 a5, u32 a6) {
    if (vt_handle == -2) first_look();
    if (h != vt_handle) return ((Part6Fn)(void*)vt_write_room)(h, off, bytes, buf, a5, a6);
    if (g_fd < 0) return -1;
    if (g_free_kib < HARD_FLOOR_KIB) { g_room_refused = g_room_refused + 1; return -1; }
    const u64 t0 = vt_cycles();
    lock();
    Y_LSEEK(g_fd, off, 0, 0);
    const int w = Y_WRITE(g_fd, buf, bytes);
    unlock();
    stat_add(s_wr, t256(vt_cycles() - t0), bytes);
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
enum { OP_NONE, OP_NEW, OP_LOAD, OP_DELETE };
enum { R_OK, R_DISK, R_NO_TAPE, R_ROOM, R_FULL, R_IO, R_OTHER_SLOT, R_EMPTY, R_INERT, R_BAD_DOC, R_NOT_YET, R_THREAD, R_COUNT };
static Lib g_lib;
static volatile u32 g_booted, g_recovered, g_disk, g_passes, g_main_tcb, g_popup, g_armed = 1;
static volatile u32 g_t_switch;                                           // the last switch, cycles / 256
static volatile u32 g_t_flush, g_flushes;                                 // the last flush of the tape's file, cycles / 256; how many
static void* volatile g_list;                                             // TE's tape list's object, once it has built its rows
#ifdef VT_CUT
static volatile u32 g_cut_hit;                                            // a test build stops the main loop for good at one step
#define CUT(n) do { if ((VT_CUT) == (n)) { g_cut_hit = (n); for (;;) TE_SLEEP(100u); } } while (0)
#else
#define CUT(n) do { } while (0)
#endif

static u32 floor_kib() { const int o = op1f_option(&op1f_card_vtape, 0); return o == 1 ? 512u * 1024u : o == 2 ? 100u * 1024u : 1024u * 1024u; }
static u32 free_kib() {
    const u64 v = (u64)TE_FREE_SPACE("/yaffs2");
    const u32 lo = (u32)v, hi = (u32)(v >> 32);
    if (hi & 0x80000000u) return 0u;                                      // not known is no room
    return hi >= 0x400u ? 0xfffffffeu : (hi << 22) | (lo >> 10);
}
// TE's key handlers (LOAD, NEW, DELETE, NAME) run on the key thread, not in the main loop: TE's own eject and load run
// there, and so does everything of ours that changes the library. The main loop's step only looks, flushes and counts.
static volatile u32 g_list_tcb;
static void on_list() { const u32 t = R32(A_TCB); if (t != g_list_tcb) { g_list_tcb = t; ev(8, t, g_main_tcb); } }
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
// The switch, in one pass of the main loop: TE's own eject (it stops the tape and writes what it still held), the
// slot's small files changed, the open file changed, TE's own load. `again`: a start does it once more after a power
// cut (the slot's files are then nobody's: nothing is kept of them); it loads only when the slot was mounted.
static int switch_now(int from, int to, int fresh, int again) {
    const int slot = g_slot, mounted = TE_TAPE_INDEX() == slot;
    Sw s;
    if (!again) {
        if (mounted) { TE_MAP_FLUSH(); TE_EJECT(); if (R8(A_DOC_DIRTY)) ev(6, 1u); }
        CUT(1);
        if (from == 0) {                                                  // the slot's own tape leaves: its name as TE's list has it now
            char* js = (char*)B_BUF; const int is = file_get(P_INDEX, js, 8192u); char l[SC_LABEL];
            if (is > 0 && sc_label_get(js, (u32)is, slot, l) && l[0]) for (int k = 0; k < LABEL; ++k) g_lib.e[0].label[k] = k < LABEL - 1 ? l[k] : 0;
        }
        if (!docs_out(slot, from)) { if (mounted) TE_LOAD_TAPE(slot, 0); return R_IO; }
        CUT(2);
        s.magic = SW_MAGIC; s.from = (u32)from; s.to = (u32)to; s.fresh = (u32)fresh; s.tries = 0; s.sum = sum_of(&s, sizeof s - 4u);
        if (!file_put_by(P_SW_T, P_SW, &s, sizeof s)) { if (mounted) TE_LOAD_TAPE(slot, 0); return R_IO; }
        CUT(3);
    } else if (mounted) TE_EJECT();
    const int in = docs_in(slot, to);
    if (in <= 0) {                                                        // the other tape's files would not come: the first one's again
        const int back = !again && docs_in(slot, from) > 0;
        if (back) TE_FILE_REMOVE(P_SW);
        if (mounted || !again) TE_LOAD_TAPE(slot, 0);
        return in < 0 ? R_BAD_DOC : R_IO;
    }
    CUT(4);
    const int wrote = cur_write(slot, to);
    CUT(5);
    point_at(to);
    if (!wrote) return R_IO;                                              // the marker stays: the next start does it again
    TE_FILE_REMOVE(P_SW);
    CUT(6);
    label_set(slot, g_lib.e[to].label);
    lib_write();                                                          // the length and the type of the tape that left
    CUT(7);
    if (mounted || !again) TE_LOAD_TAPE(slot, again ? 0 : fresh);
    CUT(8);
    return R_OK;
}
// The start's step, in two parts. The library's list is read as soon as the base has given the working memory, and
// from then on TE's list shows it. A switch a power cut caught, and the name of the slot after a way back, wait until
// the main loop has run for some seconds (300 passes); until then nothing of the library is changed.
static volatile u32 g_lib_read;
static void boot_step() {
    if (!g_lib_read) {
        if (file_get(P_LIB, &g_lib, sizeof g_lib) != (int)sizeof g_lib || g_lib.magic != LIB_MAGIC || g_lib.sum != sum_of(&g_lib, sizeof g_lib - 4u)) {
            for (u32 i = 0; i < sizeof g_lib; ++i) ((volatile u8*)&g_lib)[i] = 0;
            g_lib.e[0].used = 1;
        }
        for (int n = 0; n <= LIB_MOST; ++n) g_lib.e[n].label[LABEL - 1] = 0;
        g_free_kib = free_kib();
        g_lib_read = 1;
        if (!g_fell && (g_inert || TE_FILE_SIZE(P_SW) < 0) && !(g_cur > 0 && g_lib.e[g_cur].strikes)) {
            if (TE_FILE_SIZE(P_FB) >= 0) TE_FILE_REMOVE(P_FB);
            if (TE_FILE_SIZE(P_SW_T) >= 0) TE_FILE_REMOVE(P_SW_T);
            if (TE_FILE_SIZE(P_COPY_T) >= 0) TE_FILE_REMOVE(P_COPY_T);
            g_booted = 1;
            ev(1, (u32)g_slot, (u32)g_cur, (u32)vt_handle, (u32)g_fd, (g_inert << 8) | g_fell, g_recovered, g_free_kib >> 10);
        }
        return;
    }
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
    if (g_fell) {                                                         // the start went back to the slot's own tape: its name, and a mark on the tape that was left
        Fb f;
        if (file_get(P_FB, &f, sizeof f) == (int)sizeof f && f.magic == FB_MAGIC && f.tape >= 1u && f.tape <= (u32)LIB_MOST && g_lib.e[f.tape].used) {
            if (g_lib.e[f.tape].strikes < 250u) g_lib.e[f.tape].strikes++;
            lib_write();
        }
        if (g_lib.e[0].label[0]) label_set(g_slot, g_lib.e[0].label);
    } else if (g_cur > 0 && g_lib.e[g_cur].strikes) { g_lib.e[g_cur].strikes = 0; lib_write(); }
    if (TE_FILE_SIZE(P_FB) >= 0) TE_FILE_REMOVE(P_FB);
    g_free_kib = free_kib();
    g_booted = 1;
    ev(1, (u32)g_slot, (u32)g_cur, (u32)vt_handle, (u32)g_fd, (g_inert << 8) | g_fell, g_recovered, g_free_kib >> 10);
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
// A new tape of the library, loaded into the slot. `type`: the tape type TE's list shows now (TE's own NEW gives it).
static int do_new(u32 type) {
    if (g_disk) return R_DISK;
    if (g_inert) return R_INERT;
    if (!g_booted) return R_NOT_YET;
    const int mounted = TE_TAPE_INDEX();
    if (g_slot < 0 && mounted < 0) return R_NO_TAPE;
#ifdef VT_FULL
    if (g_writes >= 8u) { g_popup = g_popup + 1; return R_ROOM; }
#endif
    if (free_kib() < floor_kib()) { g_popup = g_popup + 1; return R_ROOM; }
    int n;
    for (n = 1; n <= LIB_MOST && g_lib.e[n].used; ++n) { }
    if (n > LIB_MOST) return R_FULL;
    if (type > 3u) type = 0;
    if (g_slot < 0) {                                                     // the first one: the mounted tape's slot is the one
        const int part = find_part(mounted);
        if (part < 0) return R_IO;
        g_slot = mounted; g_part = part;
        char* js = (char*)B_BUF; const int is = file_get(P_INDEX, js, 8192u);
        char l[SC_LABEL];
        if (is <= 0 || !sc_label_get(js, (u32)is, mounted, l)) { u32 at = put(l, 0, "tape "); put_n(l, at, (u32)mounted + 1u); }
        for (int k = 0; k < LABEL; ++k) g_lib.e[0].label[k] = k < LABEL - 1 ? l[k] : 0;
        g_lib.e[0].used = 1;
        if (!cur_write(g_slot, 0)) { g_slot = -1; g_part = -1; return R_IO; }
    }
    // the new tape's files: an empty audio file, TE's own template of a document with the type, a map that names nothing
    char p[40];
    int ok = 1;
    path_lib(p, n, ".raw"); ok = file_put(p, B_BUF, 0) && ok;
    {   // TE's template names no tape type (-1): TE's own NEW gives it one before the load.
        char* js = (char*)B_BUF; const int is = file_get(P_TEMPLATE, js, 4096u);
        static const char key[] = "\"tape_type\"";
        int at = -1;
        for (int i = 0; is > 0 && at < 0 && i + (int)sizeof key < is; ++i) { int k = 0; while (key[k] && js[i + k] == key[k]) ++k; if (!key[k]) at = i + k; }
        while (at >= 0 && at < is && (js[at] == ' ' || js[at] == ':' || js[at] == '\t')) ++at;
        if (at < 0 || at + 1 >= is || js[at] != '-' || js[at + 1] != '1') ok = 0;
        else { js[at] = ' '; js[at + 1] = (char)('0' + type); path_lib(p, n, ".json"); ok = file_put_by(P_COPY_T, p, js, (u32)is) && ok; }
    }
    u8* m = B_BUF; m[0] = 'M'; m[1] = 'B'; m[2] = 1; m[3] = 0;
    for (u32 i = 4; i < (u32)SC_MAP_FILE; ++i) m[i] = 0xff;
    path_lib(p, n, ".map"); ok = file_put_by(P_COPY_T, p, m, (u32)SC_MAP_FILE) && ok;
    path_lib(p, n, ".ext"); ok = file_put_by(P_COPY_T, p, m, 0) && ok;
    if (!ok) return R_IO;
    {   // TE's own name for a new tape (the date and a number); the number raised while the library has that name
        TeText tx; tx.own = 0; tx.size = 0; tx.room = 15u; tx.in[0] = 0;
        TE_NEW_NAME(&tx);
        char* l = g_lib.e[n].label;
        label_take(l, &tx);
        if (tx.room >= 16u) TE_FREE((void*)tx.at);
        u32 len = 0; while (l[len]) ++len;
        if (len < 2u) { u32 at = put(l, 0, "tape "); put_n(l, at, (u32)n + 8u); }
        else for (int tries = 0; tries < 99 && label_used(l); ++tries) {
            if (l[len - 1] >= '0' && l[len - 1] < '9') l[len - 1]++;
            else if (l[len - 2] >= '0' && l[len - 2] < '9') { l[len - 1] = '0'; l[len - 2]++; }
            else break;
        }
    }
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
static int do_load(int n) {
    if (g_disk) return R_DISK;
    if (g_inert) return R_INERT;
    if (!g_booted) return R_NOT_YET;
    if (g_slot < 0 || (u32)n > (u32)LIB_MOST || !g_lib.e[n].used) return R_EMPTY;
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
    if (!g_booted) return R_NOT_YET;
    if (n <= 0 || n > LIB_MOST || !g_lib.e[n].used || n == g_cur) return R_EMPTY;
    static const char* const tails[4] = { ".raw", ".json", ".map", ".ext" };
    char p[40];
    g_lib.e[n].used = 0;
    if (!lib_write()) { g_lib.e[n].used = 1; return R_IO; }               // the list first: a file with no row is only room
    for (int k = 0; k < 4; ++k) { path_lib(p, n, tails[k]); if (TE_FILE_SIZE(p) >= 0) TE_FILE_REMOVE(p); }
    g_free_kib = free_kib();
    return R_OK;
}
#if defined(VT_FILL4)
#define VT_FILL 3876
#elif defined(VT_FILL8)
#define VT_FILL 7752
#endif
#ifdef VT_FILL
// A TEST BUILD ONLY (VT_FILL4: 3,876 chunks, a full four-track tape; VT_FILL8: 7,752, eight tracks): what a tape of that many chunks costs on the disk. From the main loop, a chunk a
// pass, noise (a tape's audio does not pack) into user/pf/vtape/fill.raw; the free room is said every 256 chunks.
static void fill_step() {
    static i32 fd = -2; static u32 n, lcg = 1u, free0; static u64 t0;
    if (g_passes < 600u || fd == -1) return;
    if (fd == -2) {
        free0 = free_kib(); t0 = vt_cycles();
        fd = TE_FOPEN("user/pf/vtape/fill.raw", "w+b");
        ev(7, 0, free0, (u32)fd);
        if (fd < 0) { fd = -1; return; }
    }
    if (n < (u32)(VT_FILL)) {
        u32* b = (u32*)B_BUF; int ok = 1;
        for (int half = 0; half < 2; ++half) {
            for (u32 i = 0; i < 16384u; ++i) { lcg = lcg * 1664525u + 1013904223u; b[i] = lcg; }
            ok = ok && Y_WRITE(fd, b, 65536u) == 65536;
        }
        ++n;
        if (!ok) { ev(7, 0xbad, n, free_kib()); Y_CLOSE(fd); fd = -1; return; }
        if ((n & 255u) == 0u || n == (u32)(VT_FILL)) ev(7, n, free_kib(), free0, t256(vt_cycles() - t0) >> 8);
        return;
    }
    Y_CLOSE(fd); fd = -1;
    ev(7, 0xd0e, (u32)TE_FILE_SIZE("user/pf/vtape/fill.raw") >> 10, free_kib(), free0);
}
#endif
#ifdef VT_TAIL
// A TEST BUILD ONLY (VT_TAIL): at a start with a library tape in the slot, what the tape's file holds of the chunks the
// slot's map names: how many chunks, how many of their 4 KiB pieces are all zeros, and a sum of every word, for a test
// that cuts the power at different moments after a take and holds the starts' lines against each other. And a line
// at every flush of the tape's file.
static void tail_step() {
    static u32 done;
    if (done || g_cur <= 0 || g_fd < 0 || g_passes < 500u) return;
    done = 1;
    char p[40]; path_tape(p, g_slot, "_map.bin");
    static u8 seen[1024];
    u8* m = B_BUF + 8192u;
    if (file_get(p, m, 8192u) != (int)SC_MAP_FILE) { ev(9, 0xbad); return; }
    for (u32 i = 0; i < 1024u; ++i) seen[i] = 0;
    for (u32 i = 0; i < 3876u; ++i) { const u32 ch = (u32)m[4u + 2u * i] | ((u32)m[5u + 2u * i] << 8); if (ch < 8192u) seen[ch >> 3] |= (u8)(1u << (ch & 7u)); }
    // and 8 tracks' tables of tracks 5 to 8 (its file beside the map: 16 bytes of head, then 3,876 chunk numbers)
    path_tape(p, g_slot, "_ext.bin");
    if (file_get(p, m, 32768u) >= 16 + 7752 && m[0] == 'X' && m[1] == 'M')   // the file is 27 KiB with its sections
        for (u32 i = 0; i < 3876u; ++i) { const u32 ch = (u32)m[16u + 2u * i] | ((u32)m[17u + 2u * i] << 8); if (ch < 8192u) seen[ch >> 3] |= (u8)(1u << (ch & 7u)); }
    path_tape(p, g_slot, "_map.bin");
    u32 chunks = 0, zero = 0, sum = 0, last = 0, last_zero = 0;
    u32* b = (u32*)B_BUF;
    for (u32 ch = 0; ch < 8192u; ++ch) {
        if (!(seen[ch >> 3] & (1u << (ch & 7u)))) continue;
        ++chunks; last = ch; last_zero = 0;
        for (u32 piece = 0; piece < 32u; ++piece) {
            lock(); Y_LSEEK(g_fd, (ch << 17) + (piece << 12), 0, 0); const int got = Y_READ(g_fd, b, 4096u); unlock();
            u32 any = 0;
            for (u32 i = 0; i < 1024u; ++i) { const u32 w = (int)(4u * i) < got ? b[i] : 0u; any |= w; sum = ((sum << 1) | (sum >> 31)) ^ w; }
            if (!any) { ++zero; ++last_zero; }
        }
    }
    ev(9, chunks, zero, sum, last, last_zero, (u32)TE_FILE_SIZE(p));
}
#endif
static void said(u32 op, int code, int n) { ev(3, op, (u32)code, (u32)n, g_t_switch, (u32)g_cur, (u32)vt_handle, g_free_kib >> 10, (u32)lib_count()); }
static void service_step() {
    ++g_passes;
    if (!g_main_tcb) g_main_tcb = R32(A_TCB);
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
    // flushed: seen in a cut test, where 18 KiB of the last write were not on the card seconds later. So once the tape's
    // file has not been written for about a second, it is flushed: the end of a take is on the card then.
    {
        static u32 seen, still, dirty;
        const u32 wn = g_writes;
        if (wn != seen) { seen = wn; still = 0; dirty = 1; }
        else if (dirty && ++still >= 50u) {
            dirty = 0;
            const u64 t0 = vt_cycles();
            lock(); if (g_fd >= 0) Y_FLUSH(g_fd); unlock();
            g_t_flush = t256(vt_cycles() - t0); g_flushes = g_flushes + 1;
#ifdef VT_TAIL
            ev(10, g_flushes, g_writes);
#endif
        }
    }
    if ((g_passes & 63u) == 0u) g_free_kib = free_kib();
#ifdef VT_FULL
    // A TEST BUILD ONLY: after the eighth write to a tape's file the disk is said to be nearly full (1 MiB free)
    if (g_writes >= 8u) g_free_kib = 1024u;
#endif
    if ((g_passes & 511u) == 0u && (s_rd.n || s_wr.n)) {                    // every ten seconds or so: the file's reads and writes
        ev(2, s_rd.n, s_rd.sum, s_rd.most, s_wr.n, s_wr.sum, s_wr.most, g_free_kib >> 10, (g_room_refused << 28) | (g_flushes << 20) | (g_t_flush > 0xfffffu ? 0xfffffu : g_t_flush));
        s_rd.n = 0; s_rd.sum = 0; s_rd.most = 0; s_wr.n = 0; s_wr.sum = 0; s_wr.most = 0;
    }
#ifdef VT_FILL
    fill_step();
#endif
#ifdef VT_TAIL
    tail_step();
#endif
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
//   - the library's tapes follow in the order they were made (tape number 8 + its number in the library). The one in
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
// Which tape a row is, for the log: 0..7 a slot of TE's, 8 the unit tape, 8 + n the library's tape n, 99 the free room;
// 0x80 added when it is the tape loaded now.
static u32 row_who(i32 num, int mounted) {
    u32 who;
    if (num == ROW_INFO) return 99u;
    if (num >= ROW_BASE) who = (u32)num;
    else if (g_slot >= 0 && num == g_slot) who = (u32)ROW_BASE + (u32)(g_cur > 0 ? g_cur : 0);
    else who = (u32)num;
    if (num < ROW_BASE && num == mounted) who |= 0x80u;
    return who;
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
    if (g_booted && !g_inert && g_slot >= 0) {
        const u32 type = *(u32*)((u8*)list + 0x7c);
        // the tape the highlight belongs on: TE's row under its cursor (the loaded tape's when `select`), or the row
        // the highlight was on in the list as it was last handed to the screen
        i32 want = -1;
        if (sel) { if ((u32)cursor < vec_rows(rows)) want = ((i32*)rows->begin)[cursor]; }
        else if ((u32)cursor < g_last_n) want = g_last_rows[cursor];
#ifndef VT_V1_ROWS
        if (g_cur > 0) {                                                  // the slot's row stands for the unit tape
            int p = -1; u32 before = 0;
            for (u32 i = 0; i < vec_rows(rows); ++i) { const i32 r = ((i32*)rows->begin)[i]; if (r == g_slot) p = (int)i; else if (r < g_slot) ++before; }
            const char* l0 = g_lib.e[0].label[0] ? g_lib.e[0].label : "tape";
            const int shown = g_lib.e[0].type == type;
            if (p >= 0 && shown) row_rename(rows, names, (u32)p, ROW_BASE, l0);
            else if (p >= 0) row_remove(rows, names, (u32)p);                // the slot holds a tape of this type, the unit tape is of another
            else if (shown) row_insert(rows, names, before, ROW_BASE, l0);   // and the other way round
        }
        u8 done[LIB_MOST + 1];
        for (int n = 0; n <= LIB_MOST; ++n) done[n] = 0;
        for (;;) {                                                        // the library's tapes in the order they were made
            int best = -1;
            for (int n = 1; n <= LIB_MOST; ++n)
                if (g_lib.e[n].used && !done[n] && g_lib.e[n].type == type && (best < 0 || g_lib.e[n].seq < g_lib.e[best].seq)) best = n;
            if (best < 0) break;
            done[best] = 1;
            row_add(rows, names, best == g_cur ? g_slot : ROW_BASE + best, g_lib.e[best].label[0] ? g_lib.e[best].label : "tape");
        }
#else
        // A TEST BUILD ONLY (VT_V1_ROWS): vtape 1's rows, for the test that fails before the fix: the slot's row is the
        // tape in it, the library's other tapes (the unit tape among them) follow in the library's order
        for (int n = 0; n <= LIB_MOST; ++n)
            if (g_lib.e[n].used && n != g_cur && g_lib.e[n].type == type) row_add(rows, names, ROW_BASE + n, g_lib.e[n].label[0] ? g_lib.e[n].label : "tape");
#endif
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
    {   // the rows as handed to the screen, kept for the next build and said on the log
        const u32 n = vec_rows(rows), mounted = (u32)TE_TAPE_INDEX();
        g_last_n = n < (u32)ROWS_KEPT ? n : (u32)ROWS_KEPT;
        u32 w[7] = { 0, 0, 0, 0, 0, 0, 0 };
        for (u32 i = 0; i < n; ++i) {
            const i32 r = ((i32*)rows->begin)[i];
            if (i < (u32)ROWS_KEPT) g_last_rows[i] = r;
            if (i < 28u) w[i >> 2] |= row_who(r, (int)mounted) << (8u * (i & 3u));
        }
        ev(11, (n < 28u ? n : 28u) | ((u32)(cursor & 0xff) << 8) | (sel << 16), w[0], w[1], w[2], w[3], w[4], w[5], w[6]);
    }
    TE_VIEW_NAMES(view, rows_at, names_at, cursor);
}
// TE's load(tape, fresh), at its first instruction. A row of the library is put into the slot; everything else is TE's.
extern "C" void vt_load_c(i32 tape, i32 fresh) OP1F_NAMED("vt_load_c");
extern "C" void vt_load_c(i32 tape, i32 fresh) {
    if (tape < ROW_BASE) { TE_LOAD_TAPE(tape, fresh); return; }
    if (tape == ROW_INFO) return;
    const int n = tape - ROW_BASE;
    on_list();
    said(OP_LOAD, do_load(n), n);
}
// TE's delete of the highlighted tape, at its first instruction. A row of the library: its files go. The slot's row
// while a library tape is in it: the slot's own tape comes back first, then the library tape's files go. The slot's
// own tape while the library holds others is kept (the way back of a start needs it): nothing is deleted.
extern "C" void vt_delete_c(void* list) OP1F_NAMED("vt_delete_c");
extern "C" void vt_delete_c(void* list) {
    const int row = TE_LIST_ROW(list);
    const int ours = row >= ROW_BASE || (g_booted && g_slot >= 0 && row == g_slot && (g_cur > 0 || lib_count() > 0));
    if (!ours || g_inert) { ((Void1Fn)(void*)vt_delete_room)((u32)list); return; }
    int c, n = row - ROW_BASE;
    on_list();
    if (row == ROW_INFO) c = R_EMPTY;
    else if (row >= ROW_BASE) c = do_delete(n);
    else if (g_cur > 0) { n = g_cur; c = do_load(0); if (c == R_OK) c = do_delete(n); }
    else c = R_OTHER_SLOT;
    TE_LIST_BUILD(list, 1);
    TE_LIST_STATE(list, 0);
    said(OP_DELETE, c, n);
}
// In TE's NEW and in its copy of a tape: the call that asks for a free slot (the list's object is still in R0).
// NEW with all eight slots used makes a tape in the library. A copy of a library row that is not in a slot is not
// made (TE's copy reads a slot's partition): answered as "no free slot", which TE takes as nothing to do.
extern "C" int vt_new_slot(void* list) OP1F_NAMED("vt_new_slot");
extern "C" int vt_new_slot(void* list) {
    const int slot = TE_FREE_SLOT();
    if (slot != -1 || g_inert) return slot;
    on_list();
    const int c = do_new(*(u32*)((u8*)list + 0x7c));
    said(OP_NEW, c, g_cur);
    if (c == R_OK) { TE_MODE(2u); TE_LIST_BUILD(list, 1); }
    return -1;
}
// Where the list's screen asks for a free slot to light or dim its NEW key: lit too while the library can take a tape.
extern "C" int vt_new_lit() OP1F_NAMED("vt_new_lit");
extern "C" int vt_new_lit() {
    const int slot = TE_FREE_SLOT();
    if (slot != -1 || g_inert || !g_booted) return slot;
    return lib_count() < LIB_MOST ? 0 : -1;
}
extern "C" int vt_copy_slot(void* list) OP1F_NAMED("vt_copy_slot");
extern "C" int vt_copy_slot(void* list) {
    if (TE_LIST_ROW(list) >= ROW_BASE) return -1;
    return TE_FREE_SLOT();
}
// TE's NAME, where it sets the row's new name. A row of the library keeps it in the library's list; the slot's row
// keeps it there too, for the tape that is in the slot.
extern "C" void vt_name_set(int row, const TeText* text) OP1F_NAMED("vt_name_set");
extern "C" void vt_name_set(int row, const TeText* text) {
    if (g_booted && !g_inert && g_slot >= 0) {
        const int n = row >= ROW_BASE ? row - ROW_BASE : row == g_slot ? g_cur : -1;
        if (n >= 0 && n <= LIB_MOST && g_lib.e[n].used && text->size) { label_take(g_lib.e[n].label, text); lib_write(); }
    }
    if (row < ROW_BASE) TE_SET_LABEL(row, text);
}
// Where TE hands the highlighted tape's length to its screen (seconds / 360, a float). For a row of the library TE
// has asked a slot that is not there; ours gives the length the tape's document had when it left the slot.
extern "C" void vt_list_dur(u32 value, u32 r1, u32 r2) OP1F_NAMED("vt_list_dur");
extern "C" void vt_list_dur(u32 value, u32 r1, u32 r2) {
    void* list = g_list;
    if (list && g_booted) {
        const int row = TE_LIST_ROW(list);
        // TE's screen stops the unit on a length below 0 (seen: -1.0, TE's answer for a tape with no document, on the
        // free room's row), so every row of ours gets a length of its own, 0 to 360 seconds
        if (row >= ROW_BASE) { const u32 secs = row - ROW_BASE <= LIB_MOST ? g_lib.e[row - ROW_BASE].secs : 0u; value = ROM_FDIV(ROM_I2F((i32)(secs > 360u ? 360u : secs)), 0x43b40000u); }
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
        op1f_log(3, "op1f/vtape.cpp", 14, "vtape: the keys' map %s on the tape list", (map && l0 && l1 && hot) ? "found" : "NOT found");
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
    static struct { u32 asked, said, popup, refused, up, since; void* doc; } ui;
    if (now->bytes < 40u) return;
    vk_frame(now);
    const u32 ms = now->ms;
    g_disk = now->disk ? 1 : 0;
    if (!ui.asked) {
        ui.asked = 1;
        void* d = op1f_picture(&op1f_card_vtape, "vtape-popup.svg");
        if (d) { void* bar = op1f_node(d, "sn_bar"); if (bar) op1f_show(bar, 0); }
        ui.doc = d;
        op1f_log(3, "op1f/vtape.cpp", 1, "vtape 3: for the emulator. The popup's picture %s", d ? "made" : "NOT made");
    }
#ifdef VT_CUT
    if (g_cut_hit && !ui.said) { ui.said = 1; op1f_log(3, "op1f/vtape.cpp", 9, "vtape: CUT %u reached: the main loop stands", g_cut_hit); }
#endif
    if (!now->disk && g_ev_out != g_ev_in) {
        const Ev& x = g_ev[g_ev_out % EVS];
        if (x.code == 1) op1f_log(3, "op1f/vtape.cpp", 2, "vtape: start: slot %d, the library's tape %d in it, handle %d, file %d, way back %u (bit 8: switched off; 1 a start before did not end, 2 no audio file), a switch a power cut caught %u (1 done again, 2 failed, 3 unreadable, 4 given up), %u MiB free",
                                  (i32)x.v[0], (i32)x.v[1], (i32)x.v[2], (i32)x.v[3], x.v[4], x.v[5], x.v[6]);
        else if (x.code == 2) op1f_log(3, "op1f/vtape.cpp", 3, "vtape: the file: %u reads, %u in all, %u the longest; %u writes, %u in all, %u the longest (cycles / 256); %u MiB free; %u writes refused for room; %u flushes since the start, the last %u",
                                       x.v[0], x.v[1], x.v[2], x.v[3], x.v[4], x.v[5], x.v[6], x.v[7] >> 28, (x.v[7] >> 20) & 0xffu, x.v[7] & 0xfffffu);
        else if (x.code == 3) op1f_log(3, "op1f/vtape.cpp", 4, "vtape: op %u (1 new, 2 load, 3 delete) code %u (0 done, 1 disk mode, 2 no tape, 3 room, 4 list full, 5 disk error, 6 the slot's own tape is kept, 7 nothing there, 8 switched off, 9 bad document, 10 not yet, 11 wrong thread), tape %d, %u cycles / 256; now tape %d in the slot, handle %d, %u MiB free, %u tapes in the library",
                                       x.v[0], x.v[1], (i32)x.v[2], x.v[3], (i32)x.v[4], (i32)x.v[5], x.v[6], x.v[7]);
        else if (x.code == 5) op1f_log(3, "op1f/vtape.cpp", 5, "vtape: the start's count was %u; way back %u (1 a start before did not end, 2 no audio file); switched off %u; tape %d in the slot, file %d",
                                       x.v[0], x.v[1], x.v[2], (i32)x.v[3], (i32)x.v[4]);
        else if (x.code == 7) op1f_log(3, "op1f/vtape.cpp", 8, "vtape: fill: %u chunks written (0xbad failed, 0xd0e closed), %u, %u, %u", x.v[0], x.v[1], x.v[2], x.v[3]);
#ifdef VT_TAIL
        else if (x.code == 9) op1f_log(3, "op1f/vtape.cpp", 11, "vtape: tail: %u chunks named, %u pieces of 4 KiB all zeros, sum %08x, the highest chunk %u with %u zero pieces", x.v[0], x.v[1], x.v[2], x.v[3], x.v[4]);
        else if (x.code == 10) op1f_log(3, "op1f/vtape.cpp", 12, "vtape: flush %u of the tape's file, after write %u", x.v[0], x.v[1]);
#endif
        else if (x.code == 8) op1f_log(3, "op1f/vtape.cpp", 10, "vtape: the tape list's keys come on the task %08x (the main loop's is %08x)", x.v[0], x.v[1]);
        else if (x.code == 11) {                                          // the list's rows: t1..t8 TE's slots, u the unit tape, L<n> the library's, free; * loaded, > the highlight
            char s[200]; u32 at = 0; const u32 n = x.v[0] & 0xffu, cur = (x.v[0] >> 8) & 0xffu;
            for (u32 i = 0; i < n && at < 180u; ++i) {
                const u32 who = (x.v[1u + (i >> 2)] >> (8u * (i & 3u))) & 0xffu, id = who & 0x7fu;
                if (i == cur) s[at++] = '>';
                if (who & 0x80u) s[at++] = '*';
                if (id == 99u) at = put(s, at, "free");
                else if (id == (u32)ROW_BASE) at = put(s, at, "u");
                else if (id > (u32)ROW_BASE) { s[at++] = 'L'; at = put_n(s, at, id - (u32)ROW_BASE); }
                else { s[at++] = 't'; at = put_n(s, at, id + 1u); }
                s[at++] = ' ';
            }
            s[at ? at - 1u : 0u] = 0;
            op1f_log(3, "op1f/vtape.cpp", 13, "vtape: rows %s (select %u)", s, (x.v[0] >> 16) & 1u);
        }
        else op1f_log(3, "op1f/vtape.cpp", 6, "vtape: note %u: %u", x.code, x.v[0]);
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
    if (ui.up && ms - ui.since > POPUP_MS) { ui.up = 0; op1f_page_close(&op1f_card_vtape); }
}
