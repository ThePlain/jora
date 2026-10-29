#ifndef JORA_PYMATH_F64VEC2_H
#define JORA_PYMATH_F64VEC2_H

#include <stdafx.h>

// 2 float64: a point or a size on a plane. (x, y)
typedef struct {
    PyObject_HEAD

    double v[2];
} pymathF64Vec2;

extern PyTypeObject* pymathF64Vec2_Type;

int       pymathF64Vec2_Define(PyObject* module);
PyObject* pymathF64Vec2_Make(double x, double y);

#endif
