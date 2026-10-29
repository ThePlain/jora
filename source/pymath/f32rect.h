#ifndef JORA_PYMATH_F32RECT_H
#define JORA_PYMATH_F32RECT_H

#include <stdafx.h>

// A corner and a size. (x, y, w, h)
typedef struct {
    PyObject_HEAD

    float v[4];
} pymathF32Rect;

extern PyTypeObject* pymathF32Rect_Type;

int       pymathF32Rect_Define(PyObject* module);
PyObject* pymathF32Rect_Make(double x, double y, double w, double h);

#endif
