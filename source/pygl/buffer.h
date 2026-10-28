#ifndef JORA_PYGL_BUFFER_H
#define JORA_PYGL_BUFFER_H

#include <attribute.h>

// Immutable GL storage laid as `capacity` packed records of `format`. A mapped buffer exports its
// memory through the buffer protocol (unsigned bytes) and gives records as Rows.
typedef struct {
    PyObject_HEAD

    PyObject*   alias;
    PyObject*   format;    // tuple of Attribute
    PyObject*   fields;    // dict: name -> index in format
    Py_ssize_t* offsets;   // byte offset of each field in a record
    GLenum      target;
    GLbitfield  flags;
    Py_ssize_t  capacity;
    Py_ssize_t  stride;
    Py_ssize_t  length;
    GLuint      object;
    bool        mapped;
    uint8_t*    memory;
} pyglBuffer;

PyObject* pyglBuffer_New(PyTypeObject* type, PyObject* args, PyObject* kwgs);
void      pyglBuffer_Del(PyObject* self);
PyObject* pyglBuffer_Update(PyObject* self, PyObject* const* args, Py_ssize_t nargs);
PyObject* pyglBuffer_Attach(PyObject* self, PyObject* const* args, Py_ssize_t nargs);
PyObject* pyglBuffer_Detach(PyObject* self, PyObject* const* args, Py_ssize_t nargs);
int       pyglBuffer_Bind(pyglBuffer* self, Py_ssize_t point, GLuint object);
int       pyglBuffer_Write(pyglBuffer* self, Py_ssize_t offset, PyObject* data);

#endif
