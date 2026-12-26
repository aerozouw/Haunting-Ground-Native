/* The sky all round (not the original's: for the view behind Fiona, gRenderFree). The game's rooms have
 * their sky as a few painted sheets where its fixed shots look, and nothing beside them. Here the
 * sheets are found, painted onto a sphere about the eye with their edges faded out, and their colours
 * carried on round and over with clouds of our own; the sheets themselves are then not drawn, so
 * no edge of one is seen. A room open to the sky without a sheet has a plain night; one with a roof is
 * left as it is. */
#ifndef SKY_H
#define SKY_H

#include "room.h"

/* a texture's pixels (`rgba` NULL: not known) */
typedef struct SkyPixels { uint8_t *rgba; int w, h; } SkyPixels;
/* as the room is read: the triangles that may be a sheet of the sky, from its textures by index. The
 * pixels it needs later it keeps (their `rgba` then NULL); the rest stay the caller's */
void sky_find(const Room *r, SkyPixels *px, int npx);
/* drawn round the eye (at the start of layer 0) */
void sky_draw(const Room *r, const Mat4 *view_proj, Vec3 eye);
/* the room's draws less the sheets it has painted (*nd of them) */
const MeshDraw *sky_rest(const Room *r, int *nd);
/* moving batch i is one of the sheets it has painted */
int sky_took_moving(int i);
void sky_free(void);

#define SKY_FAR 20000.0f   /* the far plane it needs */

#endif
