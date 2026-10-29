#ifndef JORA_PYMATH_F32VEC3_H
#define JORA_PYMATH_F32VEC3_H

#include <stdafx.h>

// 3 float32: a point or a direction in space. (x, y, z)
typedef struct {
    PyObject_HEAD

    float v[3];
} pymathF32Vec3;

extern PyTypeObject* pymathF32Vec3_Type;

int       pymathF32Vec3_Define(PyObject* module);
PyObject* pymathF32Vec3_Make(double x, double y, double z);

// The arithmetic, for the int twin (i32vec3), which hands a float result over to it.
PyObject* pymathF32Vec3_Compare(PyObject* self, PyObject* other, int op);
PyObject* pymathF32Vec3_Add(PyObject* left, PyObject* right);
PyObject* pymathF32Vec3_Sub(PyObject* left, PyObject* right);
PyObject* pymathF32Vec3_Mul(PyObject* left, PyObject* right);
PyObject* pymathF32Vec3_Div(PyObject* left, PyObject* right);
PyObject* pymathF32Vec3_FloorDiv(PyObject* left, PyObject* right);
PyObject* pymathF32Vec3_Mod(PyObject* left, PyObject* right);

#endif
