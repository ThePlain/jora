#ifndef JORA_PYGL_SHADER_H
#define JORA_PYGL_SHADER_H

#include <common.h>

// One separable program of one stage.
typedef struct {
    PyObject_HEAD

    PyObject* alias;
    PyObject* source;
    GLenum    target;
    GLuint    object;
} pyglShader;

PyObject* pyglShader_New(PyTypeObject* type, PyObject* args, PyObject* kwgs);
void      pyglShader_Del(PyObject* self);
PyObject* pyglShader_Upload(PyObject* self, PyObject* unused);
PyObject* pyglShader_Unload(PyObject* self, PyObject* unused);

#endif
