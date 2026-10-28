#ifndef JORA_PYMATH_IRECT_H
#define JORA_PYMATH_IRECT_H

#include <ints.h>

// An int32 corner and size: a window's or a monitor's area in pixels. (x, y, w, h)
typedef struct {
    PyObject_HEAD

    int32_t v[4];
} pymathIRect;

extern PyTypeObject* pymathIRect_Type;

int pymathIRect_Define(PyObject* module);

#endif
