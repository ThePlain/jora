#ifndef JORA_PYMATH_RECT_H
#define JORA_PYMATH_RECT_H

#include <floats.h>

// A corner and a size. (x, y, w, h)
typedef struct {
    PyObject_HEAD

    float v[4];
} pymathRect;

extern PyTypeObject* pymathRect_Type;

int pymathRect_Define(PyObject* module);

#endif
