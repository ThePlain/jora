#ifndef JORA_PYMATH_I32RECT_H
#define JORA_PYMATH_I32RECT_H

#include <stdafx.h>

// An int32 corner and size: a window's or a monitor's area in pixels. (x, y, w, h)
typedef struct {
    PyObject_HEAD

    int32_t v[4];
} pymathI32Rect;

extern PyTypeObject* pymathI32Rect_Type;

int       pymathI32Rect_Define(PyObject* module);
PyObject* pymathI32Rect_Make(int64_t x, int64_t y, int64_t w, int64_t h);

#endif
