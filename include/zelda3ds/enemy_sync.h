#ifndef ZELDA3DS_ENEMY_SYNC_H
#define ZELDA3DS_ENEMY_SYNC_H
/* Enemy synchronization protocol, version 5. Before including it, the game
 * defines its catalog (enemy_catalog.h) and:
 *   MP_ENEMY_MAX         entries in one snapshot
 *   MP_ENEMY_HEALTH_MAX  full health of a new life
 *   MP_ENEMY_SCENES, MP_ENEMY_ROOMS, MP_ENEMY_AGES  valid zone bounds
 * Players merge the snapshots of the same room: the newest life of each spawn
 * point wins, then the lowest health of that life. */
#include <stdint.h>
#include <modrelay/players.h>

/* Exact spawn data, no hashes and no pointers. rot[1] has a zero high half.
 * generation counts the lives of a spawn point, from 1. */
typedef struct { uint32_t type,params,pos[3],rot[2],health,generation; } EnemyStateSnapshot;
typedef struct {
    uint32_t seq,enabled,scene,room,age,epoch,session,ack_session,ack_epoch;
    uint32_t count,status,heartbeat;
    uint32_t selection[2],catalog_version;
    uint32_t ack_sessions[MR_BUS_PEERS-1u],ack_epochs[MR_BUS_PEERS-1u];
    EnemyStateSnapshot entries[MP_ENEMY_MAX];
} EnemySnapshot;
typedef struct {
    uint32_t enabled,session,selection[2],control_seq;
    EnemySnapshot local,remote[MR_BUS_PEERS];
    uint32_t applied,deaths;
} EnemySyncBus;

static inline int mp_enemy_key_equal(const EnemyStateSnapshot *a,const EnemyStateSnapshot *b) {
    if(a->type!=b->type || a->params!=b->params)return 0;
    for(unsigned i=0;i<3;i++)if(a->pos[i]!=b->pos[i])return 0;
    return a->rot[0]==b->rot[0] && a->rot[1]==b->rot[1];
}
/* Bounded scratch index, never sent over the wire. Hashes choose a bucket;
 * the full spawn key is still compared, so collisions cannot match enemies. */
#define MP_ENEMY_KEY_BUCKETS 256u
typedef struct {uint16_t slots[MP_ENEMY_KEY_BUCKETS];} EnemyKeyIndex;
static inline uint32_t mp_enemy_key_hash(const EnemyStateSnapshot *e) {
    uint32_t h=2166136261u;
    h=(h^e->type)*16777619u;h=(h^e->params)*16777619u;
    for(unsigned i=0;i<3;i++)h=(h^e->pos[i])*16777619u;
    for(unsigned i=0;i<2;i++)h=(h^e->rot[i])*16777619u;
    h^=h>>16;h*=0x7feb352du;h^=h>>15;h*=0x846ca68bu;return h^(h>>16);
}
static inline void mp_enemy_index_clear(EnemyKeyIndex *index) {
    for(unsigned i=0;i<MP_ENEMY_KEY_BUCKETS;i++)index->slots[i]=0;
}
static inline int mp_enemy_index_find(const EnemyKeyIndex *index,
    const EnemyStateSnapshot *entries,const EnemyStateSnapshot *key) {
    unsigned bucket=mp_enemy_key_hash(key)&(MP_ENEMY_KEY_BUCKETS-1u);
    for(unsigned n=0;n<MP_ENEMY_KEY_BUCKETS;n++,bucket=(bucket+1u)&(MP_ENEMY_KEY_BUCKETS-1u)) {
        unsigned entry=index->slots[bucket];if(!entry)return -1;
        if(mp_enemy_key_equal(key,&entries[entry-1u]))return (int)entry-1;
    }
    return -1;
}
static inline int mp_enemy_index_insert(EnemyKeyIndex *index,
    const EnemyStateSnapshot *entries,unsigned entry) {
    unsigned bucket=mp_enemy_key_hash(&entries[entry])&(MP_ENEMY_KEY_BUCKETS-1u);
    for(unsigned n=0;n<MP_ENEMY_KEY_BUCKETS;n++,bucket=(bucket+1u)&(MP_ENEMY_KEY_BUCKETS-1u)) {
        unsigned old=index->slots[bucket];
        if(!old){index->slots[bucket]=(uint16_t)(entry+1u);return 1;}
        if(mp_enemy_key_equal(&entries[entry],&entries[old-1u]))return 0;
    }
    return 0;
}
static inline int mp_enemies_valid(const EnemySnapshot *f) {
    if(f->enabled>1 || f->count>MP_ENEMY_MAX || f->status>15)return 0;
    if(!f->enabled)return f->count==0;
    if((f->status&1) || f->scene>=MP_ENEMY_SCENES || f->room>=MP_ENEMY_ROOMS || f->age>=MP_ENEMY_AGES ||
       !f->epoch || !f->session ||
       f->catalog_version!=MP_ENEMY_CATALOG_VERSION || !mp_enemy_selection_valid(f->selection))return 0;
    EnemyKeyIndex index;mp_enemy_index_clear(&index);
    for(unsigned i=0;i<f->count;i++) {
        const EnemyStateSnapshot *e=&f->entries[i];
        if(!mp_enemy_variant_allowed(e->type,e->params) || !mp_enemy_selected(f->selection,e->type) ||
           e->params>0xffff || e->rot[1]>0xffff || e->health>MP_ENEMY_HEALTH_MAX ||
           !e->generation || e->generation>0x7fffffffu)return 0;
        for(unsigned j=0;j<3;j++)if((e->pos[j]&0x7f800000u)==0x7f800000u)return 0;
        if(!mp_enemy_index_insert(&index,f->entries,i))return 0;
    }
    return 1;
}
static inline int mp_enemies_same_room(const EnemySnapshot *a,const EnemySnapshot *b) {
    return a->scene==b->scene && a->room==b->room && a->age==b->age;
}
static inline void mp_enemies_ack(EnemySnapshot *f,unsigned slot,uint32_t session,uint32_t epoch) {
    if(!slot){f->ack_session=session;f->ack_epoch=epoch;}
    else if(slot<MR_BUS_PEERS){f->ack_sessions[slot-1]=session;f->ack_epochs[slot-1]=epoch;}
}
static inline int mp_enemies_acknowledges(const EnemySnapshot *f,uint32_t session,uint32_t epoch) {
    if(f->ack_session==session && f->ack_epoch==epoch)return 1;
    for(unsigned i=0;i<MR_BUS_PEERS-1u;i++)
        if(f->ack_sessions[i]==session && f->ack_epochs[i]==epoch)return 1;
    return 0;
}
static inline int mp_enemies_can_merge(const EnemySnapshot *local,const EnemySnapshot *remote) {
    return local->enabled && remote->enabled && mp_enemies_valid(local) && mp_enemies_valid(remote) &&
        mp_enemies_same_room(local,remote) && mp_enemies_acknowledges(remote,local->session,local->epoch);
}
static inline void mp_enemies_merge(EnemySnapshot *local,const EnemySnapshot *remote) {
    if(!mp_enemies_can_merge(local,remote))return;
    EnemyKeyIndex index;mp_enemy_index_clear(&index);
    for(unsigned j=0;j<remote->count;j++)if(!mp_enemy_index_insert(&index,remote->entries,j))return;
    for(unsigned i=0;i<local->count;i++) {
        EnemyStateSnapshot *a=&local->entries[i];
        int j=mp_enemy_index_find(&index,remote->entries,a);if(j<0)continue;
        const EnemyStateSnapshot *b=&remote->entries[j];
        if(b->generation>a->generation) {a->generation=b->generation;a->health=b->health;}
        else if(b->generation==a->generation && b->health<a->health)a->health=b->health;
    }
}
#endif
