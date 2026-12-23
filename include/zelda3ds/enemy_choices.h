#ifndef ZELDA3DS_ENEMY_CHOICES_H
#define ZELDA3DS_ENEMY_CHOICES_H

/* The selection mask over a game's enemy catalog. Include after the game
 * defines mp_enemy_catalog and MP_ENEMY_CATALOG_COUNT. */
#include "enemy_type.h"

static inline const EnemyType *mp_enemy_type(uint32_t type) {
    for(unsigned i=0;i<MP_ENEMY_CATALOG_COUNT;i++)if(mp_enemy_catalog[i].type==type)return &mp_enemy_catalog[i];
    return 0;
}
static inline uint32_t mp_enemy_default_selection(unsigned word) {
    uint32_t value=0;for(unsigned i=0;i<MP_ENEMY_CATALOG_COUNT;i++) {
        const EnemyType *t=&mp_enemy_catalog[i];
        if(t->default_on && t->choice/32==word)value|=1u<<(t->choice%32);
    }return value;
}
static inline int mp_enemy_selection_valid(const uint32_t selection[2]) {
    uint32_t allowed[2]={0,0};
    for(unsigned i=0;i<MP_ENEMY_CATALOG_COUNT;i++) {
        unsigned choice=mp_enemy_catalog[i].choice;allowed[choice/32]|=1u<<(choice%32);
    }
    return !(selection[0]&~allowed[0]) && !(selection[1]&~allowed[1]);
}
static inline int mp_enemy_selected(const uint32_t selection[2],uint32_t type) {
    const EnemyType *t=mp_enemy_type(type);
    return t && ((selection[t->choice/32]>>(t->choice%32))&1u);
}

#endif
