#ifndef JORA_PYGL_SURFACE_H
#define JORA_PYGL_SURFACE_H

#include <texture.h>

// A framebuffer over a depth texture and colour layers.
typedef struct {
    PyObject_HEAD

    PyObject*    alias;
    pyglTexture* depth;
    PyObject*    layers;   // tuple of Texture
    int          size_x;
    int          size_y;
    GLuint       object;
} pyglSurface;

PyObject* pyglSurface_New(PyTypeObject* type, PyObject* args, PyObject* kwgs);
void      pyglSurface_Del(PyObject* self);

#endif
