#ifndef AIMP_POSE_H
#define AIMP_POSE_H
#include "aimp.h"
#include "net.h"

/* Pose del esqueleto del otro jugador en el avatar (pose.c). En cada máquina se captura la pose del cuerpo de la
 * jugadora (esqueleto FEMALEFP de RIPLEY_FP) cuando el engine termina de animarla, se manda por red (AIMP_PKT_POSE) y
 * se escribe sobre la pose del avatar justo antes de que el engine arme los adjuntos y el skinning. El avatar hace
 * entonces exactamente lo que hace el otro: caminar, correr, agacharse, girar, mirar. La técnica (enganchar la
 * actualización del mundo de la animación y reescribir la pose de modelo por nombre de hueso) es la de
 * "Gagen's Playable Alien" (KaratiNOZ, https://github.com/KaratiNOZ/AI-Playable-Alien, GPL v2), reimplementada acá
 * con las direcciones verificadas en nuestro Ghidra (work/findings/22-pose-del-avatar.md).
 *
 * Variables:
 *   AIMP_GHOST_POSE=1         (por defecto) capturar, mandar y aplicar la pose.
 *   AIMP_GHOST_POSE_MIRROR=cm prueba en una máquina: el avatar muestra la pose propia, cm adelante (0 = apagado).
 *   AIMP_GHOST_POSE_MIRROR_FACE=1 en el espejo, girada 180 grados (de frente a la jugadora).
 *   AIMP_GHOST_POSE_HZ=30     poses por segundo que se mandan.
 *   AIMP_GHOST_POSE_DELAY_MS=100 retardo de la interpolación (entre dos poses recibidas).
 */
int pose_install(AimpNet *net);
/* Por frame, en el thread principal, después de ghost_frame. player = Character de la jugadora local (0 si no hay);
 * avatar = Character del avatar (0 si no hay); suspend = no aplicar (el otro está caído: manda la pose de caído). */
void pose_frame(int64_t now, uint32_t level, uint32_t player, uint32_t avatar, int suspend);
/* 1 si el avatar está mostrando la pose del otro (llegaron poses hace menos de 0,5 s): ghost.c deja de darle órdenes
 * de caminar y solo lo ubica. */
int pose_driving(void);

#endif
