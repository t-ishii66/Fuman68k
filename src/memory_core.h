/* Original single-process allocator. Addresses are guest addresses, never host pointers. */
#ifndef FUMAN_MEMORY_CORE_H
#define FUMAN_MEMORY_CORE_H
typedef unsigned int mm_u32;
typedef char mm_requires_32_bit_uint[(sizeof(mm_u32) == 4) ? 1 : -1];
struct memory_arena {
    unsigned char *bytes;
    mm_u32 base, end;
    int active;
};
static mm_u32 mm_read(const struct memory_arena *m, mm_u32 p)
{
    const unsigned char *b = m->bytes + (p - m->base);
    return ((mm_u32)b[0] << 24) | ((mm_u32)b[1] << 16) |
           ((mm_u32)b[2] << 8) | b[3];
}
static void mm_write(struct memory_arena *m, mm_u32 p, mm_u32 v)
{
    unsigned char *b = m->bytes + (p - m->base);
    b[0] = v >> 24; b[1] = v >> 16; b[2] = v >> 8; b[3] = v;
}
/* Validate the entire ascending list before looking up or changing a block. */
static int mm_valid(const struct memory_arena *m)
{
    mm_u32 p = m->base, prev = 0;
    if (!m->active || (p & 15) || (m->end & 15) ||
        m->end <= p || m->end - p < 256) return 0;
    for (;;) {
        mm_u32 end, next;
        if (mm_read(m, p) != prev) return 0;
        end = mm_read(m, p + 8); next = mm_read(m, p + 12);
        if (end < p + 16 || end > m->end) return 0;
        if (p == m->base && end < p + 256) return 0;
        if (!next) return 1;
        if ((next & 15) || next < end || next <= p ||
            next > m->end - 16) return 0;
        prev = p; p = next;
    }
}
static void mm_begin(struct memory_arena *m, unsigned char *bytes,
                     mm_u32 base, mm_u32 end)
{
    m->bytes = bytes; m->base = base; m->end = end; m->active = 1;
    mm_write(m, base, 0); mm_write(m, base + 4, 0);
    mm_write(m, base + 8, end); mm_write(m, base + 12, 0);
}
static void mm_finish(struct memory_arena *m)
{
    /* A single process owns every allocation; do not traverse guest links on exit. */
    mm_write(m, m->base + 8, m->end);
    mm_write(m, m->base + 12, 0);
    m->active = 0;
}
static mm_u32 mm_find(const struct memory_arena *m, mm_u32 data)
{
    mm_u32 p = m->base;
    do {
        if (data == p + 16) return p;
        p = mm_read(m, p + 12);
    } while (p);
    return 0;
}
static mm_u32 mm_alloc_mode(struct memory_arena *m, mm_u32 size, unsigned mode)
{
    mm_u32 p, largest = 0, chosen = 0, previous = 0, following = 0;
    mm_u32 chosen_available = ~0U;
    int space = 0;
    if (!mm_valid(m)) return (mm_u32)-7;
    if (mode > 2) return (mm_u32)-1; /* Unsupported control mode. */
    p = m->base;
    for (;;) {
        mm_u32 end = (mm_read(m, p + 8) + 15) & ~15U;
        mm_u32 next = mm_read(m, p + 12);
        mm_u32 gap = (next ? next : m->end) - end;
        if (gap >= 16) {
            mm_u32 available = gap - 16;
            space = 1;
            if (available > largest) largest = available;
            if (size <= available &&
                (!chosen || mode == 2 || available < chosen_available)) {
                chosen = mode == 2 ?
                    ((next ? next : m->end) - size - 16) & ~15U : end;
                previous = p; following = next; chosen_available = available;
                if (!mode) break;
            }
        }
        if (!next) break;
        p = next;
    }
    if (!chosen) return (space ? 0x81000000U : 0x82000000U) | largest;
    mm_write(m, chosen, previous); mm_write(m, chosen + 4, m->base);
    mm_write(m, chosen + 8, chosen + 16 + size);
    mm_write(m, chosen + 12, following);
    mm_write(m, previous + 12, chosen);
    if (following) mm_write(m, following, chosen);
    return chosen + 16;
}
static mm_u32 mm_alloc(struct memory_arena *m, mm_u32 size)
{
    return mm_alloc_mode(m, size, 0);
}
static mm_u32 mm_free(struct memory_arena *m, mm_u32 data)
{
    mm_u32 p, prev, next;
    if (!mm_valid(m)) return (mm_u32)-7;
    if (!data) {
        /* All dynamic blocks belong to the one active process. Keep its extent. */
        mm_write(m, m->base + 12, 0);
        return 0;
    }
    p = mm_find(m, data);
    if (!p || p == m->base) return (mm_u32)-9;
    prev = mm_read(m, p); next = mm_read(m, p + 12);
    mm_write(m, prev + 12, next);
    if (next) mm_write(m, next, prev);
    return 0;
}
static mm_u32 mm_resize(struct memory_arena *m, mm_u32 data, mm_u32 size)
{
    mm_u32 p, next, available;
    if (!mm_valid(m)) return (mm_u32)-7;
    p = mm_find(m, data);
    if (!p) return (mm_u32)-9;
    next = mm_read(m, p + 12);
    available = (next ? next : m->end) - data;
    if (size > available) return 0x81000000U | available;
    /* Keep the process descriptor intact in this initial single-process model. */
    if (p == m->base && size < 240) return (mm_u32)-9;
    mm_write(m, p + 8, data + size);
    return 0;
}
#endif
