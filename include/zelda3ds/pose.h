#ifndef ZELDA3DS_POSE_H
#define ZELDA3DS_POSE_H

/* Checks on a received pose. Include after the game defines PoseChannel,
 * MP_POSE_FORMAT and MP_MAX_MESHES. */
#include <stdint.h>

static inline int mp_mesh_visible(const PoseChannel *pose,uint32_t mesh) {
    return mesh<pose->mesh_count && mesh<MP_MAX_MESHES &&
        ((pose->mesh_visible[mesh/32]>>(mesh%32))&1u);
}
/* Published in this scene, by this protocol, within the last 30 ticks. */
static inline int mp_remote_present(const PoseChannel *pose,uint32_t scene,uint32_t heartbeat) {
    return pose->valid==1 && pose->scene==scene && pose->format==MP_POSE_FORMAT &&
        heartbeat-pose->heartbeat<=30u;
}

#endif
