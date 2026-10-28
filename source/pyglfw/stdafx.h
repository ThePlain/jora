#ifndef JORA_PYGLFW_STDAFX_H
#define JORA_PYGLFW_STDAFX_H

#include <stdint.h>
#include <stdlib.h>
#include <stddef.h>
#include <stdbool.h>
#include <stdarg.h>
#include <string.h>
#include <stdio.h>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

// Only the limited API is used. A free-threaded build (3.13t) has no stable ABI, so there the same
// sources compile against the full headers.
#if !defined(Py_LIMITED_API) && !defined(Py_GIL_DISABLED)
#define Py_LIMITED_API 0x030C0000
#endif

#define PY_SSIZE_T_CLEAN
#include <Python.h>

#endif
