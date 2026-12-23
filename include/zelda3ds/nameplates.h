#ifndef ZELDA3DS_NAMEPLATES_H
#define ZELDA3DS_NAMEPLATES_H
/* Nameplate meshes for the Grezzo engine: reading the ModRelay nameplate bus
 * and writing a name's geometry into a private CMB. The game owns the CMB
 * template, its header offsets, the model and how it is placed. */
#include <modrelay/config.h>
#include <modrelay/nameplate.h>
#include <modrelay/words.h>

/* Per-peer receive state; frames points to two allocated mr_nameplate_frame:
 * the accepted one, then a scratch copy. */
typedef struct {
    uint32_t frames, accepted_seq, valid, content_hash, built_hash;
} MpNameplateFrames;

typedef struct {
    unsigned vertex_bytes, index_bytes, index_offset, total;
} MpNameplateMesh;

static inline void mp_nameplates_init(volatile mr_nameplate_bus *bus) {
    uint32_t *p = (uint32_t *)bus;
    for (unsigned i = 0; i < sizeof(*bus) / 4; i++) p[i] = 0;
    bus->version = MR_NAMES_VERSION; bus->size = sizeof(*bus); bus->enabled = 1; bus->scale_percent = 100;
    mr_config_fence(); bus->magic = MR_NAMES_MAGIC;
}

static inline mr_nameplate_frame *mp_nameplate_frame(const MpNameplateFrames *s) {
    return (mr_nameplate_frame *)(uintptr_t)s->frames;
}

static inline uint32_t mp_nameplate_geometry_hash(const mr_nameplate_frame *f) {
    uint32_t h = 2166136261u;
    const uint8_t *v = (const uint8_t *)f->vertices, *idx = (const uint8_t *)f->indices;
    h = (h ^ f->width) * 16777619u; h = (h ^ f->vertex_count) * 16777619u; h = (h ^ f->index_count) * 16777619u;
    for (unsigned i = 0; i < f->vertex_count * sizeof(mr_nameplate_vertex); i++) h = (h ^ v[i]) * 16777619u;
    for (unsigned i = 0; i < f->index_count * sizeof(uint16_t); i++) h = (h ^ idx[i]) * 16777619u;
    return h;
}

/* Bus published and nameplates shown: the scale in percent, else 0. */
static inline unsigned mp_nameplate_scale(volatile mr_nameplate_bus *bus) {
    if (bus->magic != MR_NAMES_MAGIC || bus->version != MR_NAMES_VERSION) return 0;
    unsigned before = bus->control_seq; mr_config_fence();
    unsigned enabled = bus->enabled, percent = bus->scale_percent; mr_config_fence();
    if ((before & 1) || before != bus->control_seq || enabled != 1 || percent < 50 || percent > 300) return 0;
    return percent;
}

/* Takes a newly published, complete frame of this slot. 0 when the frames
 * could not be allocated. */
static inline int mp_nameplate_receive(volatile mr_nameplate_bus *bus, unsigned slot, MpNameplateFrames *s,
                                       uint32_t (*allocate)(unsigned)) {
    volatile mr_nameplate_frame *in = &bus->players[slot];
    unsigned seq = in->seq; mr_config_fence();
    if (!seq || (seq & 1) || seq == s->accepted_seq) return 1;
    if (!s->frames) { s->frames = allocate(sizeof(mr_nameplate_frame) * 2); if (!s->frames) return 0; }
    mr_nameplate_frame *scratch = mp_nameplate_frame(s) + 1;
    mr_copy_words(scratch, (const void *)in, sizeof(*in)); mr_config_fence();
    if (seq == in->seq && seq == scratch->seq) {
        s->accepted_seq = seq; s->valid = 0;
        if ((scratch->peer_lo || scratch->peer_hi) && mr_nameplate_mesh_valid(scratch)) {
            mr_copy_words(mp_nameplate_frame(s), scratch, sizeof(*in));
            s->content_hash = mp_nameplate_geometry_hash(mp_nameplate_frame(s)); s->valid = 1;
        }
    }
    return 1;
}

/* An accepted name for the pose's current source. */
static inline int mp_nameplate_current(const MpNameplateFrames *s, uint32_t source_epoch) {
    return s->valid && mp_nameplate_frame(s)->source_epoch == source_epoch;
}

/* Centered vertices from vertex_offset, then the indices, padded so the CMB
 * sections and total length stay four-byte aligned even for one triangle. */
static inline MpNameplateMesh mp_nameplate_write_mesh(uint8_t *raw, unsigned vertex_offset, const mr_nameplate_frame *f) {
    float *vertices = (float *)(raw + vertex_offset);
    for (unsigned i = 0; i < f->vertex_count; i++) {
        vertices[i * 3] = ((float)f->vertices[i].x / (float)MR_NAME_COORD_SCALE) - (float)f->width * 0.5f;
        vertices[i * 3 + 1] = (float)f->vertices[i].y / (float)MR_NAME_COORD_SCALE;
        vertices[i * 3 + 2] = 0;
    }
    MpNameplateMesh mesh;
    mesh.vertex_bytes = f->vertex_count * 12; mesh.index_bytes = f->index_count * 2;
    mesh.index_offset = vertex_offset + mesh.vertex_bytes;
    uint16_t *indices = (uint16_t *)(raw + mesh.index_offset);
    for (unsigned i = 0; i < f->index_count; i++) indices[i] = f->indices[i];
    mesh.total = (mesh.index_offset + mesh.index_bytes + 3u) & ~3u;
    for (unsigned i = mesh.index_offset + mesh.index_bytes; i < mesh.total; i++) raw[i] = 0;
    return mesh;
}
#endif
