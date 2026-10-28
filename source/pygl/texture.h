#ifndef JORA_PYGL_TEXTURE_H
#define JORA_PYGL_TEXTURE_H

#include <common.h>

// Immutable-storage texture, optionally with a resident bindless handle. Atlas and Font are the
// same texture with a dict of named entries (tiles, glyphs).
typedef struct {
    PyObject_HEAD

    PyObject* alias;
    PyObject* entries;
    GLenum    target;
    int       size_x;
    int       size_y;
    int       size_z;
    GLenum    wrap_x;
    GLenum    wrap_y;
    GLenum    wrap_z;
    GLenum    filter;
    int       layers;
    int       levels;
    GLenum    format;
    GLenum    sized;
    GLenum    type;
    bool      bindless;
    bool      resident;
    GLuint    object;
    GLuint64  handle;
} pyglTexture;

PyObject* pyglTexture_New(PyTypeObject* type, PyObject* args, PyObject* kwgs);
void      pyglTexture_Del(PyObject* self);
PyObject* pyglTexture_Update(PyObject* self, PyObject* const* args, Py_ssize_t nargs, PyObject* kwnames);
PyObject* pyglTexture_HasEntry(PyObject* self, PyObject* name);
PyObject* pyglTexture_GetEntry(PyObject* self, PyObject* name);
PyObject* pyglTexture_SetEntry(PyObject* self, PyObject* const* args, Py_ssize_t nargs);
PyObject* pyglTexture_DelEntry(PyObject* self, PyObject* name);

#define PYGL_TEXTURE_DOC "(alias='', target=TEXTURE_2D, size_x=0, size_y=0, size_z=0, wrap_x=REPEAT, wrap_y=REPEAT, " \
                         "wrap_z=REPEAT, filter=LINEAR, layers=0, levels=0, format=RGBA, sized=RGBA8, type=UNSIGNED_BYTE, bindless=False)"

#endif
