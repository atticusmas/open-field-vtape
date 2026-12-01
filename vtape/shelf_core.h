// shelf_core.h: the parts of shelf that touch nothing of the unit: the shelf file's form, the sums, the tape
// document's padding ids read and written again, the tape list's label read and set, the chunks a map names.
// Freestanding (no library, no division): it needs nothing of the unit, so a computer can compile it as it is.
#ifndef SHELF_CORE_H
#define SHELF_CORE_H

typedef unsigned char sc_u8;
typedef unsigned short sc_u16;
typedef unsigned int sc_u32;
typedef int sc_i32;

enum {
    SC_TRACKS = 4, SC_CHUNKS = 969, SC_MAP_WORDS = SC_TRACKS * SC_CHUNKS, SC_MAP_FILE = 4 + 2 * SC_MAP_WORDS,   // 7,756 bytes
    SC_POOL = 8192, SC_NONE = 0xffff, SC_CHUNK_BYTES = 0x20000, SC_PAD_BYTES = 4096,
    SC_LABEL = 32, SC_PADS_MOST = 2048, SC_JSON_MOST = 60 * 1024
};
enum : sc_u32 { SC_MAGIC = 0x3153464fu /* "OFS1" */, SC_END = 0x4553464fu /* "OFSE" */, SC_VERSION = 1u };

// A shelf file, little-endian, written from its start to its end with no seek:
//   the head (below, 128 bytes; its last word the CRC-32 of the 124 before it)
//   the tape's document as it stood on the disk (json_bytes)
//   the tape's map file as it stood on the disk (7,756 bytes)
//   the padding table: n_pads x { the id the document names, 1 when its block follows }
//   the padding blocks, in the table's order: each its CRC-32, then 4,096 bytes
//   the chunks, in rising order of their number on the tape they came from: each its CRC-32, then 128 KiB
//   the end: "OFSE", the chunks' count, all the chunks' CRCs exclusive-ored, the CRC-32 of the padding table
struct ScHead {
    sc_u32 magic, version, head_bytes;
    char label[SC_LABEL];                       // the tape's name in the tape list, ended by 0
    sc_u32 json_bytes, json_crc, map_crc;
    sc_u32 n_chunks, n_pads, n_blocks;          // chunks; padding ids named; of them, blocks carried
    sc_u32 slot, seq;                           // the slot it was saved from (0..7); a count that rises with every save
    sc_u32 bytes;                               // the whole file's length
    sc_u32 when;                                // the unit's clock at the save: month << 24 | day << 16 | hour << 8 | minute, 0 unknown
    sc_u32 clips;                               // the clips the document names (its padding arrays)
    sc_u32 spare[9];
    sc_u32 head_crc;
};
struct ScPad { sc_i32 id; sc_u32 has; };

static inline void sc_crc_table(sc_u32* t) {
    for (sc_u32 i = 0; i < 256u; ++i) { sc_u32 c = i; for (int k = 0; k < 8; ++k) c = (c & 1u) ? 0xedb88320u ^ (c >> 1) : c >> 1; t[i] = c; }
}
// zlib's CRC-32, as 8 tracks and the loader use it. Start with 0.
static inline sc_u32 sc_crc(const sc_u32* t, sc_u32 crc, const void* data, sc_u32 bytes) {
    const sc_u8* p = (const sc_u8*)data; sc_u32 c = ~crc;
    for (sc_u32 i = 0; i < bytes; ++i) c = t[(c ^ p[i]) & 0xffu] ^ (c >> 8);
    return ~c;
}
static inline sc_u32 sc_head_sum(const sc_u32* t, const ScHead* h) { return sc_crc(t, 0, h, sizeof(ScHead) - 4u); }
static inline int sc_head_ok(const sc_u32* t, const ScHead* h) {
    return h->magic == SC_MAGIC && h->version == SC_VERSION && h->head_bytes == sizeof(ScHead) && h->json_bytes > 0u
        && h->json_bytes <= (sc_u32)SC_JSON_MOST && h->n_chunks <= (sc_u32)SC_POOL && h->n_pads <= (sc_u32)SC_PADS_MOST
        && h->n_blocks <= h->n_pads && h->slot < 8u && h->label[SC_LABEL - 1] == 0 && h->head_crc == sc_head_sum(t, h);
}
// The whole file's length for a head.
static inline sc_u32 sc_file_bytes(const ScHead* h) {
    return (sc_u32)sizeof(ScHead) + h->json_bytes + (sc_u32)SC_MAP_FILE + h->n_pads * (sc_u32)sizeof(ScPad)
        + h->n_blocks * (4u + (sc_u32)SC_PAD_BYTES) + h->n_chunks * (4u + (sc_u32)SC_CHUNK_BYTES) + 16u;
}

// The map file: "MB", version 1, then 4 x 969 chunk numbers. 0 when it is not that.
static inline const sc_u16* sc_map_words(const sc_u8* file, sc_u32 bytes) {
    if (bytes != (sc_u32)SC_MAP_FILE || file[0] != 'M' || file[1] != 'B' || file[2] != 1 || file[3] != 0) return 0;
    return (const sc_u16*)(file + 4);
}
// The chunks a map names, each once, in rising order: bits is SC_POOL bits of the caller's (cleared here), list gets
// the numbers. Answers the count, or -1 when the map names a chunk outside the tape.
static inline int sc_chunks(const sc_u16* map, sc_u32* bits, sc_u16* list) {
    for (int i = 0; i < SC_POOL / 32; ++i) bits[i] = 0;
    for (int i = 0; i < SC_MAP_WORDS; ++i) {
        const sc_u32 c = map[i];
        if (c == (sc_u32)SC_NONE) continue;
        if (c >= (sc_u32)SC_POOL) return -1;
        bits[c >> 5] |= 1u << (c & 31u);
    }
    int n = 0;
    for (sc_u32 c = 0; c < (sc_u32)SC_POOL; ++c) if ((bits[c >> 5] >> (c & 31u)) & 1u) list[n++] = (sc_u16)c;
    return n;
}
// A map's numbers changed: where[old] is the new number of each chunk the map names.
static inline void sc_remap(sc_u16* map, const sc_u16* where) {
    for (int i = 0; i < SC_MAP_WORDS; ++i) if (map[i] != (sc_u16)SC_NONE) map[i] = where[map[i]];
}

static inline int sc_space(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }
// The next `"key"` followed by a colon, outside any text, from `at` on: answers the place behind the colon (and
// spaces), or -1. A text's escaped quote is passed over.
static inline sc_i32 sc_find_key(const char* js, sc_u32 n, sc_u32 at, const char* key) {
    sc_u32 kl = 0; while (key[kl]) ++kl;
    sc_u32 i = at;
    while (i < n) {
        if (js[i] != '"') { ++i; continue; }
        const sc_u32 s = i + 1; sc_u32 e = s;
        while (e < n && js[e] != '"') { if (js[e] == '\\') ++e; ++e; }
        if (e >= n) return -1;
        sc_u32 j = e + 1;
        while (j < n && sc_space(js[j])) ++j;
        if (j < n && js[j] == ':') {
            int same = (e - s) == kl;
            for (sc_u32 k = 0; same && k < kl; ++k) same = js[s + k] == key[k];
            ++j; while (j < n && sc_space(js[j])) ++j;
            if (same) return (sc_i32)j;
            i = j;                                      // a key that is another: go on behind its colon
        } else i = e + 1;                               // a text that is a value
    }
    return -1;
}
// A whole number at js[*at] (a minus allowed): 1 and the number, *at behind it; 0 when there is none.
static inline int sc_number(const char* js, sc_u32 n, sc_u32* at, sc_i32* out) {
    sc_u32 i = *at; int neg = 0; sc_u32 v = 0, digits = 0;
    if (i < n && js[i] == '-') { neg = 1; ++i; }
    while (i < n && js[i] >= '0' && js[i] <= '9' && digits < 10u) { v = v * 10u + (sc_u32)(js[i] - '0'); ++i; ++digits; }
    if (!digits) return 0;
    *out = neg ? -(sc_i32)v : (sc_i32)v; *at = i; return 1;
}
static inline sc_u32 sc_div10(sc_u32 n) {                 // n / 10 with shifts (nothing is divided)
    sc_u32 q = (n >> 1) + (n >> 2); q += q >> 4; q += q >> 8; q += q >> 16; q >>= 3;
    return q + ((n - q * 10u) >= 10u ? 1u : 0u);
}
static inline sc_u32 sc_put_number(char* out, sc_i32 v) {
    char d[12]; sc_u32 k = 0, n = 0; sc_u32 u = v < 0 ? (sc_u32)(-v) : (sc_u32)v;
    do { const sc_u32 q = sc_div10(u); d[k++] = (char)('0' + (u - q * 10u)); u = q; } while (u);
    if (v < 0) out[n++] = '-';
    while (k) out[n++] = d[--k];
    return n;
}
// Every padding id of a tape's document, each occurrence in its order: the numbers of every array a key "padding"
// names. With `out` 0 it only reads: ids gets up to `most` numbers and the count is answered (-1: a form it does not
// know, or more than `most`). With `out` it writes the document again into out[room] with occurrence k's number
// replaced by news[k], and answers the new length (-1: no room, or not the count it was told).
static inline sc_i32 sc_pads(const char* js, sc_u32 n, sc_i32* ids, sc_u32 most, char* out, sc_u32 room, const sc_i32* news, sc_u32 count) {
    sc_u32 at = 0, k = 0, o = 0, copied = 0;
    for (;;) {
        const sc_i32 p = sc_find_key(js, n, at, "padding");
        if (p < 0) break;
        sc_u32 i = (sc_u32)p;
        if (i >= n || js[i] != '[') return -1;
        ++i;
        for (;;) {
            while (i < n && sc_space(js[i])) ++i;
            if (i < n && js[i] == ']') { ++i; break; }
            const sc_u32 start = i; sc_i32 v;
            if (!sc_number(js, n, &i, &v)) return -1;
            if (out) {
                if (k >= count) return -1;
                if (o + (start - copied) + 12u > room) return -1;
                for (sc_u32 c = copied; c < start; ++c) out[o++] = js[c];
                o += sc_put_number(out + o, news[k]);
                copied = i;
            } else { if (k >= most) return -1; ids[k] = v; }
            ++k;
            while (i < n && sc_space(js[i])) ++i;
            if (i < n && js[i] == ',') ++i;
            else if (i >= n || js[i] != ']') return -1;
        }
        at = i;
    }
    if (!out) return (sc_i32)k;
    if (k != count || o + (n - copied) > room) return -1;
    for (sc_u32 c = copied; c < n; ++c) out[o++] = js[c];
    return (sc_i32)o;
}
// The tape list (user/tape_index.json: an array of objects with "label" and "active"): the place of the text of the
// label of entry `slot`, its first letter and the quote behind its last. 0 when there is none.
static inline int sc_label_span(const char* js, sc_u32 n, int slot, sc_u32* first, sc_u32* last) {
    sc_u32 at = 0;
    for (int e = 0;; ++e) {
        while (at < n && js[at] != '{') ++at;                // the entry's start
        if (at >= n) return 0;
        sc_u32 end = at; while (end < n && js[end] != '}') { if (js[end] == '"') { ++end; while (end < n && js[end] != '"') { if (js[end] == '\\') ++end; ++end; } } ++end; }
        if (end >= n) return 0;
        if (e == slot) {
            const sc_i32 p = sc_find_key(js, end, at, "label");
            if (p < 0 || js[p] != '"') return 0;
            sc_u32 q = (sc_u32)p + 1;
            while (q < end && js[q] != '"') { if (js[q] == '\\') ++q; ++q; }
            if (q >= end) return 0;
            *first = (sc_u32)p + 1; *last = q; return 1;
        }
        at = end + 1;
    }
}
static inline int sc_label_get(const char* js, sc_u32 n, int slot, char* out) {
    sc_u32 a, b;
    if (!sc_label_span(js, n, slot, &a, &b) || b - a >= (sc_u32)SC_LABEL) return 0;
    for (sc_u32 i = a; i < b; ++i) { if (js[i] == '\\') return 0; out[i - a] = js[i]; }
    for (sc_u32 i = b - a; i < (sc_u32)SC_LABEL; ++i) out[i] = 0;
    return 1;
}
// The list written again with entry `slot`'s label changed: the new length, or -1. A label holds no quote and no
// backslash (TE's names are letters, digits and a few marks).
static inline sc_i32 sc_label_set(const char* js, sc_u32 n, int slot, const char* label, char* out, sc_u32 room) {
    sc_u32 a, b, l = 0;
    while (label[l]) { if (label[l] == '"' || label[l] == '\\' || (sc_u8)label[l] < 32u) return -1; ++l; }
    if (!l || l >= (sc_u32)SC_LABEL || !sc_label_span(js, n, slot, &a, &b) || a + l + (n - b) > room) return -1;
    sc_u32 o = 0;
    for (sc_u32 i = 0; i < a; ++i) out[o++] = js[i];
    for (sc_u32 i = 0; i < l; ++i) out[o++] = label[i];
    for (sc_u32 i = b; i < n; ++i) out[o++] = js[i];
    return (sc_i32)o;
}
// 8 tracks' file of tracks 5 to 8 (user/tapeNN_ext.bin: "XM", version 1, 4 tracks, 969 chunks, two sums, then the
// numbers): how many chunks it names; -1 when it is not that file.
static inline int sc_ext_count(const sc_u8* file, sc_u32 bytes) {
    if (bytes < 16u + 2u * (sc_u32)SC_MAP_WORDS || file[0] != 'X' || file[1] != 'M') return -1;
    const sc_u16* w = (const sc_u16*)(file + 16);
    int n = 0;
    for (int i = 0; i < SC_MAP_WORDS; ++i) if (w[i] != (sc_u16)SC_NONE) ++n;
    return n;
}
#endif
