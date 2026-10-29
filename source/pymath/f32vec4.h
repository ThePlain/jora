#ifndef JORA_PYMATH_F32VEC4_H
#define JORA_PYMATH_F32VEC4_H

#include <stdafx.h>

// 4 float32: four components: a colour, a plane, a row. (x, y, z, w)
typedef struct {
    PyObject_HEAD

    float v[4];
} pymathF32Vec4;

extern PyTypeObject* pymathF32Vec4_Type;

int       pymathF32Vec4_Define(PyObject* module);
PyObject* pymathF32Vec4_Make(double x, double y, double z, double w);

// The arithmetic, for the int twin (i32vec4), which hands a float result over to it.
PyObject* pymathF32Vec4_Compare(PyObject* self, PyObject* other, int op);
PyObject* pymathF32Vec4_Add(PyObject* left, PyObject* right);
PyObject* pymathF32Vec4_Sub(PyObject* left, PyObject* right);
PyObject* pymathF32Vec4_Mul(PyObject* left, PyObject* right);
PyObject* pymathF32Vec4_Div(PyObject* left, PyObject* right);
PyObject* pymathF32Vec4_FloorDiv(PyObject* left, PyObject* right);
PyObject* pymathF32Vec4_Mod(PyObject* left, PyObject* right);

#endif
