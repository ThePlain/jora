#ifndef JORA_PYMATH_F64VEC4_H
#define JORA_PYMATH_F64VEC4_H

#include <stdafx.h>

// 4 float64: four components: a colour, a plane, a row. (x, y, z, w)
typedef struct {
    PyObject_HEAD

    double v[4];
} pymathF64Vec4;

extern PyTypeObject* pymathF64Vec4_Type;

int       pymathF64Vec4_Define(PyObject* module);
PyObject* pymathF64Vec4_Make(double x, double y, double z, double w);

#endif
