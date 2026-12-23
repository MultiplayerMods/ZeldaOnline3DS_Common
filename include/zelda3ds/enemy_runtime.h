#ifndef ZELDA3DS_ENEMY_RUNTIME_H
#define ZELDA3DS_ENEMY_RUNTIME_H
/* Enemy synchronization runtime: a ledger of the room's enemies by spawn key,
 * published every tick and merged with the other players' snapshots.
 * Included once, by the game's enemies.c, after its protocol.h and
 * enemy_sync.h and after this engine adapter:
 *   MP_ENEMY_STATE_ADDRESS, MP_ENEMY_LEDGER_MAX   where the ledger lives
 *   MP_ENEMY_LIST(context,category)               head of an actor list (12 categories)
 *   MP_ENEMY_NEXT, MP_ENEMY_DESTROYED             actor offsets: next actor, destroy flag
 *   uint32_t enemy_profile_type(actor)            catalog type, 0xffff if unknown
 *   void enemy_zone(context,&scene,&room,&age)
 *   void enemy_zone_reset(void)                   a new room visit begins
 *   void enemy_spawned(type)
 *   int enemy_health_read(type,actor,&health), enemy_health_write(type,actor,health)
 *   int enemy_die(type,actor,context)             0 retry, 1 death started, 2 already dying
 *   int enemy_wait(type,actor,context,player,pending,lower)
 *                                                 1 while the game cannot take a change yet */
#include <modrelay/config.h>
#include <modrelay/words.h>

#define ENEMY_BUS ((volatile EnemySyncBus *)MP_ENEMY_ADDRESS)
#define ENEMY_U32(a) (*(uint32_t *)(uintptr_t)(a))
#define ENEMY_U8(a) (*(uint8_t *)(uintptr_t)(a))
typedef struct {
    EnemyStateSnapshot value;
    uint32_t pointer,known,dying,ambiguous,seen,pending;
    uint32_t native_generation,native_health,sampled,new_actor;
} EnemySlot;
typedef struct {
    EnemySnapshot frame,remote;
    EnemySlot slots[MP_ENEMY_LEDGER_MAX];
    uint32_t context,ready,count,overflow,session,enabled,selection[2];
    uint32_t slot_indices[MP_ENEMY_MAX];
} EnemyState;
#define ENEMY_STATE ((EnemyState *)MP_ENEMY_STATE_ADDRESS)

static uint32_t enemy_heartbeat(void) {
    return ((volatile SharedMemoryBus *)MP_GUEST_ADDRESS)->mod_heartbeat;
}
/* The minimum belongs to one life, not to the spawn point forever. A peer
 * may respawn first; our older corpse must not publish zero into its new life. */
static void observe(EnemySlot *slot,uint32_t health) {
    if(slot->sampled && (slot->new_actor || (!slot->native_health && health))) {
        if(slot->value.generation==slot->native_generation) {
            if(slot->value.generation==0x7fffffffu){ENEMY_STATE->overflow=1;return;}
            ++slot->value.generation;slot->value.health=health;
        } else if(health<slot->value.health)slot->value.health=health;
        slot->native_generation=slot->value.generation;
        slot->pending=!slot->value.health && health;slot->dying=0;
    }
    if(slot->native_generation==slot->value.generation) {
        if(!slot->known || health<slot->value.health)slot->value.health=health;
        if(!health && !slot->pending)slot->dying=1;
    }
    slot->known=slot->sampled=1;slot->new_actor=0;slot->native_health=health;
}
void enemies_init(void) {
    mr_zero_words(ENEMY_STATE,sizeof(*ENEMY_STATE));mr_zero_words((void *)ENEMY_BUS,sizeof(*ENEMY_BUS));
    enemy_zone_reset();
    ENEMY_BUS->selection[0]=mp_enemy_default_selection(0);ENEMY_BUS->selection[1]=mp_enemy_default_selection(1);
}
/* Optional: drops the ledger when the game unloads the player (MM). A game
 * that does not call it still starts a new ledger on the next room visit. */
void enemies_reset(void) {
    ENEMY_STATE->ready=0;ENEMY_BUS->local.enabled=0;ENEMY_BUS->local.count=0;
}
static void zone(uint32_t context) {
    EnemyState *s=ENEMY_STATE;EnemySnapshot *f=&s->frame;
    uint32_t scene=0xffff,room=0xff,age=0;enemy_zone(context,&scene,&room,&age);
    if(!s->ready || s->context!=context || scene!=f->scene || room!=f->room || age!=f->age) {
        uint32_t epoch=f->epoch+1;if(!epoch)epoch=1;
        mr_zero_words(s,sizeof(*s));s->context=context;s->ready=1;
        enemy_zone_reset();
        f->epoch=epoch;f->scene=scene;f->room=room;f->age=age;
    }
}
void enemies_spawn(uint32_t actor,uint32_t context) {
    if(!actor || !context)return;
    zone(context);EnemyState *s=ENEMY_STATE;
    uint32_t type=enemy_profile_type(actor),params=*(uint16_t *)(actor+0x1c);
    if(!mp_enemy_variant_allowed(type,params) || ENEMY_U8(actor+3)!=s->frame.room)return;
    enemy_spawned(type);
    EnemyStateSnapshot key;mr_zero_words(&key,sizeof(key));
    key.type=type;key.params=params;key.health=MP_ENEMY_HEALTH_MAX;key.generation=1;
    for(unsigned i=0;i<3;i++)key.pos[i]=ENEMY_U32(actor+8+i*4);
    key.rot[0]=ENEMY_U32(actor+0x14);key.rot[1]=*(uint16_t *)(actor+0x18);
    uint32_t duplicate=0;
    for(unsigned i=0;i<s->count;i++)if(mp_enemy_key_equal(&key,&s->slots[i].value)) {
        EnemySlot *old=&s->slots[i];
        if(!old->ambiguous && (!old->pointer || old->dying || (old->sampled && !old->native_health))) {
            old->pointer=actor;old->new_actor=1;old->seen=0;return;
        }
        s->slots[i].ambiguous=1;duplicate=1;
    }
    if(s->count==MP_ENEMY_LEDGER_MAX){s->overflow=1;return;}
    EnemySlot *slot=&s->slots[s->count++];mr_zero_words(slot,sizeof(*slot));
    slot->value=key;slot->pointer=actor;slot->ambiguous=duplicate;
    slot->native_generation=1;slot->new_actor=1;
}
void enemies_kill(uint32_t actor) {
    for(unsigned i=0;i<ENEMY_STATE->count;i++) {
        EnemySlot *slot=&ENEMY_STATE->slots[i];if(slot->pointer!=actor)continue;
        uint32_t health=0;
        if(enemy_health_read(slot->value.type,actor,&health))observe(slot,health);
        slot->pointer=0;slot->dying=1;
    }
}
static int read_remote(unsigned index) {
    volatile EnemySnapshot *remote=&ENEMY_BUS->remote[index];
    uint32_t seq=remote->seq;if(!seq || (seq&1))return 0;
    mr_config_fence();mr_copy_words(&ENEMY_STATE->remote,(const void *)remote,sizeof(EnemySnapshot));mr_config_fence();
    return seq==remote->seq && ENEMY_STATE->remote.seq==seq && mp_enemies_valid(&ENEMY_STATE->remote) &&
        enemy_heartbeat()-ENEMY_STATE->remote.heartbeat<=30;
}
static void controls(void) {
    uint32_t seq=ENEMY_BUS->control_seq;if(seq&1)return;
    mr_config_fence();uint32_t enabled=ENEMY_BUS->enabled,session=ENEMY_BUS->session;
    uint32_t mask[2]={ENEMY_BUS->selection[0],ENEMY_BUS->selection[1]};mr_config_fence();
    if(seq!=ENEMY_BUS->control_seq || !mp_enemy_selection_valid(mask))return;
    ENEMY_STATE->enabled=enabled==1;ENEMY_STATE->session=session;
    ENEMY_STATE->selection[0]=mask[0];ENEMY_STATE->selection[1]=mask[1];
}
/* Twice the ledger, so probes stay short. */
enum { EnemyBuckets = 2*MP_ENEMY_LEDGER_MAX };
_Static_assert(!(EnemyBuckets&(EnemyBuckets-1)) && MP_ENEMY_LEDGER_MAX<0xffff,"Enemy lookup needs a power of two");
static unsigned enemy_bucket(uint32_t actor) {
    return ((actor>>2)*2654435761u>>16)&(EnemyBuckets-1);
}
void enemies_tick(uint32_t context,uint32_t player) {
    zone(context);controls();EnemyState *s=ENEMY_STATE;EnemySnapshot *f=&s->frame;
    f->session=s->session;f->catalog_version=MP_ENEMY_CATALOG_VERSION;
    f->selection[0]=s->selection[0];f->selection[1]=s->selection[1];
    f->heartbeat=enemy_heartbeat();
    f->enabled=s->enabled && f->session && player && context &&
        f->scene<MP_ENEMY_SCENES && f->room<MP_ENEMY_ROOMS && f->age<MP_ENEMY_AGES;
    f->status=s->overflow?1u:0u;f->count=0;
    /* Tracked actors by address, so one walk of the lists finds them all: a
     * busy field holds 150 actors and 50 tracked enemies. */
    uint16_t lookup[EnemyBuckets];mr_zero_words(lookup,sizeof(lookup));
    for(unsigned i=0;i<s->count;i++) {
        s->slots[i].seen=0;if(!s->slots[i].pointer)continue;
        unsigned h=enemy_bucket(s->slots[i].pointer);
        while(lookup[h])h=(h+1)&(EnemyBuckets-1);
        lookup[h]=(uint16_t)(i+1);
    }
    if(context)for(unsigned cat=0;cat<12;cat++) {
        uint32_t p=ENEMY_U32(MP_ENEMY_LIST(context,cat));
        for(unsigned n=0;p && n<201;n++,p=ENEMY_U32(p+MP_ENEMY_NEXT))
            for(unsigned h=enemy_bucket(p);lookup[h];h=(h+1)&(EnemyBuckets-1)) {
                EnemySlot *slot=&s->slots[lookup[h]-1];
                if(slot->pointer==p && enemy_profile_type(p)==slot->value.type)slot->seen=1;
            }
    }
    for(unsigned i=0;i<s->count;i++) {
        EnemySlot *slot=&s->slots[i];uint32_t p=slot->pointer;
        if(p && !slot->seen){slot->pointer=0;p=0;}
        if(p && !ENEMY_U32(p+MP_ENEMY_DESTROYED)) {
            uint32_t health;
            if(enemy_health_read(slot->value.type,p,&health) && !slot->pending)observe(slot,health);
        }
        if(!mp_enemy_selected(f->selection,slot->value.type))continue;
        if(slot->ambiguous){f->status|=2;continue;}
        if(!slot->known)continue;
        if(f->count==MP_ENEMY_MAX){f->status|=1;continue;}
        s->slot_indices[f->count]=i;f->entries[f->count++]=slot->value;
    }
    if(f->status&1)f->enabled=0;
    for(unsigned i=0;i<MR_BUS_PEERS;i++)mp_enemies_ack(f,i,0,0);
    if(f->enabled) {
        /* Local frame is unchanged except for valid generations/minima below.
         * Validate once, then index each already validated remote frame once. */
        int local_valid=mp_enemies_valid(f);
        for(unsigned i=0;i<MR_BUS_PEERS;i++)if(read_remote(i) && s->remote.enabled) {
            mp_enemies_ack(f,i,s->remote.session,s->remote.epoch);
            if(!local_valid || !mp_enemies_same_room(f,&s->remote) ||
               !mp_enemies_acknowledges(&s->remote,f->session,f->epoch))continue;
            EnemyKeyIndex index;mp_enemy_index_clear(&index);
            int indexed=1;
            for(unsigned k=0;k<s->remote.count;k++)
                if(!mp_enemy_index_insert(&index,s->remote.entries,k)){indexed=0;break;}
            if(!indexed)continue;
            for(unsigned j=0;j<f->count;j++) {
                EnemySlot *slot=&s->slots[s->slot_indices[j]];
                int k=mp_enemy_index_find(&index,s->remote.entries,&slot->value);if(k<0)continue;
                const EnemyStateSnapshot *remote=&s->remote.entries[k];
                if(remote->generation>slot->value.generation) {
                    slot->value.generation=remote->generation;
                    slot->value.health=MP_ENEMY_HEALTH_MAX;slot->pending=0;
                    if(slot->pointer && slot->sampled && slot->native_health && !slot->dying) {
                        slot->native_generation=remote->generation;slot->value.health=slot->native_health;
                    }
                    f->entries[j]=slot->value;
                }
                if(remote->generation==f->entries[j].generation && remote->health<f->entries[j].health)
                    f->entries[j].health=remote->health;
            }
        }
        for(unsigned j=0;j<f->count;j++) {
            EnemySlot *slot=&s->slots[s->slot_indices[j]];
            if(f->entries[j].health<slot->value.health) {
                slot->value.health=f->entries[j].health;
                if(!slot->value.health && slot->native_generation==slot->value.generation && slot->native_health)slot->pending=1;
            }
        }
    }
    /* Accepted minima belong to this visit. Finish deferred local deaths even
     * if packets stop arriving while the enemy releases a grabbed player. */
    if(f->enabled)for(unsigned j=0;j<f->count;j++) {
        EnemySlot *slot=&s->slots[s->slot_indices[j]];uint32_t p=slot->pointer;
        if(!p || slot->dying || slot->native_generation!=slot->value.generation || ENEMY_U32(p+MP_ENEMY_DESTROYED))continue;
        uint32_t health;if(!enemy_health_read(slot->value.type,p,&health))continue;
        const uint32_t lower=slot->value.health<health;
        if(enemy_wait(slot->value.type,p,context,player,slot->pending,lower)) {
            if(slot->pending || lower)f->status|=4;
            continue;
        }
        if(lower) {
            if(enemy_health_write(slot->value.type,p,slot->value.health)){++ENEMY_BUS->applied;slot->native_health=slot->value.health;}
            else if(!slot->pending)continue;
        }
        if(slot->pending) {
            int result=enemy_die(slot->value.type,p,context);
            if(result){if(result==1)++ENEMY_BUS->deaths;slot->dying=1;slot->pending=0;}else f->status|=4;
        }
    }
    uint32_t seq=(ENEMY_BUS->local.seq&~1u)+2;ENEMY_BUS->local.seq=seq-1;mr_config_fence();
    if(!f->enabled)f->count=0;
    f->seq=seq;
    mr_copy_words((void *)((uintptr_t)&ENEMY_BUS->local+4),(const void *)((uintptr_t)f+4),sizeof(*f)-4);
    mr_config_fence();ENEMY_BUS->local.seq=seq;
}
#endif
