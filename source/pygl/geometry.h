#ifndef JORA_PYGL_GEOMETRY_H
#define JORA_PYGL_GEOMETRY_H

#include <buffer.h>
#include <segment.h>

// Segments laid one after another in one vertex buffer and an optional index buffer.
typedef struct {
    PyObject_HEAD

    PyObject*   alias;
    pyglBuffer* vertices;
    PyObject*   indices;    // Buffer or None
    GLenum      primitive;
    GLenum      type;
    PyObject*   segments;   // dict: name -> Segment
    Py_ssize_t  vertices_size;
    Py_ssize_t  vertices_used;
    Py_ssize_t  indices_size;
    Py_ssize_t  indices_used;
} pyglGeometry;

PyObject*    pyglGeometry_New(PyTypeObject* type, PyObject* args, PyObject* kwgs);
void         pyglGeometry_Del(PyObject* self);
PyObject*    pyglGeometry_AddSegment(PyObject* self, PyObject* const* args, Py_ssize_t nargs, PyObject* kwnames);
pyglSegment* pyglGeometry_Segment(pyglGeometry* self, PyObject* name);

#endif
