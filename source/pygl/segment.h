#ifndef JORA_PYGL_SEGMENT_H
#define JORA_PYGL_SEGMENT_H

#include <common.h>

// A named range of a geometry's shared vertex and index buffers.
typedef struct {
    PyObject_HEAD

    Py_ssize_t vertex_count;
    Py_ssize_t vertex_base;
    Py_ssize_t index_count;
    Py_ssize_t index_base;
} pyglSegment;

PyObject* pyglSegment_Make(PyTypeObject* type, Py_ssize_t vertex_count, Py_ssize_t vertex_base, Py_ssize_t index_count, Py_ssize_t index_base);

#endif
