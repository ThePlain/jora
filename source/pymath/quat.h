#ifndef JORA_PYMATH_QUAT_H
#define JORA_PYMATH_QUAT_H

#include <floats.h>

// A rotation as a unit quaternion, w the real part. (x, y, z, w)
typedef struct {
    PyObject_HEAD

    float v[4];
} pymathQuat;

extern PyTypeObject* pymathQuat_Type;

int pymathQuat_Define(PyObject* module);

#endif
