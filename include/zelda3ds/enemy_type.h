#ifndef ZELDA3DS_ENEMY_TYPE_H
#define ZELDA3DS_ENEMY_TYPE_H

/* One enemy of a game's catalog: its native actor type, its stable choice
 * index in the selection mask, and its Hub setting. */
#include <stdint.h>

typedef struct {
    uint32_t type,choice,boss,default_on;
    const char *key,*name,*note;
} EnemyType;

#endif
