#ifndef JORA_PYGL_QUEUE_H
#define JORA_PYGL_QUEUE_H

#include <geometry.h>

// A plain multi-draw-indirect queue: every draw is one indirect command, nothing is batched.
// The shader finds its row of `instance` (the SSBO bound at `point`) as
// gl_BaseInstanceARB + gl_InstanceID: a command's instance_basis is its first row. Not through an
// instanced vertex attribute fed by 0, 1, 2, ...: the Intel Arc driver drops instance_basis from
// that fetch once the geometry has two or more vertex attributes, so every command read row 0.
typedef struct {
    PyObject_HEAD

    PyObject*     alias;
    pyglGeometry* geometry;
    PyObject*     format;     // tuple of Attribute
    pyglBuffer*   command;
    PyObject*     instance;   // Buffer or None
    Py_ssize_t    capacity;   // commands
    Py_ssize_t    room;       // instances, over all commands
    Py_ssize_t    commands;
    Py_ssize_t    instances;
    GLuint        handle;
} pyglQueue;

typedef struct {
    GLuint count;
    GLuint instances;
    GLint  vertex_basis;
    GLuint instance_basis;
} pyglArraysCommand;

typedef struct {
    GLuint count;
    GLuint instances;
    GLuint index_basis;
    GLint  vertex_basis;
    GLuint instance_basis;
} pyglElementCommand;

PyObject* pyglQueue_New(PyTypeObject* type, PyObject* args, PyObject* kwgs);
void      pyglQueue_Del(PyObject* self);
PyObject* pyglQueue_Draw(PyObject* self, PyObject* const* args, Py_ssize_t nargs, PyObject* kwnames);
PyObject* pyglQueue_Execute(PyObject* self, PyObject* unused);

#endif
