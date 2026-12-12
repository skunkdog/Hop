#ifndef GL_H
#define GL_H

/* glvnd exports the whole core profile on Linux, so no loader is needed. */
#define GL_GLEXT_PROTOTYPES
#include <GL/glcorearb.h>

#endif
