#ifndef AIMP_PAUSE_H
#define AIMP_PAUSE_H
#include "aimp.h"
#include "net.h"
/* Pausa compartida (AIMP_COOP_PAUSE=1, por defecto; ver pause.c). */
void pause_install(AimpNet *net);
/* Por frame, en el thread principal, también con el juego en pausa. player = jugador 0 (0 fuera de un nivel). */
void pause_frame(int64_t now, int64_t freq, uint32_t player);
void pause_remote_event(const AimpEvt *e);
/* 1 si el juego está en pausa porque la puso el compañero (no el menú propio). */
int pause_by_partner(void);
#pragma pack(push, 1)
typedef struct {
    uint32_t paused; /* 1 = el que lo manda está en pausa (menú, game over...); 0 = jugando */
} PauseEvt;
#pragma pack(pop)
#endif
