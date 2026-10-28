#ifndef JORA_PYGL_ROW_H
#define JORA_PYGL_ROW_H

#include <buffer.h>

// A capsule over one record of a mapped buffer: its attributes are the fields, its bytes go
// through the buffer protocol. Holds the buffer only to keep the memory alive.
typedef struct {
    PyObject_HEAD

    pyglBuffer* buffer;
    Py_ssize_t  index;
} pyglRow;

#endif
