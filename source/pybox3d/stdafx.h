#ifndef JORA_PYBOX3D_STDAFX_H
#define JORA_PYBOX3D_STDAFX_H

#include <stdint.h>
#include <stdlib.h>
#include <stddef.h>
#include <stdbool.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

#include <box3d/box3d.h>
#include <box3d/collision.h>

// Only the limited API is used. A free-threaded build (3.13t) has no stable ABI, so there the same
// sources compile against the full headers.
#if !defined(Py_LIMITED_API) && !defined(Py_GIL_DISABLED)
#define Py_LIMITED_API 0x030C0000
#endif

#define PY_SSIZE_T_CLEAN
#include <Python.h>

#endif
