#ifndef JORA_PYMATH_F32QUAT_H
#define JORA_PYMATH_F32QUAT_H

#include <stdafx.h>

// A rotation as a unit quaternion, w the real part. (x, y, z, w)
typedef struct {
    PyObject_HEAD

    float v[4];
} pymathF32Quat;

extern PyTypeObject* pymathF32Quat_Type;

int       pymathF32Quat_Define(PyObject* module);
PyObject* pymathF32Quat_Make(double x, double y, double z, double w);

#endif
