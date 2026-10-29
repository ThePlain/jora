#ifndef JORA_PYMATH_F64VEC3_H
#define JORA_PYMATH_F64VEC3_H

#include <stdafx.h>

// 3 float64: a point or a direction in space. (x, y, z)
typedef struct {
    PyObject_HEAD

    double v[3];
} pymathF64Vec3;

extern PyTypeObject* pymathF64Vec3_Type;

int       pymathF64Vec3_Define(PyObject* module);
PyObject* pymathF64Vec3_Make(double x, double y, double z);

#endif
